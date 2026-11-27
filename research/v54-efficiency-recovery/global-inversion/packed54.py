"""Experimental packed overflow for the V54 immutable-base relocation store.
Only this API may access adopted stores. Process-death recovery, single owner.
"""
import os, struct, pathlib, fcntl, stat, subprocess, ctypes
from relocate import (Store as FixedStore, SLOT, MAX_FRAMES, META_MAX, REDO_MAX,
                      canonical, wrap, unwrap, identity, write_at)
from session54 import (atomic, cut, digest, syncdir, read_bounded, decode_pool,
                       BASE_MAGIC, HDR, MAX_POOL, CAP)

MAX_BYTES = 16 << 20
PAGE = 4096

def aligned(n):
    return (n + 7) & ~7

def spans(mp):
    return sorted((v[0], v[0] + aligned(v[2])) for v in mp.values())

def holes(mp, limit):
    at = 0
    for a, b in spans(mp):
        if a > at:
            yield at, a
        at = b
    if at < limit:
        yield at, limit

def fit(occupied, length, limit):
    at = 0
    for a, b in sorted(occupied):
        if a - at >= length:
            return at
        at = max(at, b)
    return at if limit - at >= length else None

class Store(FixedStore):
    def __init__(self, root, worker, limit=None, mode=4):
        self.root = pathlib.Path(root).resolve(strict=True)
        self.base = self.root/'base'; self.meta = self.root/'directory'
        self.redo = self.root/'redo'; self.arena = self.root/'arena'
        self.fd = self.afd = self.lock = self.p = None
        self.poison = False
        try:
            self.lock = os.open(self.root/'lock', os.O_RDWR|os.O_CREAT|os.O_NOFOLLOW, 0o600)
            fcntl.flock(self.lock, fcntl.LOCK_EX|fcntl.LOCK_NB)
            if (self.root/'global-inversion').exists() or (self.root/'inversion').exists() or (self.root/'inversion-redo').exists(): raise ValueError('physical inversion pending; resume before access')
            self.fd = os.open(self.base, os.O_RDONLY|os.O_NOFOLLOW)
            s = os.fstat(self.fd); self.id = identity(s)
            if not stat.S_ISREG(s.st_mode): raise ValueError('base type')
            magic, self.bits, block, self.count = HDR.unpack(os.pread(self.fd,32,0))
            if magic not in BASE_MAGIC or block != SLOT or self.bits%4194304 or self.count != self.bits//32768 or not 0<self.bits<=8000*4194304:
                raise ValueError('header')
            self.maxmode = 4 if magic == BASE_MAGIC[0] else 5
            self.p = subprocess.Popen([str(pathlib.Path(worker).resolve()),str(self.fd)],pass_fds=(self.fd,),stdin=subprocess.PIPE,stdout=subprocess.PIPE,text=True,bufsize=1)
            if self.p.stdout.readline().strip() != f'READY {self.bits}': raise ValueError('base worker')
            if not self.meta.exists():
                if type(limit)!=int or not 8<=limit<=MAX_BYTES or limit%8 or mode not in (3,4,5) or mode>self.maxmode or self.redo.exists() or self.arena.exists(): raise ValueError('initialization')
                if magic==BASE_MAGIC[0] and mode!=3: raise ValueError('mode')
                self.guard(); self.afd=os.open(self.arena,os.O_RDWR|os.O_CREAT|os.O_EXCL|os.O_NOFOLLOW,0o600)
                os.fsync(self.afd); syncdir(self.root)
                pool=decode_pool(read_bounded(self.root/'base.pool',MAX_POOL),self.bits//64)
                self.m={'version':2,'base':self.id,'arena':self.arena_id(),'limit':limit,'mode':mode,'epoch':0,'map':[],'pool':sorted([w,v] for w,v in pool.items())}
                atomic(self.meta,wrap(self.m))
            else:
                if limit is not None: raise ValueError('already initialized')
                self.afd=os.open(self.arena,os.O_RDWR|os.O_NOFOLLOW); self.m=self.getmeta()
            self.recover(); self.m=self.getmeta(); self.mapping,self.pool=self.validate(self.m)
            self.check_slots(self.mapping); self.cache=None
        except BaseException:
            self.close(); raise

    def validate(self,m):
        if m['version']!=2 or m['base']!=self.id or m['arena']!=self.arena_id() or type(m['limit'])!=int or not 8<=m['limit']<=MAX_BYTES or m['limit']%8 or m['mode'] not in (3,4,5) or m['mode']>self.maxmode or type(m['epoch'])!=int or m['epoch']<0: raise ValueError('directory identity')
        if len(m['map'])>min(self.count,4096) or len(m['pool'])>CAP: raise ValueError('directory bound')
        mp={}; last=-1
        for i,s,mode,n,h in m['map']:
            if any(type(x)!=int for x in (i,s,mode,n)) or not last<i<self.count or s<0 or s%8 or not 0<n<=SLOT or s+aligned(n)>m['limit'] or not 0<=mode<=self.maxmode or (mode==1 and n!=SLOT) or not isinstance(h,str) or len(bytes.fromhex(h))!=32: raise ValueError('extent entry')
            mp[i]=(s,mode,n,h); last=i
        at=0
        for a,b in spans(mp):
            if a<at: raise ValueError('overlap')
            at=b
        pool={}; last=-1
        for w,v in m['pool']:
            if type(w)!=int or type(v)!=int or not last<w<self.bits//64 or not 0<=v<1<<64: raise ValueError('pool entry')
            pool[w]=v; last=w
        return mp,pool

    def extent(self,s,n):
        b=os.pread(self.afd,n,s)
        return b+bytes(n-len(b))

    def check_slots(self,mp):
        size=os.fstat(self.afd).st_size
        if size>self.m['limit'] or size%8: raise ValueError('arena size')
        for s,_,n,h in mp.values():
            if s+aligned(n)>size or digest(self.extent(s,n)).hex()!=h: raise ValueError('extent integrity')

    def frame(self,i,base=False):
        if not base and i in self.mapping:
            s,mode,n,h=self.mapping[i]; b=self.extent(s,n)
            if digest(b).hex()!=h: raise ValueError('extent digest')
            raw=bytes.fromhex(self.rpc(f'D {mode} {n} {b.hex()}'))
        else: raw=bytes.fromhex(self.rpc(f'B {i}'))
        if len(raw)!=SLOT: raise ValueError('frame length')
        return raw

    def commit(self,mp,pool,writes,wanted):
        self.check_identity(); self.guard()
        if self.poison or self.redo.exists() or self.getmeta()!=self.m: raise ValueError('stale session')
        new=dict(self.m,epoch=self.m['epoch']+1,map=[[i,*v] for i,v in sorted(mp.items())],pool=[[w,v] for w,v in sorted(pool.items())]); self.validate(new)
        j={'before':self.m,'after':new,'writes':[[s,self.extent(s,len(b)).hex(),b.hex()] for s,b in writes]}
        data=wrap(j)
        if len(data)>REDO_MAX or len(wrap(new))>META_MAX: raise ValueError('journal bound')
        self.poison=True; atomic(self.redo,data,wanted,'redo'); self.recover(wanted)
        self.m=new; self.mapping,self.pool=self.validate(new); self.cache=None; self.poison=False

    def reclaim(self,mp,wanted):
        # Only after the new directory is published. No live byte is punched.
        end=max((b for _,b in spans(mp)),default=0)
        os.ftruncate(self.afd,end); cut('truncate',wanted)
        # Whole free filesystem pages only. Unsupported punch is safe fallback.
        libc=ctypes.CDLL(None,use_errno=True); fn=getattr(libc,'fallocate',None)
        if fn is not None:
            fn.argtypes=[ctypes.c_int,ctypes.c_int,ctypes.c_longlong,ctypes.c_longlong]; fn.restype=ctypes.c_int
            for a,b in holes(mp,end):
                a=(a+PAGE-1)//PAGE*PAGE; b=b//PAGE*PAGE
                if b>a:
                    rc=fn(self.afd,3,a,b-a)
                    if rc and ctypes.get_errno() not in (22,38,95): raise OSError(ctypes.get_errno(),'hole punch')
                    cut('punch',wanted)
        os.fdatasync(self.afd); cut('reclaim-sync',wanted)

    def recover(self,wanted=''):
        if not self.redo.exists(): return False
        self.check_identity(); j=unwrap(read_bounded(self.redo,REDO_MAX)); old,new=j['before'],j['after']; om,_=self.validate(old); nm,_=self.validate(new)
        current=self.getmeta()
        if any(old[k]!=new[k] for k in ('version','base','arena','limit','mode')) or new['epoch']!=old['epoch']+1 or current not in (old,new): raise ValueError('stale journal')
        if len(j['writes'])>MAX_FRAMES: raise ValueError('write count')
        old_by={v[0]:(i,v) for i,v in om.items()}; new_by={v[0]:(i,v) for i,v in nm.items()}; seen=set(); records=[]
        for s,b,a in j['writes']:
            b,a=bytes.fromhex(b),bytes.fromhex(a)
            if type(s)!=int or s in seen or s not in new_by: raise ValueError('write offset')
            seen.add(s); i,(_,_,n,h)=new_by[s]
            if len(a)!=aligned(n) or len(b)!=len(a) or digest(a[:n]).hex()!=h or any(a[n:]): raise ValueError('after image')
            for oi,ov in om.items():
                o,_,on,oh=ov
                if s<o+aligned(on) and o<s+len(a):
                    if oi!=i or o!=s or len(a)>aligned(on): raise ValueError('unsafe overlap')
                    # Reconstruct old bytes for the part overwritten by this transaction.
                    if current==old and digest((b+self.extent(o+len(b),max(0,on-len(b))))[:on]).hex()!=oh: raise ValueError('before digest')
            actual=self.extent(s,len(a))
            if current==new:
                if actual!=a: raise ValueError('published after image')
            elif not all(c==x or c==y for c,x,y in zip(actual,b,a)): raise ValueError('stale extent')
            records.append((s,a))
        for i,v in nm.items():
            if om.get(i)!=v and v[0] not in seen: raise ValueError('missing after image')
            if v[0] not in seen and digest(self.extent(v[0],v[2])).hex()!=v[3]: raise ValueError('unwritten extent')
        self.guard()
        if current==old:
            for s,a in records:
                mid=len(a)//2; write_at(self.afd,a[:mid],s); cut('half-extent',wanted); write_at(self.afd,a[mid:],s+mid); cut('extent',wanted)
            os.fdatasync(self.afd); cut('arena-sync',wanted)
            atomic(self.meta,wrap(new),wanted,'directory')
        else: syncdir(self.root)
        self.reclaim(nm,wanted)
        self.redo.unlink(); cut('unlink',wanted); syncdir(self.root); cut('unlink-sync',wanted); return True

    def compact(self,wanted='',force=False,frames=None):
        mp=dict(self.mapping); pool=dict(self.pool); groups={}
        if frames is not None:
            frames=set(frames)
            if len(frames)>MAX_FRAMES or any(type(i)!=int or not 0<=i<self.count for i in frames): raise ValueError('candidate frames')
        for w,v in sorted(pool.items()):
            i=w//512
            if frames is not None and i not in frames: continue
            if i not in groups and len(groups)>=MAX_FRAMES: break
            groups.setdefault(i,[]).append((w,v))
        # Never reuse a retired old extent until the transaction commits.
        occupied=spans(self.mapping); writes=[]; removed=blocked=retained=released=0
        for i,entries in groups.items():
            frame=bytearray(self.frame(i)); original=self.frame(i,True)
            for w,v in entries: struct.pack_into('<Q',frame,(w%512)*8,v)
            old=mp.get(i)
            if frame==original:
                if old: del mp[i]; released+=1
            else:
                mode,n,h=self.rpc(f'E {self.m["mode"]} {frame.hex()}').split(); mode,n=int(mode),int(n); b=bytes.fromhex(h)
                if len(b)!=n or not 0<n<=SLOT or bytes.fromhex(self.rpc(f'D {mode} {n} {h}'))!=frame: raise ValueError('encode roundtrip')
                cap=aligned(n); oldcap=aligned(old[2]) if old else 0
                # Conservative binary pool comparison (16 bytes per word). Charge directory growth too.
                delta=max(0,cap-oldcap)+(0 if old else 112)
                if not force and delta>16*len(entries): retained+=1; continue
                if old and cap<=oldcap: s=old[0]
                else:
                    s=fit(occupied,cap,self.m['limit'])
                    if s is None or (not old and len(mp)>=4096): blocked+=1; continue
                    occupied.append((s,s+cap))
                mp[i]=(s,mode,n,digest(b).hex()); writes.append((s,b+bytes(cap-n)))
            for w,_ in entries: del pool[w]; removed+=1
        if removed:self.commit(mp,pool,writes,wanted)
        return {'removed':removed,'blocked_frames':blocked,'retained_frames':retained,'released':released,'active_extents':len(mp),'allocated_bytes':os.fstat(self.afd).st_blocks*512}
