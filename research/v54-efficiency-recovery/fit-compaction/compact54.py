"""Bounded fit-only compaction of real V53/V54 frames. Cooperative owner only.
Explicit after-images of payload, index and pool; no new file format.
Unfittable frames remain in the authoritative pool. No power-loss claim.
"""
import fcntl, hashlib, json, os, pathlib, stat, struct, subprocess
from session54 import (BASE_MAGIC, HDR, MAX_POOL, MAX_REDO, atomic, cut, digest,
                       syncdir, read_bounded, encode_pool, decode_pool)
FRAME_WORDS=512
MAX_FRAMES=64
MAX_JOURNAL=4*1024*1024

def pwrite(fd,data,off):
    while data:
        n=os.pwrite(fd,data,off)
        if n<=0:raise OSError('short write')
        off+=n;data=data[n:]

def pread(fd,n,off):
    data=os.pread(fd,n,off)
    if len(data)!=n:raise ValueError('short read')
    return data

def index_decode(raw,width):
    if width==16:
        off,lm,cap=struct.unpack('<QII',raw)
    else:
        off,meta=struct.unpack('<II',raw)
        if meta>>26:raise ValueError('index reserved bits')
        lm=(meta&8191)|(((meta>>23)&7)<<24);cap=((meta>>13)&1023)*8
    if not 0<(lm&0xffffff)<=cap<=4112 or cap%8 or lm>>24>(5 if width==8 else 4):raise ValueError('index bounds')
    if lm>>24==1 and lm&0xffffff!=4096:raise ValueError('raw size')
    return off,lm,cap

