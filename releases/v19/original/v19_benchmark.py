import numpy as np
from v17_compressed import *
import argparse

def workload(n,kind):
    x=np.arange(n//8,dtype=np.uint64)
    x+=np.uint64(0x9e3779b97f4a7c15);x=(x^(x>>30))*np.uint64(0xbf58476d1ce4e5b9);x=(x^(x>>27))*np.uint64(0x94d049bb133111eb);x^=x>>31
    if kind=='original':x=np.where((x&3)==0,np.where((x&4)!=0,np.uint64(2**64-1),np.uint64(0)),x)
    return bytearray(x.tobytes())

def test(mode,kind,nh,cap,n=32*1024**2,ops=100000):
    rng=random.Random(1724);ref=workload(n,kind);ns=n//nh
    with tempfile.TemporaryDirectory(prefix='v17_',dir='/mnt/data') as d:
        paths=[str(Path(d)/f'shard{i}') for i in range(nh)]
        def launch(create):
            return [Helper(([sys.executable,str(Path(__file__).with_name('v19_helper.py' if mode=='native' else 'v18_packed.py' if mode=='packed' else 'v17_compressed.py')),p,str(ns),'--cache-mib',str(cap)] if mode!='raw' else [sys.executable,str(Path(__file__).with_name('v16_shards.py')),'serve',p,str(ns)])+(['--create'] if create else []),ns) for p in paths]
        hs=launch(True);s=Shards(hs);t=time.perf_counter()
        for i,h in enumerate(hs):
            for j in range(0,ns,1024**2):h.call(PUT,U64.pack(j)+ref[i*ns+j:i*ns+j+1024**2])
        s.sync();init=time.perf_counter()-t
        ix=[rng.randrange(n*8) for _ in range(ops)];ix[:4]=[0,n*4-1,n*4,n*8-1]
        t=time.perf_counter();got=s.route(GET,ix);rd=time.perf_counter()-t;assert got==bytes((ref[a//8]>>(a%8))&1 for a in ix)
        t=time.perf_counter();s.route(FLIP,ix);s.sync();wr=time.perf_counter()-t
        for a in ix:ref[a//8]^=1<<(a%8)
        resize_s=None;before=after=None
        hot=[rng.randrange(n*8) for _ in range(1000)];s.route(FLIP,hot)
        for a in hot:ref[a//8]^=1<<(a%8)
        if mode!='raw':
            # Dirty pages, then force cache migration to disk, then reopen and verify.
            before=sum(json.loads(h.call(INFO))['cache_resident'] for h in hs)
            t=time.perf_counter()
            for h in hs:h.call(RESIZE,U64.pack(PAGE))
            resize_s=time.perf_counter()-t;after=sum(json.loads(h.call(INFO))['cache_resident'] for h in hs)
            assert after<=nh*PAGE
        s.sync();stats=[json.loads(h.call(INFO)) for h in hs];s.close()
        hs=launch(False);s=Shards(hs);t=time.perf_counter();actual=bytearray()
        for h in hs:
            for j in range(0,ns,1024**2):actual.extend(h.call(READ,struct.pack('<QQ',j,1024**2)))
        verify=time.perf_counter()-t;assert actual==ref;s.close()
        print(json.dumps(dict(mode=mode,distribution=kind,helpers=nh,bits=n*8,allocation=sum(x['allocated'] for x in stats),init_s=init,read_per_s=ops/rd,write_per_s=ops/wr,resize_s=resize_s,cache_before=before,cache_after=after,verify_s=verify,errors=0,sha256=hashlib.sha256(actual).hexdigest(),stats=stats)),flush=True)
if __name__=='__main__':
    p=argparse.ArgumentParser();p.add_argument('--helpers',type=int,default=2);p.add_argument('--mode',choices=['raw','compressed','packed','native'],default='compressed');p.add_argument('--kind',choices=['original','random'],default='original');p.add_argument('--cache',type=int,default=4);a=p.parse_args();test(a.mode,a.kind,a.helpers,a.cache)
