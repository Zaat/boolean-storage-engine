"""Experimental relocation store. Immutable V53/54 base, authoritative directory
and pool in one metadata file, bounded reusable 4 KiB arena. Single owner.
Use only this interface after adoption; legacy tools do not see relocated data.
Process death, not power loss, is the recovery target.
"""
import os, pathlib, struct, json, subprocess, fcntl, stat, itertools
from session54 import atomic, cut, digest, syncdir, read_bounded, decode_pool, BASE_MAGIC, HDR, MAX_POOL, CAP, BATCH
SLOT=4096; MAX_SLOTS=4096; MAX_FRAMES=64; META_MAX=2<<20; REDO_MAX=8<<20

def canonical(x): return json.dumps(x,separators=(',',':'),sort_keys=True).encode()
def wrap(x):
    b=canonical(x);return b+digest(b)
def unwrap(raw):
    if len(raw)<32 or digest(raw[:-32])!=raw[-32:]:raise ValueError('checksum')
    return json.loads(raw[:-32])
def identity(s):return [s.st_dev,s.st_ino,s.st_size,s.st_mtime_ns,s.st_ctime_ns]
def write_at(fd,data,off):
    while data:
        n=os.pwrite(fd,data,off)
        if n<=0:raise OSError('short write')
        off+=n;data=data[n:]
