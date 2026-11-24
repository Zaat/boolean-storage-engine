from v19_helper import *
from v19_benchmark import workload
n=16*1024**2;ops=3000
for force in (True,False,True,False):
    if force:os.environ['V19_FORCE_RECODE']='1'
    else:os.environ.pop('V19_FORCE_RECODE',None)
    rng=random.Random(1920);ref=workload(n,'original')
    with tempfile.TemporaryDirectory(prefix='v19sparse_',dir='/mnt/data') as d:
        p=str(Path(d)/'native');s=NativeStore(p,n,True,64*1024);s.put(0,ref);s.sync();s.resize(64*1024);before=s.info();ix=[rng.randrange(n*8) for _ in range(ops)];t=time.perf_counter()
        for a in ix:s.bits(FLIP,[a])
        s.sync();dt=time.perf_counter()-t;after=s.info();s.close()
        for a in ix:ref[a//8]^=1<<(a%8)
        s=NativeStore(p,n,False,64*1024);assert s.read(0,n)==ref;s.close();print(json.dumps(dict(force_recode=force,ops=ops,rate=ops/dt,bytes_written=after['traffic']-before['traffic'],direct=after['direct']-before['direct'],fallback=after['fallback']-before['fallback'],errors=0,sha256=hashlib.sha256(ref).hexdigest())))