def index_encode(off,lm,cap,width):
    return struct.pack('<QII',off,lm,cap) if width==16 else struct.pack('<II',off,(lm&0xffffff)|((cap//8)<<13)|((lm>>24)<<23))

class Compactor:
    def __init__(self,base):
        self.base=pathlib.Path(base).resolve(strict=True)
        self.side=pathlib.Path(str(self.base)+'.pool');self.redo=pathlib.Path(str(self.base)+'.compact-redo')
        self.lock=self.fd=None
        try:
            self.lock=os.open(str(self.base)+'.session-lock',os.O_RDWR|os.O_CREAT|os.O_NOFOLLOW,0o600)
            fcntl.flock(self.lock,fcntl.LOCK_EX|fcntl.LOCK_NB)
            if pathlib.Path(str(self.base)+'.redo').exists():raise ValueError('recover mutation first')
            self.fd=os.open(self.base,os.O_RDWR|os.O_NOFOLLOW|os.O_NONBLOCK)
            s=os.fstat(self.fd)
            if not stat.S_ISREG(s.st_mode):raise ValueError('base type')
            self.header=pread(self.fd,32,0);magic,bits,block,count=HDR.unpack(self.header)
            if magic not in BASE_MAGIC or block!=4096 or not 0<bits<=8000*4194304 or bits%4194304 or count!=bits//32768:raise ValueError('header')
            self.width=16 if magic==BASE_MAGIC[0] else 8;self.count=count;self.words=bits//64
            self.identity=[s.st_dev,s.st_ino,s.st_size,self.header.hex()]
        except BaseException:self.close();raise
    def close(self):
        if self.fd is not None:os.close(self.fd);self.fd=None
        if self.lock is not None:os.close(self.lock);self.lock=None
    def __enter__(self):return self
    def __exit__(self,*args):self.close()
    def check(self):
        for s in (os.fstat(self.fd),self.base.stat()):
            if [s.st_dev,s.st_ino,s.st_size,self.header.hex()]!=self.identity:raise ValueError('base identity')
        if pread(self.fd,32,0)!=self.header:raise ValueError('header changed')
    def guard(self):
        fs=os.statvfs(self.base.parent)
        if fs.f_bavail*fs.f_frsize < (1<<30)+2*MAX_JOURNAL:raise RuntimeError('disk reserve')
        cg=pathlib.Path('/sys/fs/cgroup')
        if (cg/'memory.max').exists():
            limit=(cg/'memory.max').read_text().strip()
            if limit!='max' and int(limit)-int((cg/'memory.current').read_text()) < (512<<20)+2*MAX_JOURNAL:raise RuntimeError('memory reserve')
    def index(self,i):return pread(self.fd,self.width,32+i*self.width)
    def recover(self,wanted=''):
        if not self.redo.exists():return False
        self.check();r=read_bounded(self.redo,MAX_JOURNAL)
        if len(r)<32 or digest(r[:-32])!=r[-32:]:raise ValueError('journal checksum')
        j=json.loads(r[:-32]);
        if j['version']!=1 or j['identity']!=self.identity or not 1<=len(j['frames'])<=MAX_FRAMES:raise ValueError('journal identity/count')
        old=bytes.fromhex(j['pool_before']);new=bytes.fromhex(j['pool_after']);op=decode_pool(old,self.words);np=decode_pool(new,self.words)
        actual=read_bounded(self.side,MAX_POOL)
        if actual not in (old,new):raise ValueError('stale pool')
        records=[];last=-1;lastend=0;removed=set()
        for i,bi,ai,bp,ap in j['frames']:
            if type(i)!=int or not last<i<self.count:raise ValueError('frame order')
            last=i;bi,ai,bp,ap=map(bytes.fromhex,(bi,ai,bp,ap))
            if len(bi)!=self.width or len(ai)!=self.width:raise ValueError('index length')
            off,_,cap=index_decode(bi,self.width);off2,_,cap2=index_decode(ai,self.width)
            if off!=off2 or cap!=cap2 or off<32+self.count*self.width or off<lastend or off+cap>self.identity[2] or len(bp)!=cap or len(ap)!=cap:raise ValueError('frame extent')
            lastend=off+cap
            def compatible(current,before,after):return all(c==b or c==a for c,b,a in zip(current,before,after))
            if not compatible(self.index(i),bi,ai) or not compatible(pread(self.fd,cap,off),bp,ap):raise ValueError('stale frame')
            affected={w for w in range(i*FRAME_WORDS,(i+1)*FRAME_WORDS) if w in op}
            if not affected:raise ValueError('no replacement words')
            removed.update(affected);records.append((i,off,ai,ap))
        if {w:v for w,v in op.items() if w not in removed}!=np:raise ValueError('pool removal mismatch')
        self.guard()
        for i,off,ai,ap in records:
            half=len(ap)//2;pwrite(self.fd,ap[:half],off);cut('half-frame',wanted);pwrite(self.fd,ap[half:],off+half);cut('frame',wanted)
            pos=32+i*self.width;half=len(ai)//2;pwrite(self.fd,ai[:half],pos);cut('half-index',wanted);pwrite(self.fd,ai[half:],pos+half);cut('index',wanted)
        os.fdatasync(self.fd);cut('base-sync',wanted)
        atomic(self.side,new,wanted,'pool');self.redo.unlink();cut('unlink',wanted);syncdir(self.redo.parent);cut('unlink-sync',wanted)
        return True
    def compact(self,helper,start=0,wanted=''):
        self.recover();self.check();self.guard()
        old=read_bounded(self.side,MAX_POOL);pool=decode_pool(old,self.words);new=dict(pool);groups={}
        if type(start)!=int or not 0<=start<=self.count:raise ValueError('start frame')
        for w,v in pool.items():
            i=w//FRAME_WORDS
            if i<start:continue
            if i not in groups and len(groups)>=MAX_FRAMES:break
            groups.setdefault(i,[]).append((w%FRAME_WORDS,v))
        if not groups:return {'frames':0,'fit':0,'removed':0,'remaining':len(pool),'next':None}
        rec=[];p=subprocess.Popen([str(pathlib.Path(helper).resolve()),str(self.fd)],pass_fds=(self.fd,),stdin=subprocess.PIPE,stdout=subprocess.PIPE,text=True,bufsize=1)
        try:
            if p.stdout.readline().strip()!=f'READY {self.words*64}':raise ValueError('planner rejected base')
            for i,entries in groups.items():
                p.stdin.write(f'{i} {len(entries)}\n'+''.join(f'{w} {v:016x}\n' for w,v in entries));p.stdin.flush()
                line=p.stdout.readline(8400).strip()
                if line=='SKIP':continue
                status,off,cap,lm,hexdata=line.split();off,cap,lm=map(int,(off,cap,lm));ap=bytes.fromhex(hexdata)
                bi=self.index(i);o,_,c=index_decode(bi,self.width);ai=index_encode(off,lm,cap,self.width)
                if status!='FIT' or (o,c)!=(off,cap) or len(ap)!=cap or index_decode(ai,self.width)!=(off,lm,cap):raise ValueError('planner extent')
                rec.append([i,bi.hex(),ai.hex(),pread(self.fd,cap,off).hex(),ap.hex()])
                for w,_ in entries:del new[i*FRAME_WORDS+w]
            p.stdin.close();p.stdout.close()
            if p.wait(timeout=5):raise ValueError('planner exit')
        finally:
            if p.poll() is None:p.kill();p.wait()
        if rec:
            data=json.dumps({'version':1,'identity':self.identity,'frames':rec,'pool_before':old.hex(),'pool_after':encode_pool(new,self.words).hex()},separators=(',',':')).encode()
            if len(data)+32>MAX_JOURNAL:raise ValueError('journal bound')
            if read_bounded(self.side,MAX_POOL)!=old:raise ValueError('pool changed')
            atomic(self.redo,data+digest(data),wanted,'redo');self.recover(wanted)
        return {'frames':len(groups),'fit':len(rec),'removed':len(pool)-len(new),'remaining':len(new),'next':max(groups)+1}
