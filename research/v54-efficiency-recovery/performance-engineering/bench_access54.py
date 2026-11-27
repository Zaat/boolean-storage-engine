"""Matched read-worker benchmark on one actual stored shard; no generator reads."""
import json, pathlib, random, tempfile, time, hashlib, struct, sys
from auto54 import Store
from bench_inversion54 import stage
HERE=pathlib.Path(__file__).resolve().parent

def bench(groups):
    with tempfile.TemporaryDirectory(prefix='perf54-read-',dir='/mnt/data') as d:
        r=pathlib.Path(d);_,log=stage('init',r/'base',groups,0,5);print(log,flush=True)
        ref=HERE/'reloc54-ref';new=HERE/'reloc54';a=[0,64,128,32768,65536]
        with Store(r,ref,1<<20,5) as s:s.flip(a);s.compact(force=True);s.flip([1,32768+64,s.bits-1]);bits=s.bits
        rng=random.Random(54);queries=[rng.randrange(bits//64) for _ in range(4096)]+[0,1,2,512,513,1024,bits//64-1]*8
        expect=None
        for kind,worker in [('reference',ref),('candidate',new),('candidate',new),('reference',ref)]:
            with Store(r,worker) as s:
                t=time.monotonic();v=[s.word(w) for w in queries];elapsed=time.monotonic()-t
                if expect is None:expect=v
                else:assert expect==v
                h=hashlib.sha256(b''.join(struct.pack('<Q',x) for x in v)).hexdigest()
                print('READ PASS',json.dumps(dict(kind=kind,bits=bits,words=len(v),elapsed=elapsed,hash=h,base_alloc=(r/'base').stat().st_blocks*512)),flush=True)
if __name__=='__main__':bench(int(sys.argv[1]))
