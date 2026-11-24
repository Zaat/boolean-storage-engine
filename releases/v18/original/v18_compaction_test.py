from v18_packed import *
import hashlib
n=4*1024**2
rng=random.Random(1800)
with tempfile.TemporaryDirectory(prefix='v18_stress_',dir='/mnt/data') as d:
    path=str(Path(d)/'packed');s=PackedStore(path,n,True,256*1024)
    for phase in range(8):
        b=bytearray(rng.randbytes(n) if phase%2 else bytes(n));s.put(0,b);s.sync();info=s.info();s.close()
        s=PackedStore(path,n,False,256*1024);actual=s.read(0,n);assert actual==b
        print(json.dumps(dict(phase=phase,distribution='random' if phase%2 else 'zero',allocated=info['allocated'],live=info['live_payload'],free=info['free_bytes'],reused=info['reused'],compacted=info['compacted_bytes'],sha256=hashlib.sha256(actual).hexdigest(),errors=0)))
    s.close()