class Store:
    def __init__(self,root,worker,limit=None,mode=4):
        self.root=pathlib.Path(root).resolve(strict=True);self.base=self.root/'base';self.meta=self.root/'directory';self.redo=self.root/'redo';self.arena=self.root/'arena';self.fd=self.afd=self.lock=self.p=None;self.poison=False
        try:
            self.lock=os.open(self.root/'lock',os.O_RDWR|os.O_CREAT|os.O_NOFOLLOW,0o600);fcntl.flock(self.lock,fcntl.LOCK_EX|fcntl.LOCK_NB)
            self.fd=os.open(self.base,os.O_RDONLY|os.O_NOFOLLOW);s=os.fstat(self.fd);self.id=identity(s)
            if not stat.S_ISREG(s.st_mode):raise ValueError('base type')
            magic,self.bits,block,self.count=HDR.unpack(os.pread(self.fd,32,0))
            if magic not in BASE_MAGIC or block!=SLOT or self.bits%4194304 or self.count!=self.bits//32768 or not 0<self.bits<=8000*4194304:raise ValueError('header')
            self.maxmode=4 if magic==BASE_MAGIC[0] else 5
            self.p=subprocess.Popen([str(pathlib.Path(worker).resolve()),str(self.fd)],pass_fds=(self.fd,),stdin=subprocess.PIPE,stdout=subprocess.PIPE,text=True,bufsize=1)
            if self.p.stdout.readline().strip()!=f'READY {self.bits}':raise ValueError('base worker')
            if not self.meta.exists():
                if type(limit)!=int or not 1<=limit<=MAX_SLOTS or mode not in (3,4,5) or mode>self.maxmode or self.redo.exists() or self.arena.exists():raise ValueError('not initialized / invalid limits')
                if magic==BASE_MAGIC[0] and mode!=3:raise ValueError('mode')
                self.guard();self.afd=os.open(self.arena,os.O_RDWR|os.O_CREAT|os.O_EXCL|os.O_NOFOLLOW,0o600);os.fsync(self.afd);syncdir(self.root)
                pool=decode_pool(read_bounded(self.root/'base.pool',MAX_POOL),self.bits//64)
                m={'version':1,'base':self.id,'arena':self.arena_id(),'limit':limit,'mode':mode,'epoch':0,'map':[],'pool':sorted([w,v] for w,v in pool.items())}
                atomic(self.meta,wrap(m));self.m=m
            else:
                if limit is not None:raise ValueError('already initialized')
                self.afd=os.open(self.arena,os.O_RDWR|os.O_NOFOLLOW);self.m=self.getmeta()
            self.recover();self.m=self.getmeta();self.mapping,self.pool=self.validate(self.m);self.check_slots(self.mapping);self.cache=None
        except BaseException:self.close();raise
    def arena_id(self):
        s=os.fstat(self.afd)
        if not stat.S_ISREG(s.st_mode):raise ValueError('arena type')
        return [s.st_dev,s.st_ino]
    def close(self):
        if self.p is not None:
            self.p.stdin.close();self.p.stdout.close()
            try:self.p.wait(timeout=2)
            except subprocess.TimeoutExpired:self.p.kill();self.p.wait()
            self.p=None
        for k in ('afd','fd','lock'):
            f=getattr(self,k)
            if f is not None:os.close(f);setattr(self,k,None)
    def __enter__(self):return self
    def __exit__(self,*a):self.close()
    def guard(self):
        fs=os.statvfs(self.root);need=2*REDO_MAX+MAX_FRAMES*SLOT
        if fs.f_bavail*fs.f_frsize<(1<<30)+need:raise RuntimeError('disk reserve')
        cg=pathlib.Path('/sys/fs/cgroup');lim=(cg/'memory.max').read_text().strip()
        if lim!='max' and int(lim)-int((cg/'memory.current').read_text())<(512<<20)+4*REDO_MAX:raise RuntimeError('RAM reserve')
    def getmeta(self):return unwrap(read_bounded(self.meta,META_MAX))
    def validate(self,m):
        if m['version']!=1 or m['base']!=self.id or m['arena']!=self.arena_id() or type(m['limit'])!=int or not 1<=m['limit']<=MAX_SLOTS or m['mode'] not in (3,4,5) or m['mode']>self.maxmode or type(m['epoch'])!=int or m['epoch']<0:raise ValueError('directory identity')
        if len(m['map'])>m['limit'] or len(m['pool'])>CAP:raise ValueError('directory bound')
        mp={};slots=set();last=-1
        for i,s,mode,n,h in m['map']:
            if any(type(x)!=int for x in (i,s,mode,n)) or not last<i<self.count or not 0<=s<m['limit'] or s in slots or not 0<=mode<=self.maxmode or not 0<n<=SLOT or (mode==1 and n!=SLOT) or not isinstance(h,str) or len(bytes.fromhex(h))!=32:raise ValueError('map entry')
            mp[i]=(s,mode,n,h);slots.add(s);last=i
        pool={};last=-1
        for w,v in m['pool']:
            if type(w)!=int or type(v)!=int or not last<w<self.bits//64 or not 0<=v<1<<64:raise ValueError('pool entry')
            pool[w]=v;last=w
        return mp,pool
    def slotdata(self,s):
        b=os.pread(self.afd,SLOT,s*SLOT);return b+bytes(SLOT-len(b))
    def check_slots(self,mp):
        size=os.fstat(self.afd).st_size
        if size>self.m['limit']*SLOT or size%SLOT:raise ValueError('arena size')
        for s,_,n,h in mp.values():
            if (s+1)*SLOT>size or digest(self.slotdata(s)[:n]).hex()!=h:raise ValueError('slot integrity')
    def check_identity(self):
        if identity(os.fstat(self.fd))!=self.id or identity(self.base.stat())!=self.id or self.arena_id()!=[self.arena.stat().st_dev,self.arena.stat().st_ino]:raise ValueError('backing replaced')
    def rpc(self,line):
        self.p.stdin.write(line+'\n');self.p.stdin.flush();r=self.p.stdout.readline(9000).strip()
        if not r:raise RuntimeError('worker failure')
        return r
    def frame(self,i,base=False):
        if not base and i in self.mapping:
            s,mode,n,h=self.mapping[i];b=self.slotdata(s)[:n]
            if digest(b).hex()!=h:raise ValueError('slot digest')
            raw=bytes.fromhex(self.rpc(f'D {mode} {n} {b.hex()}'))
        else:raw=bytes.fromhex(self.rpc(f'B {i}'))
        if len(raw)!=SLOT:raise ValueError('frame length')
        return raw
    def word(self,w):
        if self.poison or type(w)!=int or not 0<=w<self.bits//64:raise ValueError('word/session')
        if w in self.pool:return self.pool[w]
        i=w//512
        if self.cache is None or self.cache[0]!=i:self.cache=(i,self.frame(i))
        return struct.unpack_from('<Q',self.cache[1],(w%512)*8)[0]
    def read(self,b):
        if type(b)!=int or not 0<=b<self.bits:raise ValueError('bit')
        return (self.word(b//64)>>(b%64))&1
    def commit(self,mp,pool,writes,wanted):
        self.check_identity();self.guard()
        if self.poison or self.redo.exists() or self.getmeta()!=self.m:raise ValueError('stale session')
        new=dict(self.m,epoch=self.m['epoch']+1,map=[[i,*v] for i,v in sorted(mp.items())],pool=[[w,v] for w,v in sorted(pool.items())]);self.validate(new)
        j={'before':self.m,'after':new,'writes':[[s,self.slotdata(s).hex(),b.hex()] for s,b in writes]};data=wrap(j)
        if len(data)>REDO_MAX or len(wrap(new))>META_MAX:raise ValueError('journal bound')
        self.poison=True;atomic(self.redo,data,wanted,'redo');self.recover(wanted);self.m=new;self.mapping,self.pool=self.validate(new);self.cache=None;self.poison=False
    def recover(self,wanted=''):
        if not self.redo.exists():return False
        self.check_identity();j=unwrap(read_bounded(self.redo,REDO_MAX));old,new=j['before'],j['after'];om,op=self.validate(old);nm,np=self.validate(new)
        if any(old[k]!=new[k] for k in ('version','base','arena','limit','mode')) or new['epoch']!=old['epoch']+1 or self.getmeta() not in (old,new):raise ValueError('stale journal')
        if len(j['writes'])>MAX_FRAMES:raise ValueError('write count')
        oldslots={v[0]:v for v in om.values()};newslots={v[0]:v for v in nm.values()};seen=set();records=[]
        for s,b,a in j['writes']:
            b,a=bytes.fromhex(b),bytes.fromhex(a)
            if type(s)!=int or s in seen or s not in newslots or len(b)!=SLOT or len(a)!=SLOT:raise ValueError('slot record')
            seen.add(s);_,_,n,h=newslots[s]
            if digest(a[:n]).hex()!=h or any(a[n:]):raise ValueError('after digest/padding')
            if s in oldslots:
                _,_,n,h=oldslots[s]
                if digest(b[:n]).hex()!=h:raise ValueError('before digest')
            if not all(c==x or c==y for c,x,y in zip(self.slotdata(s),b,a)):raise ValueError('stale slot')
            records.append((s,a))
        for i,v in nm.items():
            if om.get(i)!=v and v[0] not in seen:raise ValueError('missing after-image')
            if v[0] not in seen and digest(self.slotdata(v[0])[:v[2]]).hex()!=v[3]:raise ValueError('unwritten slot')
        self.guard()
        for s,a in records:
            write_at(self.afd,a[:SLOT//2],s*SLOT);cut('half-slot',wanted);write_at(self.afd,a[SLOT//2:],s*SLOT+SLOT//2);cut('slot',wanted)
        os.fdatasync(self.afd);cut('arena-sync',wanted)
        atomic(self.meta,wrap(new),wanted,'directory');self.redo.unlink();cut('unlink',wanted);syncdir(self.root);cut('unlink-sync',wanted);return True
    def flip(self,addresses,wanted=''):
        a=list(itertools.islice(addresses,BATCH+1))
        if not 0<len(a)<=BATCH or any(type(b)!=int or not 0<=b<self.bits for b in a):raise ValueError('addresses')
        p=dict(self.pool)
        for b in a:
            w=b//64;p[w]=(p[w] if w in p else self.word(w))^(1<<(b%64))
        if len(p)>CAP:raise ValueError('pool capacity')
        self.commit(self.mapping,p,[],wanted)
    def compact(self,wanted=''):
        mp=dict(self.mapping);pool=dict(self.pool);groups={}
        for w,v in sorted(pool.items()):
            i=w//512
            if i not in groups and len(groups)>=MAX_FRAMES:break
            groups.setdefault(i,[]).append((w,v))
        used={v[0] for v in mp.values()};writes=[];removed=0;blocked=0;released=0
        for i,entries in groups.items():
            frame=bytearray(self.frame(i));original=self.frame(i,True)
            for w,v in entries:struct.pack_into('<Q',frame,(w%512)*8,v)
            if frame==original:
                if i in mp:used.remove(mp.pop(i)[0]);released+=1
            else:
                s=mp[i][0] if i in mp else next((s for s in range(self.m['limit']) if s not in used),None)
                if s is None:blocked+=1;continue
                mode,n,h=self.rpc(f'E {self.m["mode"]} {frame.hex()}').split();mode,n=int(mode),int(n);b=bytes.fromhex(h)
                if len(b)!=n or not 0<n<=SLOT or bytes.fromhex(self.rpc(f'D {mode} {n} {h}'))!=frame:raise ValueError('encode roundtrip')
                mp[i]=(s,mode,n,digest(b).hex());used.add(s);writes.append((s,b+bytes(SLOT-n)))
            for w,_ in entries:del pool[w];removed+=1
        if removed:self.commit(mp,pool,writes,wanted)
        return {'removed':removed,'blocked_frames':blocked,'released':released,'active_slots':len(mp),'allocated_bytes':os.fstat(self.afd).st_blocks*512}
    def snapshot(self):
        for i in range(self.count):
            b=bytearray(self.frame(i))
            for w in range(i*512,(i+1)*512):
                if w in self.pool:struct.pack_into('<Q',b,(w%512)*8,self.pool[w])
            yield bytes(b)
