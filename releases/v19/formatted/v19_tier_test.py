from v19_helper import *
from v19_benchmark import workload
n=64*1024**2;rng=random.Random(1900)
with tempfile.TemporaryDirectory(prefix='v19tier_',dir='/mnt/data') as d:
    path=str(Path(d)/'native');s=NativeStore(path,n,True,4*1024**2);ref=workload(n,'original');s.put(0,ref);s.sync()
    def verify():
        for o in range(0,n,1024**2):assert s.read(o,1024**2)==ref[o:o+1024**2]
    for pages in (0,n//PAGE//2,n//PAGE//8,0):
        t=time.perf_counter();s.tier(pages);dt=time.perf_counter()-t;info=s.info();verify()
        ix=[rng.randrange(n*8) for _ in range(12000)];ix[:4]=[0,n*4-1,n*4,n*8-1];assert s.bits(GET,ix)==bytes((ref[a//8]>>(a%8))&1 for a in ix);s.bits(FLIP,ix)
        for a in ix:ref[a//8]^=1<<(a%8)
        verify();print(json.dumps(dict(pages=pages,migration_s=dt,allocated=info['allocated'],ram_bytes=info['ram_bytes'],ram_pages=info['ram_pages'],errors=0)),flush=True)
    s.sync();s.close();s=NativeStore(path,n,False,4*1024**2);verify();print(json.dumps(dict(reopen=True,sha256=hashlib.sha256(ref).hexdigest(),errors=0)));s.close()
