"""Experimental single-shard physical inversion, exclusive cooperative owner.
Only the barrier-aware packed API may access a store. No rollback, host reboot,
external writer or global atomicity guarantee. ZSTD arena growth fails preflight.
"""
import fcntl, os, pathlib, struct, subprocess, stat, uuid
from relocate import wrap, unwrap, identity, write_at
from session54 import atomic, cut, digest, syncdir, read_bounded, HDR, BASE_MAGIC
from packed54 import Store, aligned, META_MAX
import patch54
import reserve54
from tier54 import guard_fs, evict_completed, tmpfs_fd
from native_replay54 import span, samebytes

MAX_JOURNAL=16<<20
MAX_STATE=2<<20
MAX_FRAMES=4096
ARENA_BATCH=64
MASK=(1<<64)-1
HERE=pathlib.Path(__file__).resolve().parent

JHDR=struct.Struct('<8sII')
JREC=struct.Struct('<QQ')
JMAGIC=b'INV54B01'
def encode_redo(j):
    meta=wrap({k:v for k,v in j.items() if k!='writes'})
    body=bytearray(JHDR.pack(JMAGIC,len(meta),len(j['writes'])))
    body.extend(meta)
    for o,b,a in j['writes']:
        if len(b)!=len(a):raise ValueError('record length')
        body.extend(JREC.pack(o,len(b)));body.extend(b);body.extend(a)
    body.extend(digest(body))
    return bytes(body)
def decode_redo(raw,reader=None):
    if raw.startswith(patch54.MAGIC):
        if reader is None:raise ValueError("patch reader required")
        if os.getenv("INV_PATCH_DECODE_NATIVE","0")=="1":
            from patch55_decode import decode
            return decode(raw,reader)
        return patch54.decode(raw,reader)
    if len(raw)<JHDR.size+32 or len(raw)>MAX_JOURNAL or digest(memoryview(raw)[:-32])!=raw[-32:]:raise ValueError('redo checksum')
    magic,n,count=JHDR.unpack_from(raw);end=len(raw)-32;pos=JHDR.size
    if magic!=JMAGIC or not 32<=n<=MAX_STATE or not 1<=count<=ARENA_BATCH or pos+n>end:raise ValueError('redo header')
    j=unwrap(raw[pos:pos+n]);pos+=n
    if not isinstance(j,dict) or 'writes' in j:raise ValueError('redo metadata')
    j['writes']=[]
    for _ in range(count):
        if pos+JREC.size>end:raise ValueError('redo record header')
        o,n=JREC.unpack_from(raw,pos);pos+=JREC.size
        if not 0<n<=4<<20 or pos+2*n>end:raise ValueError('redo record size')
        j['writes'].append([o,raw[pos:pos+n],raw[pos+n:pos+2*n]]);pos+=2*n
    if pos!=end:raise ValueError('redo trailing bytes')
    return j
def hashbytes(b): return digest(b).hex()
def fileid(fd): return identity(os.fstat(fd))
def stable(a): return a[:3]

