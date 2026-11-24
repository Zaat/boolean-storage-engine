#!/usr/bin/env python3
"""Persistent compressed shard: V16 native codec, SQLite transaction/index, bounded decoded cache.
Disk is authoritative after SYNC. Dirty RAM pages are compressed on eviction/resize.
No network listener; use V16 framed stdio. One controller per helper; no cross-shard atomicity.
"""
import ctypes as C, collections, os, sys, sqlite3, struct, json, argparse, time
from pathlib import Path
from v16_shards import *
PAGE=16384
RESIZE=8
class Codec:
    def __init__(self):
        os.environ['V9_ENTROPY']='1'
        self.lib=C.CDLL(str(Path(__file__).with_name('v17_codec.so')))
        self.lib.encode.argtypes=[C.c_void_p]*4;self.lib.encode.restype=C.c_size_t
        self.lib.decode.argtypes=[C.c_void_p]*2;self.lib.decode.restype=None
        self.out=C.create_string_buffer(PAGE+64);self.lit=C.create_string_buffer(PAGE);self.sign=C.create_string_buffer(PAGE//64+64)
    def encode(self,p):
        n=self.lib.encode((C.c_char*PAGE).from_buffer(p),self.out,self.lit,self.sign)
        if not 16<=n<=PAGE+16:raise RuntimeError('bad codec size')
        return self.out.raw[:n]
    def decode(self,b):
        # database trusted, guard obvious truncation; codec not hardened for corrupt/untrusted files
        if not 16<=len(b)<=PAGE+16:raise ValueError('invalid compressed size')
        p=bytearray(PAGE);src=C.create_string_buffer(b, len(b)+64)
        self.lib.decode(src,(C.c_char*PAGE).from_buffer(p));return p

def resources(path):
    cg=Path('/sys/fs/cgroup');s=os.statvfs(path)
    def val(n):
        try:return int((cg/n).read_text())
        except (OSError,ValueError):return None
    return dict(disk_available=s.f_bavail*s.f_frsize,memory_limit=val('memory.max'),memory_current=val('memory.current'),pid=os.getpid(),cgroup=Path('/proc/self/cgroup').read_text().strip())
class Store:
    def __init__(self,path,nbytes,create,cap):
        if nbytes<=0 or nbytes%PAGE:raise ValueError('size must be a positive page multiple')
        self.path=path;self.n=nbytes;self.codec=Codec();self.cap=max(1,cap//PAGE);self.cache=collections.OrderedDict();self.dirty=set();self.hits=self.misses=self.evictions=self.flushes=self.encoded_written=0
        if create:
            f=os.open(path,os.O_CREAT|os.O_EXCL|os.O_WRONLY,0o600);os.close(f)
        elif not os.path.isfile(path):raise FileNotFoundError(path)
        self.db=sqlite3.connect(path);self.db.execute('PRAGMA journal_mode=DELETE');self.db.execute('PRAGMA synchronous=FULL');self.db.execute('PRAGMA cache_size=-2048')
        if create:
            page_size=int(os.getenv('V17_SQL_PAGE','4096'));
            if page_size not in (1024,2048,4096,8192,16384):raise ValueError('invalid SQLite page size')
            self.db.execute(f'PRAGMA page_size={page_size}');
            self.db.execute('CREATE TABLE meta (n INTEGER)');self.db.execute('CREATE TABLE pages (id INTEGER PRIMARY KEY, payload BLOB NOT NULL)');self.db.execute('INSERT INTO meta VALUES (?)',(nbytes,));zero=self.codec.encode(bytearray(PAGE));self.db.executemany('INSERT INTO pages VALUES (?,?)',((i,zero) for i in range(nbytes//PAGE)));self.db.commit()
        elif self.db.execute('SELECT n FROM meta').fetchone()!=(nbytes,):raise ValueError('size mismatch')
    def flush(self,i,p):
        if i in self.dirty:
            b=self.codec.encode(p);self.db.execute('UPDATE pages SET payload=? WHERE id=?',(b,i));self.dirty.remove(i);self.flushes+=1;self.encoded_written+=len(b)
    def trim(self):
        while len(self.cache)>self.cap:
            i,p=self.cache.popitem(last=False);self.flush(i,p);self.evictions+=1
    def page(self,i):
        if i in self.cache:self.hits+=1;self.cache.move_to_end(i);return self.cache[i]
        self.misses+=1;b=self.db.execute('SELECT payload FROM pages WHERE id=?',(i,)).fetchone()[0];p=self.codec.decode(b);self.cache[i]=p;self.trim();return p
    def put(self,o,b):
        while b:
            i,j=divmod(o,PAGE);k=min(len(b),PAGE-j);p=self.page(i);p[j:j+k]=b[:k];self.dirty.add(i);o+=k;b=b[k:]
    def read(self,o,n):
        b=bytearray()
        while n:
            i,j=divmod(o,PAGE);k=min(n,PAGE-j);b.extend(self.page(i)[j:j+k]);o+=k;n-=k
        return bytes(b)
    def bits(self,op,ix):
        # stable within-page grouping; flips commute and duplicate flips retain parity
        groups={}
        for j,a in enumerate(ix):
            i,k=divmod(a,PAGE*8);groups.setdefault(i,[]).append((j,k))
        out=bytearray(len(ix)) if op==GET else None
        for i,items in groups.items():
            p=self.page(i)
            if op==GET:
                for j,k in items:out[j]=(p[k//8]>>(k%8))&1
            else:
                for _,k in items:p[k//8]^=1<<(k%8)
                self.dirty.add(i)
        return bytes(out) if op==GET else U64.pack(len(ix))
    def sync(self):
        for i in list(self.dirty):self.flush(i,self.cache[i])
        self.db.commit()
    def resize(self,cap):
        self.cap=max(1,cap//PAGE);self.trim();self.sync()
    def info(self):
        st=os.stat(self.path);return dict(bytes=self.n,allocated=st.st_blocks*512,cache_capacity=self.cap*PAGE,cache_resident=len(self.cache)*PAGE,hits=self.hits,misses=self.misses,evictions=self.evictions,flushes=self.flushes,encoded_written=self.encoded_written,**resources(str(Path(self.path).parent)))

def serve(path,n,create,cap):
    r=resources(str(Path(path).parent));limit,current=r['memory_limit'],r['memory_current']
    if limit and current:cap=min(cap,max(PAGE,(limit-current-64*1024**2)//8))
    s=Store(path,n,create,cap)
    try:
        while True:
            try:op,p=receive(sys.stdin.buffer)
            except EOFError:break # uncommitted dirty state not acknowledged as durable
            try:
                if op in (GET,FLIP):
                    if len(p)%8:raise ValueError('unaligned index list')
                    ix=[a for a, in struct.iter_unpack('<Q',p)]
                    if any(a>=n*8 for a in ix):raise IndexError('bit outside shard')
                    out=s.bits(op,ix)
                elif op==PUT:
                    o=U64.unpack_from(p)[0];b=p[8:]
                    if o>n or len(b)>n-o:raise IndexError('outside shard')
                    s.put(o,b);out=b''
                elif op==READ:
                    o,k=struct.unpack('<QQ',p)
                    if o>n or k>min(MAX,n-o):raise IndexError('outside shard')
                    out=s.read(o,k)
                elif op==SYNC:s.sync();out=b''
                elif op==RESIZE:
                    cap=U64.unpack(p)[0]
                    if cap>128*1024**2:raise ValueError('cache cap too large')
                    s.resize(cap);out=b''
                elif op==INFO:out=json.dumps(s.info()).encode()
                elif op==QUIT:s.sync();send(sys.stdout.buffer,0);break
                else:raise ValueError('invalid opcode')
                send(sys.stdout.buffer,0,out)
            except (ValueError,IndexError,struct.error) as e:send(sys.stdout.buffer,1,str(e).encode())
    finally:s.db.close()
if __name__=='__main__':
    p=argparse.ArgumentParser();p.add_argument('path');p.add_argument('bytes',type=int);p.add_argument('--create',action='store_true');p.add_argument('--cache-mib',type=int,default=4);a=p.parse_args();serve(a.path,a.bytes,a.create,a.cache_mib*1024**2)
