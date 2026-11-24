"""Packed extents with native V17 codec and explicit persistent index.
Clean sync/reopen supported, not crash-atomic; use SQLite for transactional durability.
"""
from v17_compressed import *
import bisect
HEADER=struct.Struct('<8sQQ'); ENTRY=struct.Struct('<QII'); MAGIC=b'V18PACK\0'
def align(n):return (n+7)&~7
def writeall(fd,b,o):
    b=memoryview(b)
    while b:
        n=os.pwrite(fd,b,o)
        if n<=0:raise OSError('short write')
        o+=n;b=b[n:]
def readall(fd,n,o):
    b=os.pread(fd,n,o)
    if len(b)!=n:raise OSError('short read')
    return b
class PackedStore(Store):
    def __init__(self,path,nbytes,create,cap):
        if nbytes<=0 or nbytes%PAGE:raise ValueError('size must be page multiple')
        self.path=path;self.n=nbytes;self.codec=Codec();self.cap=max(1,cap//PAGE);self.cache=collections.OrderedDict();self.dirty=set();self.hits=self.misses=self.evictions=self.flushes=self.encoded_written=0
        self.count=nbytes//PAGE;self.base=align(HEADER.size+self.count*ENTRY.size);self.free=[];self.reused=0;self.compactions=0;self.compacted_bytes=0;self.fd=os.open(path,os.O_RDWR|(os.O_CREAT|os.O_EXCL if create else 0),0o600)
        if create:
            z=self.codec.encode(bytearray(PAGE));sz=align(len(z));self.end=self.base+self.count*sz
            self.idx=[(self.base+i*sz,len(z),sz) for i in range(self.count)]
            for i in range(0,self.count,4096):
                writeall(self.fd,(z+b'\0'*(sz-len(z)))*min(4096,self.count-i),self.base+i*sz)
            self.sync()
        else:
            magic,stored,count=HEADER.unpack(readall(self.fd,HEADER.size,0))
            if (magic,stored,count)!=(MAGIC,nbytes,self.count):raise ValueError('bad index header')
            self.idx=list(ENTRY.iter_unpack(readall(self.fd,self.count*ENTRY.size,HEADER.size)));self.end=os.fstat(self.fd).st_size
            self.rebuild()
    def rebuild(self):
        cursor=self.base;self.free=[]
        for o,n,c in sorted(self.idx):
            if o<cursor or n<16 or n>PAGE+16 or c!=align(n) or o+c>self.end:raise ValueError('invalid extent')
            if o>cursor:self.free.append((o-cursor,cursor))
            cursor=o+c
        if self.end>cursor:self.free.append((self.end-cursor,cursor))
        self.free.sort()
    def alloc(self,n):
        j=bisect.bisect_left(self.free,(n,0))
        if j==len(self.free):o=self.end;self.end+=n;return o
        c,o=self.free.pop(j);self.reused+=n
        if c>n:bisect.insort(self.free,(c-n,o+n))
        return o
    def flush(self,i,p):
        if i not in self.dirty:return
        b=self.codec.encode(p);n=len(b);c=align(n);o,oldn,oldc=self.idx[i]
        if c>oldc:
            new=self.alloc(c);bisect.insort(self.free,(oldc,o));o=new
        elif c<oldc:bisect.insort(self.free,(oldc-c,o+c))
        writeall(self.fd,b+b'\0'*(c-n),o);self.idx[i]=(o,n,c);self.dirty.remove(i);self.flushes+=1;self.encoded_written+=n
    def page(self,i):
        if i in self.cache:self.hits+=1;self.cache.move_to_end(i);return self.cache[i]
        self.misses+=1;o,n,_=self.idx[i];p=self.codec.decode(readall(self.fd,n,o));self.cache[i]=p;self.trim();return p
    def compact(self):
        # Move live extents toward the start, in physical order; no second backing file.
        cursor=self.base;oldend=self.end
        for i in sorted(range(self.count),key=lambda i:self.idx[i][0]):
            o,n,c=self.idx[i]
            if cursor!=o:
                b=readall(self.fd,c,o);writeall(self.fd,b,cursor);self.idx[i]=(cursor,n,c)
            cursor+=c
        os.ftruncate(self.fd,cursor);self.end=cursor;self.free=[]
        self.compactions+=1;self.compacted_bytes+=oldend-cursor
    def sync(self):
        for i in list(self.dirty):self.flush(i,self.cache[i])
        self.rebuild();
        if not os.getenv("V18_NO_COMPACT") and sum(c for c,_ in self.free)>max(65536,self.end//10):self.compact()
        last=max(o+c for o,n,c in self.idx)
        if last<self.end:os.ftruncate(self.fd,last);self.end=last;self.rebuild()
        writeall(self.fd,HEADER.pack(MAGIC,self.n,self.count)+b''.join(ENTRY.pack(*x) for x in self.idx),0);os.fsync(self.fd)
    def info(self):
        st=os.fstat(self.fd);return dict(bytes=self.n,allocated=st.st_blocks*512,live_payload=sum(n for _,n,_ in self.idx),free_bytes=sum(c for c,_ in self.free),reused=self.reused,compactions=self.compactions,compacted_bytes=self.compacted_bytes,index_bytes=self.base,cache_capacity=self.cap*PAGE,cache_resident=len(self.cache)*PAGE,hits=self.hits,misses=self.misses,evictions=self.evictions,flushes=self.flushes,encoded_written=self.encoded_written,**resources(str(Path(self.path).parent)))
    def close(self):os.close(self.fd)
class DBAdapter:
    def __init__(self,s):self.s=s
    def close(self):self.s.close()
def factory(*args):
    s=PackedStore(*args);s.db=DBAdapter(s);return s
if __name__=='__main__':
    import v17_compressed as module
    module.Store=factory
    p=argparse.ArgumentParser();p.add_argument('path');p.add_argument('bytes',type=int);p.add_argument('--create',action='store_true');p.add_argument('--cache-mib',type=int,default=4);a=p.parse_args();module.serve(a.path,a.bytes,a.create,a.cache_mib*1024**2)