class Inversion:
    def __init__(self,root,planner=HERE/'invert54',worker=HERE/'reloc54',frames=1024, *, held_lock=None, global_op=None, reserved=None, reserve_root=None):
        self.root=pathlib.Path(root).resolve(strict=True)
        self.global_op=global_op;self.coordinated=held_lock is not None
        self.reserve_root=self.root if reserve_root is None else pathlib.Path(reserve_root).resolve(strict=True)
        if self.reserve_root!=self.root and (held_lock is None or self.reserve_root.stat().st_dev!=self.root.stat().st_dev):raise ValueError("shared reservation requires same-tier coordinator")
        self.planner=pathlib.Path(planner).resolve(strict=True);self.worker=pathlib.Path(worker).resolve(strict=True)
        if type(frames)!=int or not 1<=frames<=MAX_FRAMES: raise ValueError('chunk frames')
        self.frames=frames; self.lock=self.fd=self.afd=self.proc=None
        self.statepath=self.root/'inversion';self.redo=self.root/'inversion-redo';self.meta=self.root/'directory'
        self.maxjournal=0;self.submitted=0;self.chunks=0;self.journal_total=0
        self.patches=os.getenv("INV_PATCH","0")=="1"
        self.reserved=(os.getenv("INV_RESERVE","0")=="1") if reserved is None else reserved
        try:
            if held_lock is None:
                self.lock=os.open(self.root/'lock',os.O_RDWR|os.O_CREAT|os.O_NOFOLLOW,0o600)
                fcntl.flock(self.lock,fcntl.LOCK_EX|fcntl.LOCK_NB)
            else:
                self.lock=os.dup(held_lock)
                if stable(fileid(self.lock))[:2]!=identity((self.root/'lock').stat(follow_symlinks=False))[:2]:raise ValueError('coordinator lock identity')
            barrier=self.root/'global-inversion'
            if barrier.exists():
                if held_lock is None or global_op is None or unwrap(read_bounded(barrier,4096))['op']!=global_op:raise ValueError('global inversion pending')
            elif global_op is not None:raise ValueError('missing global barrier')
            self.fd=os.open(self.root/'base',os.O_RDWR|os.O_NOFOLLOW);self.afd=os.open(self.root/'arena',os.O_RDWR|os.O_NOFOLLOW)
            if not all(stat.S_ISREG(os.fstat(f).st_mode) for f in (self.fd,self.afd)): raise ValueError('backing type')
            self.magic,self.bits,block,self.count=HDR.unpack(os.pread(self.fd,32,0));self.iw=16 if self.magic==BASE_MAGIC[0] else 8
            if self.magic not in BASE_MAGIC or block!=4096 or not 0<self.bits<=8000*4194304 or self.bits%4194304 or self.count!=self.bits//32768:raise ValueError('header')
            if (self.root/'redo').exists():raise ValueError('recover packed redo before inversion')
            if self.redo.exists() and not self.statepath.exists():raise ValueError('orphan inversion redo')
            if self.statepath.exists():
                bound=self.state().get('reserve')
                if held_lock is not None and reserved is not None and reserved!=(bound is not None):raise ValueError("coordinator reservation policy mismatch")
                self.reserved=bound is not None
                if self.reserved and reserve54.slot_id(self.reserve_root)!=bound:raise ValueError('reservation identity')
            elif self.reserved:reserve54.slot_id(self.reserve_root)
        except BaseException:self.close();raise
    def close(self):
        if self.proc is not None:
            p,self.proc=self.proc,None
            try:p.stdin.close()
            except BrokenPipeError:pass
            p.stdout.close()
            try:p.wait(timeout=2)
            except subprocess.TimeoutExpired:p.kill();p.wait()
        for k in ('afd','fd','lock'):
            f=getattr(self,k)
            if f is not None:os.close(f);setattr(self,k,None)
    def __enter__(self):return self
    def __exit__(self,*a):self.close()
    def guard(self):
        guard_fs(self.root,3*MAX_JOURNAL,'inversion filesystem reserve')
        cg=pathlib.Path('/sys/fs/cgroup');lim=(cg/'memory.max').read_text().strip()
        if lim!='max' and int(lim)-int((cg/'memory.current').read_text())<(512<<20)+8*MAX_JOURNAL:raise RuntimeError('inversion memory reserve')
    def state(self):return unwrap(read_bounded(self.statepath,MAX_STATE))
    def directory(self):return unwrap(read_bounded(self.meta,META_MAX))
    def validate_state(self,s):
        if (s['v']!=1 or s['bits']!=self.bits or s['count']!=self.count or s['magic']!=self.magic or
            stable(s['base'])!=stable(fileid(self.fd)) or stable(s['arena'])!=stable(fileid(self.afd)) or
            s['phase'] not in ('base','arena','publish','done') or type(s['cursor'])!=int or
            not 0<=s['cursor']<=(self.count if s['phase']=='base' else len(s['map']) if s['phase']=='arena' else 0) or
            len(s['map'])>4096 or len(s['oldmap'])!=len(s['map'])):raise ValueError('inversion state')
        if not isinstance(s['op'],str) or len(s['op'])!=32:raise ValueError('operation id')
        if s.get('reserve') is not None and reserve54.slot_id(self.reserve_root)!=s['reserve']:raise ValueError('reservation identity')
        if s['phase']!='done' and s['phase']!='publish' and hashbytes(read_bounded(self.meta,META_MAX))!=s['directory']:raise ValueError('directory changed')
        for f,name in ((self.fd,'base'),(self.afd,'arena')):
            if stable(fileid(f))!=stable(identity((self.root/name).stat(follow_symlinks=False))):raise ValueError('backing replaced')
    def clean(self,s):
        self.validate_state(s)
        if s['base']!=fileid(self.fd) or s['arena']!=fileid(self.afd):raise ValueError('backing changed outside journal')
    def planner_read(self,n):
        data=self.proc.stdout.read(n)
        if len(data)!=n:
            code=self.proc.wait(timeout=2)
            if code:raise subprocess.CalledProcessError(code,self.proc.args)
            raise ValueError('short planner response')
        return data
    def plan(self,first,preflight=False):
        if self.proc is None:
            self.proc=subprocess.Popen([self.planner,'serve',str(self.fd)],pass_fds=(self.fd,),stdin=subprocess.PIPE,stdout=subprocess.PIPE)
            if struct.unpack('<Q',self.planner_read(8))[0]!=self.count:raise ValueError('planner count')
        self.proc.stdin.write(struct.pack('<3Q',first,self.frames,int(preflight)));self.proc.stdin.flush()
        head=self.planner_read(48)
        a,n,io,ni,off,nd=struct.unpack('<6Q',head)
        if a!=first or not 0<n<=self.frames or a+n>self.count or io!=32+a*self.iw or ni!=n*self.iw or off<32+self.count*self.iw or not 0<nd<=4<<20 or off+nd>os.fstat(self.fd).st_size:raise ValueError('planner output')
        if preflight:return n,[]
        p=self.planner_read(2*(ni+nd));x=0;ix=p[x:x+ni];nx=p[x+ni:x+2*ni];x+=2*ni
        return n,[(io,ix,nx),(off,p[x:x+nd],p[x+nd:])]
    def arena_plan(self,v):
        i,o,mode,n,h=v;cap=aligned(n);b=os.pread(self.afd,cap,o)
        if len(b)!=cap or hashbytes(b[:n])!=h or any(b[n:]):raise ValueError('arena integrity')
        p=subprocess.run([self.planner,'extent'],input=struct.pack('<3I',mode,n,cap)+b,stdout=subprocess.PIPE,check=True).stdout
        nn=struct.unpack_from('<I',p)[0];a=p[4:]
        if len(a)!=cap or not 0<nn<=cap or any(a[nn:]):raise ValueError('arena inverse plan')
        # Directory's aligned length is the allocation geometry. A change in
        # aligned length would require new allocator semantics; fail preflight.
        if aligned(nn)!=cap:raise ValueError('arena inverse changes extent geometry')
        return [i,o,mode,nn,hashbytes(a[:nn])],(o,b,a)
    def prepare(self,op=None,*,verified=None):
        if self.statepath.exists():raise ValueError('inversion already pending')
        self.guard();raw=read_bounded(self.meta,META_MAX);m=unwrap(raw)
        # Reuse packed validation with the same descriptors, not a second lock.
        v=Store.__new__(Store);v.fd=self.fd;v.afd=self.afd;v.id=fileid(self.fd);v.bits=self.bits;v.count=self.count;v.maxmode=4+BASE_MAGIC.index(self.magic);v.m=m
        mp,_=v.validate(m);v.check_slots(mp)
        baseid=fileid(self.fd);arenaid=fileid(self.afd)
        # A global intent is published only after every shard has passed
        # preflight. Its checksummed identity is evidence under the coordinator
        # lock/barrier; never skip on ordinary single-shard start.
        if verified is not None:
            if not self.coordinated or op is None or op!=self.global_op or unwrap(read_bounded(self.root/'global-inversion',4096))['op']!=op:raise ValueError('preflight evidence requires global barrier')
            if (verified['root']!=str(self.root) or verified['bits']!=self.bits or
                verified['base']!=baseid or verified['arena']!=arenaid or
                verified['directory']!=hashbytes(raw) or
                verified.get('reserve')!=(reserve54.slot_id(self.reserve_root) if self.reserved else None)):
                raise ValueError('preflight evidence changed')
        else:
            cursor=0
            while cursor<self.count:
                n,_=self.plan(cursor,True);cursor+=n
            for item in m['map']:self.arena_plan(item)
        if baseid!=fileid(self.fd) or arenaid!=fileid(self.afd) or raw!=read_bounded(self.meta,META_MAX):raise ValueError('preflight changed')
        s={'v':1,'op':op or uuid.uuid4().hex,'bits':self.bits,'magic':self.magic,'count':self.count,'base':baseid,'arena':arenaid,'phase':'base','cursor':0,'directory':hashbytes(raw),'oldmap':m['map'],'map':m['map']}
        if self.reserved:s['reserve']=reserve54.slot_id(self.reserve_root)
        return s
    def start(self,wanted=''):
        atomic(self.statepath,wrap(self.prepare()),wanted,'intent')
    def commit(self,s,phase,cursor,mp,records,wanted):
        self.clean(s);self.guard()
        j={'op':s['op'],'before':hashbytes(wrap(s)),'phase':s['phase'],'cursor':s['cursor'],'next_phase':phase,'next_cursor':cursor,'map':mp,'writes':[[o,b,a] for o,b,a in records]}
        if self.patches and os.getenv('INV_PATCH_NATIVE','0')=='1':
            from patch55 import encode
            data=encode(j)
        else:
            data=patch54.encode(j) if self.patches else encode_redo(j)
        if len(data)>MAX_JOURNAL:raise ValueError('journal bound')
        self.maxjournal=max(self.maxjournal,len(data));self.journal_total+=len(data)
        if self.reserved:reserve54.publish(self.reserve_root,self.redo,data,wanted)
        else:atomic(self.redo,data,wanted,'redo')
        self.replay(wanted)
    def read_patch(self,phase,o,n):
        f=self.fd if phase=='base' else self.afd
        if not 0<=o<=os.fstat(f).st_size-n:raise ValueError('patch range')
        return os.pread(f,n,o)
    def replay(self,wanted=''):
        if not self.redo.exists():return
        s=self.state();self.validate_state(s);j=decode_redo(reserve54.load(self.reserve_root,read_bounded(self.redo,MAX_JOURNAL)),self.read_patch)
        if j['op']!=s['op'] or j['phase'] not in ('base','arena'):raise ValueError('redo identity')
        before=hashbytes(wrap(s))==j['before'];after=(s['phase'],s['cursor'],s['map'])==(j['next_phase'],j['next_cursor'],j['map'])
        if not before and not after:raise ValueError('stale inversion redo')
        if before and (s['phase'],s['cursor'])!=(j['phase'],j['cursor']):raise ValueError('cursor mismatch')
        f=self.fd if j['phase']=='base' else self.afd;size=os.fstat(f).st_size;records=[]
        for o,b,a in j['writes']:
            if type(o)!=int or o<0 or not 0<len(b)==len(a) or o+len(b)>size:raise ValueError('write bounds')
            actual=os.pread(f,len(b),o)
            if (after and actual!=a) or (before and not samebytes(actual,b,a)):raise ValueError('unexpected physical bytes')
            records.append((o,b,a))
        # Derive legal write ranges from fixed index geometry and original map.
        if j['phase']=='base':
            first=j['cursor'];stop=self.count if j['next_phase']=='arena' else j['next_cursor']
            if j['next_phase'] not in ('base','arena') or not 0<=first<stop<=self.count or stop-first>MAX_FRAMES or len(records)!=2 or (j['next_phase']=='arena' and j['next_cursor']!=0):raise ValueError('base transition')
            io,ib,ia=records[0];off,db,da=records[1]
            if io!=32+first*self.iw or len(ib)!=(stop-first)*self.iw or off<32+self.count*self.iw or len(db)>4<<20 or j['map']!=s['map']:raise ValueError('base ranges')
            if not all(span(index,self.iw,off,len(db),4+BASE_MAGIC.index(self.magic)) for index in (ib,ia)):raise ValueError('index geometry/data span')
        else:
            first=j['cursor'];stop=len(s['oldmap']) if j['next_phase']=='publish' else j['next_cursor']
            if j['next_phase'] not in ('arena','publish') or not 0<=first<stop<=len(s['oldmap']) or stop-first>ARENA_BATCH or len(records)!=stop-first or (j['next_phase']=='publish' and j['next_cursor']!=0):raise ValueError('arena transition')
            if len(j['map'])!=len(s['oldmap']) or j['map'][:first]!=s['map'][:first] or j['map'][stop:]!=s['map'][stop:]:raise ValueError('arena map range')
            for k,(o,b,a) in enumerate(records,first):
                i,pos,mode,n,h=s['oldmap'][k];ni,np,nm,nn,nh=j['map'][k]
                if (i,pos,mode)!=(ni,np,nm) or o!=pos or len(b)!=aligned(n) or aligned(nn)!=len(a) or hashbytes(b[:n])!=h or hashbytes(a[:nn])!=nh or any(a[nn:]):raise ValueError('arena record')
        if before:
            # The other file cannot have changed during this transaction.
            other=self.afd if f==self.fd else self.fd;key='arena' if f==self.fd else 'base'
            if fileid(other)!=s[key]:raise ValueError('unrelated backing changed')
            for k,(o,b,a) in enumerate(records):
                if a==b and not wanted:continue
                mid=len(a)//2;write_at(f,a[:mid],o);cut('half-write',wanted)
                if j['phase']=='base' and k==1:cut('half-data',wanted)
                write_at(f,a[mid:],o+mid);cut('write',wanted);self.submitted+=len(a)
            os.fdatasync(f);cut('data-sync',wanted)
            if j['phase']=='base':
                # Base data follows the index. Index updates are synchronized above.
                evict_completed(f,records[1][0],len(records[1][2]))
            elif not tmpfs_fd(f):os.posix_fadvise(f,0,0,os.POSIX_FADV_DONTNEED)
            ns=dict(s,phase=j['next_phase'],cursor=j['next_cursor'],map=j['map'],base=fileid(self.fd),arena=fileid(self.afd))
            atomic(self.statepath,wrap(ns),wanted,'cursor');self.chunks+=1
        else:self.clean(s)
        self.redo.unlink();cut('retire',wanted);syncdir(self.root);cut('retire-sync',wanted)
    def run(self,wanted='',max_chunks=None,*,retain_done=False):
        if max_chunks is not None and (type(max_chunks)!=int or max_chunks<1):raise ValueError('chunk budget')
        if not self.statepath.exists():return False  # resume never begins a new inversion
        initial_chunks=self.chunks
        self.replay(wanted)
        if max_chunks is not None and self.chunks-initial_chunks>=max_chunks:return False
        while True:
            s=self.state();self.clean(s);phase=s['phase'];cur=s['cursor']
            if phase=='base':
                n,r=self.plan(cur);end=cur+n;self.commit(s,'arena' if end==self.count else 'base',0 if end==self.count else end,s['map'],r,wanted)
            elif phase=='arena':
                if cur==len(s['oldmap']):atomic(self.statepath,wrap(dict(s,phase='publish',cursor=0)),wanted,'phase');continue
                stop=min(cur+ARENA_BATCH,len(s['oldmap']));mp=list(s['map']);r=[]
                for k in range(cur,stop):mp[k],rec=self.arena_plan(s['oldmap'][k]);r.append(rec)
                self.commit(s,'publish' if stop==len(mp) else 'arena',0 if stop==len(mp) else stop,mp,r,wanted)
            elif phase=='publish':
                raw=read_bounded(self.meta,META_MAX);m=unwrap(raw)
                # Old directory is authoritative only before final publication.
                # Persist exact after directory in state before writing it.
                if 'final' not in s:
                    if hashbytes(raw)!=s['directory']:raise ValueError('directory mismatch')
                    final=dict(m,base=fileid(self.fd),map=s['map'],pool=[[w,v^MASK] for w,v in m['pool']],epoch=m['epoch']+1)
                    s=dict(s,final=final);atomic(self.statepath,wrap(s),wanted,'final-plan')
                new=wrap(s['final'])
                if raw!=new:
                    if hashbytes(raw)!=s['directory']:raise ValueError('unexpected directory')
                    atomic(self.meta,new,wanted,'directory')
                atomic(self.statepath,wrap(dict(s,phase='done')),wanted,'done');continue
            else:
                if read_bounded(self.meta,META_MAX)!=wrap(s['final']):raise ValueError('final directory mismatch')
                if not retain_done:
                    self.statepath.unlink();cut('finish',wanted);syncdir(self.root)
                return True
            if max_chunks is not None and self.chunks-initial_chunks>=max_chunks:return False
