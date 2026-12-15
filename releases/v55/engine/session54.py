"""Single-shard, single-owner V53/V54 session. No generator in read/update path.
All writes are authoritative full replacement words. Legacy writers must NOT
run concurrently or while a redo is pending. RAM backing is volatile.
"""
import fcntl, hashlib, itertools, os, pathlib, stat, struct, subprocess

CAP = 16000
BATCH = 4096
U64 = (1 << 64) - 1
POOL_MAGIC = 0x31504f4f50303456
BASE_MAGIC = (0x314b4c4233355653, 0x314b4c4234355653, 0x314b4c4236515653, 0x314b4c4237515653)
HDR = struct.Struct('<QQQQ')
ENTRY = struct.Struct('<QQ')
REDO = struct.Struct('<8sQQQQQQ32s32s')
REDO_MAGIC = b'V54POOL1'
MAX_POOL = HDR.size + CAP * ENTRY.size
MAX_REDO = REDO.size + MAX_POOL + 32

def digest(b): return hashlib.sha256(b).digest()

def checksum(entries, words):
    h = 14695981039346656037
    for b in entries: h = ((h ^ b) * 1099511628211) & U64
    return h ^ words ^ (len(entries)//16)

def encode_pool(pool, words):
    if len(pool)>CAP: raise ValueError('pool capacity')
    raw = b''.join(ENTRY.pack(w,v) for w,v in sorted(pool.items()))
    return HDR.pack(POOL_MAGIC,words,len(pool),checksum(raw,words))+raw

def decode_pool(raw, words):
    if len(raw)<HDR.size or len(raw)>MAX_POOL: raise ValueError('pool size')
    magic,nwords,n,cs=HDR.unpack_from(raw)
    body=raw[HDR.size:]
    if magic!=POOL_MAGIC or nwords!=words or n>CAP or len(body)!=n*16 or checksum(body,words)!=cs:
        raise ValueError('pool integrity')
    p={}; last=-1
    for w,v in ENTRY.iter_unpack(body):
        if not last<w<words: raise ValueError('pool order/range')
        p[w]=v; last=w
    return p

def read_bounded(path,limit):
    fd=os.open(path,os.O_RDONLY|os.O_NOFOLLOW|os.O_NONBLOCK)
    with os.fdopen(fd,'rb') as f:
        if not stat.S_ISREG(os.fstat(f.fileno()).st_mode): raise ValueError('not regular file')
        raw=f.read(limit+1)
    if len(raw)>limit: raise ValueError('file too large')
    return raw

def cut(point,wanted):
    if point==wanted: os._exit(91)

def syncdir(path):
    fd=os.open(path,os.O_RDONLY|os.O_DIRECTORY)
    try: os.fsync(fd)
    finally: os.close(fd)

def atomic(path,data,wanted='',prefix=''):
    tmp=path.with_name(path.name+'.tmp')
    fd=os.open(tmp,os.O_WRONLY|os.O_CREAT|os.O_TRUNC|os.O_NOFOLLOW|os.O_NONBLOCK,0o600)
    with os.fdopen(fd,'wb') as f:
        if not stat.S_ISREG(os.fstat(f.fileno()).st_mode): raise ValueError('not regular temporary file')
        f.write(data);cut(prefix+'-write',wanted);f.flush();os.fsync(f.fileno());cut(prefix+'-sync',wanted)
    os.replace(tmp,path);cut(prefix+'-rename',wanted)
    syncdir(path.parent);cut(prefix+'-dirsync',wanted)

class Session:
    def __init__(self,base,worker,cutpoint=''):
        self.base=pathlib.Path(base).resolve(strict=True)
        self.side=pathlib.Path(str(self.base)+'.pool');self.redo=pathlib.Path(str(self.base)+'.redo')
        self.lock=None;self.fd=None;self.proc=None;self.poisoned=False
        try:
            self.lock=os.open(str(self.base)+'.session-lock',os.O_RDWR|os.O_CREAT|os.O_NOFOLLOW,0o600)
            fcntl.flock(self.lock,fcntl.LOCK_EX|fcntl.LOCK_NB)
            if pathlib.Path(str(self.base)+'.compact-redo').exists():raise ValueError('compaction recovery required')
            self.fd=os.open(self.base,os.O_RDONLY|os.O_NOFOLLOW|os.O_NONBLOCK)
            s=os.fstat(self.fd)
            if not stat.S_ISREG(s.st_mode):raise ValueError('base not regular')
            magic,bits,block,n=HDR.unpack(os.pread(self.fd,HDR.size,0))
            if magic not in BASE_MAGIC or not 0<bits<=8000*4194304 or block!=4096 or bits%4194304 or n!=bits//32768:raise ValueError('base header')
            self.bits=bits;self.words=bits//64
            self.identity=self.base_identity(s)
            # Validate base index before publishing recovery data.
            self.proc=subprocess.Popen([str(pathlib.Path(worker).resolve()),str(self.fd)],pass_fds=(self.fd,),stdin=subprocess.PIPE,stdout=subprocess.PIPE,text=True,bufsize=1)
            if self.proc.stdout.readline().strip()!=f'READY {bits}':raise ValueError('worker rejected base')
            self.recover(cutpoint)
            self.raw=read_bounded(self.side,MAX_POOL);self.pool=decode_pool(self.raw,self.words)
        except BaseException:self.close();raise
    def close(self):
        if self.proc is not None:
            self.proc.stdin.close();self.proc.stdout.close()
            try:self.proc.wait(timeout=3)
            except subprocess.TimeoutExpired:self.proc.kill();self.proc.wait()
            self.proc=None
        if self.fd is not None:os.close(self.fd);self.fd=None
        if self.lock is not None:os.close(self.lock);self.lock=None
    def __enter__(self):return self
    def __exit__(self,*args):self.close()
    def ready(self):
        if self.poisoned or self.proc is None:raise RuntimeError('reopen required')
    def base_identity(self,s):
        return (s.st_dev,s.st_ino,s.st_size,self.bits,s.st_mtime_ns,s.st_ctime_ns)
    def check_base(self):
        if (self.base_identity(os.fstat(self.fd))!=self.identity or
            self.base_identity(self.base.stat())!=self.identity):raise ValueError('base changed')
    def guard(self):
        fs=os.statvfs(self.base.parent)
        if fs.f_bavail*fs.f_frsize < (1<<30)+2*MAX_REDO:raise RuntimeError('disk reserve')
        cg=pathlib.Path('/sys/fs/cgroup')
        if (cg/'memory.max').exists():
            limit=(cg/'memory.max').read_text().strip()
            if limit!='max' and int(limit)-int((cg/'memory.current').read_text()) < (512<<20)+2*MAX_REDO:raise RuntimeError('memory reserve')
    def recover(self,wanted=''):
        if not self.redo.exists():return
        r=read_bounded(self.redo,MAX_REDO)
        if len(r)<REDO.size+HDR.size+32 or digest(r[:-32])!=r[-32:]:raise ValueError('redo integrity')
        magic,dev,ino,size,bits,mtime,ctime,before,after=REDO.unpack_from(r);new=r[REDO.size:-32]
        self.check_base()
        if magic!=REDO_MAGIC or (dev,ino,size,bits,mtime,ctime)!=self.identity or digest(new)!=after:raise ValueError('redo identity')
        decode_pool(new,self.words)
        old=read_bounded(self.side,MAX_POOL);decode_pool(old,self.words)
        if digest(old) not in (before,after):raise ValueError('redo stale')
        if digest(old)!=after:
            self.guard();atomic(self.side,new,wanted,'pool')
        else:syncdir(self.side.parent)
        self.redo.unlink();cut('unlink',wanted);syncdir(self.redo.parent);cut('unlink-sync',wanted)
    def baseword(self,w):
        self.ready();self.proc.stdin.write(f'{w}\n');self.proc.stdin.flush()
        line=self.proc.stdout.readline().strip()
        if len(line)!=16:raise RuntimeError('worker read failure')
        return int(line,16)
    def word(self,w):
        self.ready()
        if type(w)!=int or not 0<=w<self.words:raise ValueError('word address')
        return self.pool[w] if w in self.pool else self.baseword(w)
    def read(self,bit):
        if type(bit)!=int or not 0<=bit<self.bits:raise ValueError('bit address')
        return (self.word(bit//64)>>(bit%64))&1
    def flip(self,addresses,wanted=''):
        self.ready();a=list(itertools.islice(addresses,BATCH+1))
        if not 0<len(a)<=BATCH or any(type(b)!=int or not 0<=b<self.bits for b in a):raise ValueError('batch addresses')
        new=dict(self.pool)
        for b in a:
            w=b//64;v=new[w] if w in new else self.baseword(w)
            new[w]=v^(1<<(b%64))
        if len(new)>CAP:raise ValueError('pool capacity')
        data=encode_pool(new,self.words)
        if data==self.raw:return
        self.check_base();self.guard()
        if self.redo.exists() or read_bounded(self.side,MAX_POOL)!=self.raw:raise RuntimeError('external writer or pending redo')
        head=REDO.pack(REDO_MAGIC,*self.identity,digest(self.raw),digest(data))+data
        self.poisoned=True
        atomic(self.redo,head+digest(head),wanted,'redo');self.recover(wanted)
        self.pool=new;self.raw=data;self.poisoned=False
