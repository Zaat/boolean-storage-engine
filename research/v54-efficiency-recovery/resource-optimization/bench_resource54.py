"""Four simultaneously stored shards, independent native base comparator."""
import hashlib,json,os,pathlib,random,shutil,subprocess,tempfile,time
from bench_inversion54 import stage,sha,ENGINE,WORKER,PLANNER
from global_invert54 import GlobalInversion
from global_auto54 import GlobalAuto
from auto54 import Store
from test_inversion54 import complement
from reserve54 import provision, NAME
from test_resource54 import anchors

def bench(groups=96):
    with tempfile.TemporaryDirectory(prefix='ginv-bench-',dir='/mnt/data') as d,tempfile.TemporaryDirectory(prefix='ginv-bench-',dir='/dev/shm') as e:
        roots=[];items=[];native_hash=[];overlays=[];native_seconds=0;G=groups*4194304
        before_events=pathlib.Path('/sys/fs/cgroup/memory.events').read_text()
        for i in range(4):
            r=pathlib.Path(d if i%2==0 else e)/f'shard-{i}';r.mkdir();roots.append(r)
            seed=0 if i<2 else 15111065706836454659;mode=4+i%2
            _,s=stage('init',r/'base',groups,seed,mode);print(s,flush=True)
            native=r/'native';shutil.copyfile(r/'base',native);shutil.copyfile(r/'base.pool',r/'native.pool');t,s=stage('invert',native,groups,seed,mode);native_seconds+=t;native_hash.append(sha(native));native.unlink();(r/'native.pool').unlink()
            with Store(r,WORKER,1<<20,mode) as x:
                x.flip([0,64,128,32768,65536]);x.compact(force=True);x.flip([1,32768+64,G-1]);assert x.mapping and x.pool
                overlays.append(({j:x.frame(j) for j in x.mapping},dict(x.pool)))
            items.append(dict(first=i*groups,groups=groups,root=str(r)))
        m=pathlib.Path(d)/'manifest.json';m.write_text(json.dumps(dict(schema=2,shards=items)))
        rng=random.Random(54);a=[rng.randrange(4*G) for _ in range(1024)]+[i*G+j for i in range(4) for j in (0,1,64,32768,G-1)]
        with GlobalAuto(m,WORKER,max_open=1) as x:before=x.read_many(a)
        initial=[(r/'base').stat().st_blocks*512 for r in roots]
        policy=os.getenv("INV_RESERVE","0"); reserved=policy in ("1","shared")
        slots=anchors(roots) if policy=="shared" else roots
        t=time.monotonic()
        if reserved:
            for r in slots:provision(r)
        reserve_time=time.monotonic()-t
        slot_alloc=sum((r/NAME).stat().st_blocks*512 for r in slots) if reserved else 0
        t=time.monotonic()
        with GlobalInversion(m,PLANNER,WORKER) as x:
            x.start();pre=time.monotonic()-t;t=time.monotonic();assert x.run();elapsed=time.monotonic()-t;stats=dict(chunks=x.chunks,max_journal=x.maxjournal,journal_total=x.journal_total)
        with GlobalAuto(m,WORKER,max_open=1) as x:assert x.read_many(a)==[v^1 for v in before]
        for i,r in enumerate(roots):
            assert sha(r/'base')==native_hash[i];seed=0 if i<2 else 15111065706836454659;mode=4+i%2
            # Native scan verifies the physically complemented hidden base; the retired adoption pool is empty.
            _,s=stage('scan1',r/'base',groups,seed,mode);print(s,flush=True)
            with Store(r,WORKER) as x:
                frames,pool=overlays[i];assert set(x.mapping)==set(frames)
                for j,b in frames.items():assert x.frame(j)==complement(b)
                assert x.pool=={w:v^((1<<64)-1) for w,v in pool.items()}
        assert not reserved or slot_alloc==sum((r/NAME).stat().st_blocks*512 for r in slots)
        assert initial==[(r/'base').stat().st_blocks*512 for r in roots]
        print('BENCH PASS',json.dumps(dict(policy=policy,reserved=reserved,reserve_time=reserve_time,slot_alloc=slot_alloc,bits=4*G,groups=groups,base_alloc=sum(initial),disk_base=initial[0]+initial[2],ram_base=initial[1]+initial[3],native_seconds=native_seconds,preflight=pre,elapsed=elapsed,ordered_reads=len(a),overlay_frames=sum(len(v[0]) for v in overlays),pool_words=sum(len(v[1]) for v in overlays),memory_events_before=before_events,memory_events_after=pathlib.Path('/sys/fs/cgroup/memory.events').read_text(),**stats)),flush=True)
if __name__=='__main__':bench()
