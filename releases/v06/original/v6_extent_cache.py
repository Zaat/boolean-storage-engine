"""Disk-backed variable-extent and write-back cache prototype (buffered IO, fsync on flush).
Separate from C full-capacity engine; no crash recovery or concurrency yet."""
import os, tempfile, random, time, collections, json, zlib, bisect
B=16384; N=1024; CAP=64; OPS=12000

def encode(b):
    if b.count(b[:1])==len(b): return b'C'+bytes(b[:1])
    c=zlib.compress(b,1)
    return b'Z'+c if len(c)<len(b) else b'R'+bytes(b)
def decode(c):
    return bytearray(c[1:]*B if c[0]==67 else zlib.decompress(c[1:]) if c[0]==90 else c[1:])
class Store:
    def __init__(self):
        self.f=tempfile.TemporaryFile(dir='/mnt/data'); self.fd=self.f.fileno(); self.index={}; self.free=[]; self.end=0; self.relocations=0; self.writes=0
    def release(self,o,n):
        i=bisect.bisect_left(self.free,(o,n)); self.free.insert(i,(o,n))
        if i and sum(self.free[i-1])==o:
            p,m=self.free[i-1]; self.free[i-1:i+1]=[(p,m+n)]; i-=1
        if i+1<len(self.free) and sum(self.free[i])==self.free[i+1][0]:
            p,m=self.free[i]; self.free[i:i+2]=[(p,m+self.free[i+1][1])]
        if self.free and sum(self.free[-1])==self.end:
            self.end=self.free.pop()[0]; os.ftruncate(self.fd,self.end)
    def put(self,k,b):
        c=encode(b); n=(len(c)+63)&~63; old=self.index.get(k)
        if old and n<=old[1]:
            o,oldn,_=old
            if n<oldn:self.release(o+n,oldn-n)
        else:
            choices=[(m,i,o) for i,(o,m) in enumerate(self.free) if m>=n]
            if choices:
                m,i,o=min(choices); self.free.pop(i)
                if m>n:self.free.insert(i,(o+n,m-n))
            else:o=self.end; self.end+=n
            if old:self.release(old[0],old[1]); self.relocations+=1
        w=os.pwrite(self.fd,c+b'\0'*(n-len(c)),o); assert w==n
        self.writes+=w; self.index[k]=(o,n,len(c))
    def get(self,k):
        o,n,l=self.index[k]; c=os.pread(self.fd,l,o); assert len(c)==l; return decode(c)
    def compact(self):
        # Repack live extents into a new file; old file remains valid until copy completes.
        f=tempfile.TemporaryFile(dir='/mnt/data'); fd=f.fileno(); index={}; end=0
        for k,(o,n,l) in sorted(self.index.items(),key=lambda x:x[1][0]):
            data=os.pread(self.fd,n,o); assert len(data)==n
            assert os.pwrite(fd,data,end)==n; index[k]=(end,n,l); end+=n
        os.fsync(fd); self.f.close(); self.f=f; self.fd=fd; self.index=index; self.end=end; self.free=[]
    def flush(self):os.fsync(self.fd)
    def stats(self):return dict(file_bytes=self.end,live_extent_bytes=sum(x[1] for x in self.index.values()),encoded_bytes=sum(x[2] for x in self.index.values()),free_bytes=sum(n for o,n in self.free),relocations=self.relocations,write_bytes=self.writes)
    def close(self):self.f.close()
def test(policy,initial,ops):
    s=Store()
    for k,b in enumerate(initial):s.put(k,b)
    s.flush(); s.writes=s.relocations=0
    cache=collections.OrderedDict(); ghost=collections.OrderedDict(); recent=collections.deque(maxlen=256); hits=0; misses=0; bypass=0; evicts=0; start=time.perf_counter()
    for k,p,bit in ops:
        hit=k in cache; recent.append(int(hit or k in ghost))
        if hit:
            hits+=1; b=cache.pop(k); cache[k]=b; b[p]^=1<<bit; continue
        misses+=1; b=s.get(k); b[p]^=1<<bit
        # Under low locality, bypass first touches to avoid evicting useful hot pages.
        admit=policy=='lru' or (policy=='adaptive' and (k in ghost or (len(recent)>=64 and sum(recent)>=.25*len(recent))))
        ghost.pop(k,None); ghost[k]=None
        if len(ghost)>CAP*4:ghost.popitem(last=False)
        if admit:
            if len(cache)==CAP:
                old,v=cache.popitem(last=False);s.put(old,v);evicts+=1
            cache[k]=b
        else:s.put(k,b);bypass+=1
    for k,b in cache.items():s.put(k,b)
    s.flush(); dt=time.perf_counter()-start
    expected=[bytearray(b) for b in initial]
    for k,p,bit in ops:expected[k][p]^=1<<bit
    errors=sum(s.get(k)!=b for k,b in enumerate(expected)); assert errors==0
    print(json.dumps(dict(policy=policy,seconds=dt,updates_per_s=len(ops)/dt,hits=hits,misses=misses,bypass=bypass,evictions=evicts,errors=errors,**s.stats())),flush=True);s.close()
def shifts():
    s=Store();r=random.Random(83); expected=[bytearray(B) for _ in range(128)]
    for i,b in enumerate(expected):s.put(i,b)
    for label in ('constant','random','mixed','constant_again'):
        if label!='constant':
            for i in range(128):
                b=bytearray(r.randbytes(B)) if label=='random' else bytearray(r.randbytes(B//2)+bytes(B//2)) if label=='mixed' else bytearray(B)
                expected[i]=b;s.put(i,b)
        s.flush();errors=sum(s.get(i)!=b for i,b in enumerate(expected));assert errors==0
        print(json.dumps(dict(distribution=label,errors=errors,**s.stats())),flush=True)
    before=s.end; s.compact(); errors=sum(s.get(i)!=b for i,b in enumerate(expected)); assert errors==0
    print(json.dumps(dict(distribution='compacted',before_bytes=before,errors=errors,**s.stats())),flush=True)
    s.close()
if __name__=='__main__':
    shifts();r=random.Random(11);initial=[bytearray(r.randbytes(B//2)+bytes(B//2)) for _ in range(N)];r=random.Random(43)
    ops=[(r.randrange(16) if (i//3000)%2==0 and r.random()<.9 else r.randrange(N),r.randrange(B),r.randrange(8)) for i in range(OPS)]
    for policy in ('direct','lru','adaptive'):test(policy,initial,ops)
