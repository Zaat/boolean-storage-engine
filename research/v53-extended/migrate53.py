"""Exclusive-owner RUN6-only conversion prototype. Disposable stores only.
No normal-engine concurrency, no power-loss or general format guarantee."""
import os,sys,struct,json,hashlib,subprocess,fcntl
from pathlib import Path
OLD=0x314b4c4237345653; NEW=0x314b4c4233355653; BUSY=0x4d49475241544535
H=struct.Struct('<QQQQ'); E=struct.Struct('<QII'); POOL=struct.Struct('<QQQQ')
BATCH=int(os.environ.get("V53_BATCH", "128")); MAX_J=24*1024*1024
if not 1<=BATCH<=4096:raise ValueError("batch limit")

def ck(ok,msg):
    if not ok: raise ValueError(msg)
def syncdir(p):
    fd=os.open(p,os.O_RDONLY|os.O_DIRECTORY);os.fsync(fd);os.close(fd)
def wr(fd,b,off):
    while b:
        n=os.pwrite(fd,b[:17] if os.environ.get("SHORT_WRITE") else b,off);ck(n>0,'short write');off+=n;b=b[n:]
def rd(fd,n,off):
    b=os.pread(fd,n,off);ck(len(b)==n,'short read');return b
def wrap(b):return hashlib.sha256(b).digest()+b
def unwrap(b):ck(len(b)>=32 and hashlib.sha256(b[32:]).digest()==b[:32],'checksum');return b[32:]
def atomic(path,b):
    t=path.with_suffix(path.suffix+'.tmp');fd=os.open(t,os.O_WRONLY|os.O_CREAT|os.O_TRUNC|os.O_NOFOLLOW,0o600)
    try:wr(fd,wrap(b),0);os.fsync(fd)
    finally:os.close(fd)
    os.replace(t,path);syncdir(path.parent)
def save(path,s):atomic(path,json.dumps(s,sort_keys=True).encode())
def load(path):return json.loads(unwrap(path.read_bytes()))
def crash(point):
    if os.environ.get('CRASH')==point:os._exit(77)
def pool_hash(path,words):
    b=path.read_bytes();ck(len(b)>=32,'pool short');m,w,n,c=POOL.unpack_from(b);ck(m==0x31504f4f50303456 and w==words and n<=16000 and len(b)==32+n*16,'pool header');h=14695981039346656037
    for a in b[32:]:h=((h^a)*1099511628211)&((1<<64)-1)
    ck((h^w^n)==c,'pool checksum');prev=-1
    for i in range(n):
        v,_=struct.unpack_from('<QQ',b,32+i*16);ck(prev<v<words,'pool bounds');prev=v
    return hashlib.sha256(b).hexdigest()
def guard(path):
    # A same-tier journal, not extra quota. Existing reserve stays untouched.
    st=os.statvfs(path.parent); free=st.f_bavail*st.f_frsize
    reserve=(1024**3 if not str(path).startswith('/dev/shm/') else 0)
    ck(free>=reserve+32*1024**2,'scratch free-space guard')
    cur=int(Path('/sys/fs/cgroup/memory.current').read_text());lim=int(Path('/sys/fs/cgroup/memory.max').read_text())
    ck(cur+512*1024**2+64*1024**2<=lim,'memory guard')
