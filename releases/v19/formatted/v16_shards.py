#!/usr/bin/env python3
"""Explicitly provisioned packed-bit helper, binary stdio transport. No network listener.
Each helper owns a durable file; commands are bounded. Local process or authorized
remote command (e.g. SSH) may be supplied by the caller. No cross-shard atomicity.
"""
import argparse, concurrent.futures, hashlib, json, mmap, os, random, struct, subprocess, sys, tempfile, time
from pathlib import Path
FRAME=struct.Struct('<BI'); U64=struct.Struct('<Q'); MAX=4*1024*1024
GET,FLIP,PUT,READ,SYNC,INFO,QUIT=range(1,8)
def exact(f,n):
    b=bytearray()
    while len(b)<n:
        part=f.read(n-len(b))
        if not part: raise EOFError('truncated frame')
        b.extend(part)
    return bytes(b)
def send(f,op,p=b''):
    f.write(FRAME.pack(op,len(p)));f.write(p);f.flush()
def receive(f):
    op,n=FRAME.unpack(exact(f,FRAME.size))
    if n>MAX: raise ValueError('oversize frame')
    return op,exact(f,n)
def server(path,nbytes,create):
    if nbytes<=0: raise ValueError('invalid size')
    fd=os.open(path,os.O_RDWR|(os.O_CREAT|os.O_EXCL if create else 0),0o600)
    try:
        if create: os.posix_fallocate(fd,0,nbytes)
        if os.fstat(fd).st_size!=nbytes: raise ValueError('size mismatch')
        with mmap.mmap(fd,nbytes) as m:
            while True:
                try: op,p=receive(sys.stdin.buffer)
                except EOFError: break
                try:
                    if op in (GET,FLIP):
                        if len(p)%8: raise ValueError('unaligned index list')
                        ix=[a for a, in struct.iter_unpack('<Q',p)]
                        if any(a>=nbytes*8 for a in ix): raise IndexError('bit outside shard')
                        if op==GET: out=bytes((m[a//8]>>(a%8))&1 for a in ix)
                        else:
                            for a in ix: m[a//8]^=1<<(a%8)
                            out=U64.pack(len(ix))
                    elif op==PUT:
                        o=U64.unpack_from(p)[0];data=p[8:]
                        if o>nbytes or len(data)>nbytes-o: raise IndexError('outside shard')
                        m[o:o+len(data)]=data;out=b''
                    elif op==READ:
                        o,n=struct.unpack('<QQ',p)
                        if o>nbytes or n>min(MAX,nbytes-o): raise IndexError('outside shard')
                        out=m[o:o+n]
                    elif op==SYNC: m.flush();os.fsync(fd);out=b''
                    elif op==INFO:
                        s=os.fstat(fd);out=json.dumps(dict(bytes=nbytes,allocated=s.st_blocks*512,pid=os.getpid(),cgroup=Path('/proc/self/cgroup').read_text().strip())).encode()
                    elif op==QUIT: m.flush();os.fsync(fd);send(sys.stdout.buffer,0);break
                    else: raise ValueError('invalid opcode')
                    send(sys.stdout.buffer,0,out)
                except (ValueError,IndexError,struct.error) as e: send(sys.stdout.buffer,1,str(e).encode())
    finally: os.close(fd)
class Helper:
    def __init__(self,command,nbytes):
        self.nbytes=nbytes;self.p=subprocess.Popen(command,stdin=subprocess.PIPE,stdout=subprocess.PIPE)
    def call(self,op,p=b''):
        if len(p)>MAX: raise ValueError('oversize payload')
        send(self.p.stdin,op,p);status,out=receive(self.p.stdout)
        if status: raise ValueError(out.decode())
        return out
    def close(self):
        self.call(QUIT);self.p.stdin.close();self.p.stdout.close()
        if self.p.wait()!=0: raise RuntimeError('helper failed')
class Shards:
    def __init__(self,helpers):
        self.helpers=helpers;self.ends=[];s=0
        for h in helpers:s+=h.nbytes*8;self.ends.append(s)
        self.pool=concurrent.futures.ThreadPoolExecutor(max_workers=len(helpers))
    def route(self,op,indices):
        from bisect import bisect_right
        batches=[[] for _ in self.helpers];positions=[[] for _ in self.helpers]
        for j,a in enumerate(indices):
            if not 0<=a<self.ends[-1]:raise IndexError(a)
            k=bisect_right(self.ends,a);batches[k].append(a-(self.ends[k-1] if k else 0));positions[k].append(j)
        def work(k):
            ix=batches[k];out=bytearray()
            for i in range(0,len(ix),MAX//8):
                x=ix[i:i+MAX//8];r=self.helpers[k].call(op,struct.pack('<'+'Q'*len(x),*x))
                if op==GET:out.extend(r)
                elif U64.unpack(r)[0]!=len(x):raise RuntimeError('short flip')
            return k,out
        result=bytearray(len(indices)) if op==GET else None
        for k,out in self.pool.map(work,range(len(self.helpers))):
            if op==GET:
                for j,b in zip(positions[k],out,strict=True):result[j]=b
        return result
    def sync(self): list(self.pool.map(lambda h:h.call(SYNC),self.helpers))
    def close(self):
        self.pool.shutdown();[h.close() for h in self.helpers]
def benchmark(num=2):
    rng=random.Random(20261124);n=16*1024*1024//num;count=100000
    with tempfile.TemporaryDirectory(prefix='v16_shards_',dir='/mnt/data') as d:
        paths=[str(Path(d)/f'shard{i}') for i in range(num)]
        def launch(create): return [Helper([sys.executable,__file__,'serve',p,str(n)]+(['--create'] if create else []),n) for p in paths]
        hs=launch(True);s=Shards(hs);ref=bytearray(rng.randbytes(num*n));base=ref[:]
        t=time.perf_counter()
        for i,h in enumerate(hs):
            for j in range(0,n,1024*1024):h.call(PUT,U64.pack(j)+ref[i*n+j:i*n+j+1024*1024])
        s.sync();init=time.perf_counter()-t
        indices=[rng.randrange(len(ref)*8) for _ in range(count)];indices[:4]=[0,8*1024*1024*8-1,8*1024*1024*8,len(ref)*8-1]
        t=time.perf_counter();got=s.route(GET,indices);read=time.perf_counter()-t
        assert got==bytes((ref[a//8]>>(a%8))&1 for a in indices)
        t=time.perf_counter();s.route(FLIP,indices);s.sync();write=time.perf_counter()-t
        for a in indices:ref[a//8]^=1<<(a%8)
        assert ref!=base
        stats=[json.loads(h.call(INFO)) for h in hs];s.close()
        hs=launch(False);s=Shards(hs);t=time.perf_counter();actual=bytearray()
        for h in hs:
            for j in range(0,n,1024*1024):actual.extend(h.call(READ,struct.pack('<QQ',j,1024*1024)))
        verify=time.perf_counter()-t;assert actual==ref
        assert s.route(GET,indices)==bytes((ref[a//8]>>(a%8))&1 for a in indices)
        try: s.route(FLIP,[0,len(ref)*8]);raise AssertionError('accepted invalid index')
        except IndexError:pass
        assert s.route(GET,[0])[0]==ref[0]&1
        s.close()
        print(json.dumps(dict(bits=len(ref)*8,allocated_bytes=sum(x['allocated'] for x in stats),helpers=stats,reads=count,writes=count,init_s=init,read_s=read,write_sync_s=write,verify_s=verify,read_per_s=count/read,write_per_s=count/write,sha256=hashlib.sha256(actual).hexdigest(),errors=0,reopen_verified=True)))
if __name__=='__main__':
    p=argparse.ArgumentParser();sub=p.add_subparsers(dest='mode',required=True);q=sub.add_parser('serve');q.add_argument('path');q.add_argument('bytes',type=int);q.add_argument('--create',action='store_true');t=sub.add_parser('test');t.add_argument('--helpers',type=int,choices=[1,2,4],default=2);a=p.parse_args()
    if a.mode=='serve':server(a.path,a.bytes,a.create)
    else:benchmark(a.helpers)