def migrate(path,helper):
    guard(path)
    state=Path(str(path)+'.state');journal=Path(str(path)+'.redo');lock=Path(str(path)+'.lock');pool=Path(str(path)+'.pool')
    # Lock applies to this prototype only; all other processes must be stopped.
    lf=os.open(lock,os.O_CREAT|os.O_RDWR|os.O_NOFOLLOW,0o600);fcntl.flock(lf,fcntl.LOCK_EX|fcntl.LOCK_NB)
    fd=os.open(path,os.O_RDWR|os.O_NOFOLLOW)
    try:
        st=os.fstat(fd);magic,bits,blk,count=H.unpack(rd(fd,32,0));ck(blk==4096 and bits==count*32768 and 0<count<=1000000,'geometry');start=32+count*16;identity=[st.st_dev,st.st_ino,bits,count];ph=pool_hash(pool,bits//64)
        if state.exists():
            s=load(state);ck(s['id']==identity and s['pool']==ph,'identity/pool changed')
            ck(0<=s['i']<=count and start<=s['dst']<=s['src']<=s['size'] and start<=st.st_size<=s['size'],'state bounds')
        else:
            ck(magic==OLD and not journal.exists(),'not original');cursor=start
            for i in range(count):
                off,lm,cap=E.unpack(rd(fd,16,32+16*i));n=lm&0xffffff;ck(off==cursor and lm>>24==3 and 0<n<=cap<=4112 and cap%8==0,'unsupported source extent');cursor+=cap
            ck(cursor==st.st_size,'source size');s=dict(id=identity,pool=ph,size=cursor,i=0,src=start,dst=start,done=False);save(state,s);crash('state')
        if s['done']:
            ck(magic==NEW and st.st_size==s['dst'] and not journal.exists(),'completed state');return
        ck(magic in (OLD,BUSY,NEW),'magic');ck(magic!=NEW or s['i']==count,'premature new magic')
        if magic==OLD:ck(s['i']==0 and not journal.exists(),'old header after progress');wr(fd,struct.pack('<Q',BUSY),0);os.fdatasync(fd);crash('busy')
        while s['i']<count or journal.exists():
            guard(path)
            if journal.exists():
                ck(journal.stat().st_size<=MAX_J,'redo bound');raw=unwrap(journal.read_bytes());ml=struct.unpack_from('<I',raw)[0];ck(ml<=4096 and 4+ml<=len(raw),'redo metadata');meta=json.loads(raw[4:4+ml]);payload=raw[4+ml:];a,b=meta['old'],meta['new'];ck(a['id']==identity and a['pool']==ph and b['id']==identity and b['pool']==ph,'redo identity');ck(s==a or s==b,'stale redo');ck(0<=a['i']<b['i']<=count and b['i']-a['i']<=BATCH and start<=a['dst']<=a['src']<=b['src']<=a['size'] and a['dst']<=b['dst']<=b['src'] and b['dst']-a['dst']<=b['src']-a['src'] and a['size']==b['size']==s['size'],'redo range');ni=(b['i']-a['i'])*16;ck(len(payload)==ni+b['dst']-a['dst'],'redo length');ix,data=payload[:ni],payload[ni:];cur=a['dst'];
                for j in range(0,ni,16):
                    off,lm,cap=E.unpack_from(ix,j);ck(off==cur and lm>>24 in (3,4) and 0<(lm&0xffffff)<=cap<=4112 and cap%8==0,'redo index');cur+=cap
                ck(cur==b['dst'],'redo end')
                if s==a:
                    half=len(data)//2;wr(fd,data[:half],a['dst']);crash('partial_payload');
                    if os.environ.get('FAIL_ENOSPC'):raise OSError(28,'injected ENOSPC after partial payload')
                    wr(fd,data[half:],a['dst']+half);crash('payload');half=len(ix)//2;wr(fd,ix[:half],32+16*a['i']);crash('partial_index');wr(fd,ix[half:],32+16*a['i']+half);crash('index');os.fdatasync(fd);crash('sync');ck(rd(fd,len(data),a['dst'])==data and rd(fd,len(ix),32+16*a['i'])==ix,'redo readback');save(state,b);s=b;crash('progress')
                else:ck(rd(fd,len(data),a['dst'])==data and rd(fd,len(ix),32+16*a['i'])==ix,'committed redo mismatch')
                journal.unlink();syncdir(path.parent);crash('unlink');continue
            if s['i']==count:break
            end=min(s['i']+BATCH,count);src=s['src'];dst=s['dst'];request=bytearray();oldcaps=[]
            for i in range(s['i'],end):
                off,lm,cap=E.unpack(rd(fd,16,32+16*i));n=lm&0xffffff;ck(off==src and lm>>24==3 and 0<n<=cap<=4112 and cap%8==0,'unread extent');request+=struct.pack('<II',3,n)+rd(fd,n,off);oldcaps.append(cap);src+=cap
            result=subprocess.run([helper],input=request,stdout=subprocess.PIPE,check=True,timeout=15).stdout;pos=0;ix=bytearray();data=bytearray()
            for cap0 in oldcaps:
                ck(pos+8<=len(result),'helper header');mode,n=struct.unpack_from('<II',result,pos);pos+=8;cap=(n+7)&~7;ck(mode in (3,4) and 0<n<=cap<=cap0 and pos+n<=len(result),'helper result');ix+=E.pack(dst,mode<<24|n,cap);data+=result[pos:pos+n]+bytes(cap-n);pos+=n;dst+=cap
            ck(pos==len(result) and dst<=src,'forward overlap');b=dict(s,i=end,src=src,dst=dst);m=json.dumps(dict(old=s,new=b),sort_keys=True).encode();r=struct.pack('<I',len(m))+m+ix+data;ck(len(r)+32<=MAX_J,'redo cap');crash('before_intent');atomic(journal,r);crash('intent')
        ck(s['i']==count and s['src']==s['size'],'finish cursor');os.ftruncate(fd,s['dst']);os.fdatasync(fd);crash('truncate');wr(fd,struct.pack('<Q',NEW),0);os.fdatasync(fd);crash('final_header');save(state,dict(s,done=True));crash('final_state');ck(pool_hash(pool,bits//64)==ph,'pool changed')
    finally:os.close(fd);os.close(lf)
if __name__=='__main__':
    try:migrate(Path(sys.argv[1]),sys.argv[2])
    except Exception as e:print('REFUSE',str(e),file=sys.stderr);sys.exit(2)
