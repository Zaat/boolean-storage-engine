"""Disposable unified standard-capacity protocol using current physical store.
Native independent full scans consume the authoritative pool exported under the
cooperative session lock, NOT retired base.pool. Fail if any relocated frames
exist: this verifier is for the sparse standard 4k mutation workload only.
Separate regression tests cover relocation, compaction and recovery.
"""
import collections,json,os,pathlib,subprocess,sys,tempfile,time
from auto54 import Store
from global_auto54 import GlobalAuto
from global_invert54 import GlobalInversion
from session54 import encode_pool
from reserve54 import provision,NAME
from test_resource54 import anchors
HERE=pathlib.Path(__file__).resolve().parent
G=4194304; MASK=(1<<64)-1

def mix(x):
    x=(x+0x9e3779b97f4a7c15)&MASK;x=((x^(x>>30))*0xbf58476d1ce4e5b9)&MASK;x=((x^(x>>27))*0x94d049bb133111eb)&MASK;return x^(x>>31)
def stage(exe,name,r,first,groups,total,seed,mode,pool=None):
    env=dict(os.environ,V49_WORKERS='4');env.pop('V52_UNMUTATED',None)
    if pool is not None:env['BSE_VERIFY_POOL']=str(pool)
    t=time.monotonic();p=subprocess.run([HERE/exe,name,str(first),str(groups),str(total),'3',str(seed),str(mode),r/'base'],env=env,stdout=subprocess.PIPE,text=True,check=True)
    assert 'PASS stage='+name in p.stdout
    print(p.stdout,end='',flush=True);return time.monotonic()-t

def bench(groups,seed,mode):
    assert mode in (4,5,6,7);total=groups*4;bits=total*G;os.environ['INV_RESERVE']='shared'
    flips=[mix(j+12354789)%bits for j in range(4000)];flips[:5]=[0,bits-1,G-1,G,mix(5+12354789)%bits];reads=flips+[mix(j+0xF5ED2E3)%bits for j in range(4096)]
    parity=collections.Counter(flips);worker=HERE/'reloc54';planner=HERE/'invert54';timings=collections.defaultdict(float)
    def events():return pathlib.Path('/sys/fs/cgroup/memory.events').read_text()
    ev=events()
    with tempfile.TemporaryDirectory(prefix='qual54-global-',dir=os.environ.get('BSE_TEST_DISK','/mnt/data')) as d,tempfile.TemporaryDirectory(prefix='qual54-global-',dir=os.environ.get('BSE_TEST_RAM','/dev/shm')) as e:
        roots=[];items=[];t0=time.monotonic()
        for i in range(4):
            r=pathlib.Path(d if i%2==0 else e)/f'shard-{i}';r.mkdir();roots.append(r);items.append(dict(first=i*groups,groups=groups,root=str(r)))
            timings['init']+=stage('staged54','init',r,i*groups,groups,total,seed,mode)
            with Store(r,worker,1<<20,mode):pass
        m=pathlib.Path(d)/'manifest.json';m.write_text(json.dumps(dict(schema=2,shards=items)))
        initial=[(r/'base').stat().st_blocks*512 for r in roots]
        for r in anchors(roots):provision(r)
        def scan(x,phase):
            for i,r in enumerate(roots):
                s=x._session(i);assert not s.mapping and len(s.pool)==len({b//64 for b in flips if i*groups*G<=b<(i+1)*groups*G})
                # Export actual replacement values, not generator-derived data.
                p=r/'verify.pool';p.write_bytes(encode_pool(s.pool,s.bits//64))
                try:timings[phase]+=stage('verify54',phase,r,i*groups,groups,total,seed,mode,p)
                finally:p.unlink()
        with GlobalAuto(m,worker,max_open=1) as x:
            t=time.monotonic();before=x.read_many(reads);timings['api_before']=time.monotonic()-t
            t=time.monotonic()
            for i in range(4):x.flip([b for b in flips if i*groups*G<=b<(i+1)*groups*G])
            timings['mutate']=time.monotonic()-t
            t=time.monotonic();after=x.read_many(reads);assert after==[v^(parity[b]&1) for b,v in zip(reads,before)];timings['api_after_mutate']=time.monotonic()-t
            scan(x,'scan0')
        with GlobalInversion(m,planner,worker,frames=int(os.getenv('BSE_BENCH_FRAMES','1024'))) as x:
            t=time.monotonic();x.start();timings['preflight']=time.monotonic()-t;t=time.monotonic();assert x.run();timings['inversion']=time.monotonic()-t;stats=dict(chunks=x.chunks,peak_journal=x.maxjournal,journal_total=x.journal_total)
        with GlobalAuto(m,worker,max_open=1) as x:
            t=time.monotonic();assert x.read_many(reads)==[v^1 for v in after];timings['api_after_invert']=time.monotonic()-t;scan(x,'scan1')
        assert initial==[(r/'base').stat().st_blocks*512 for r in roots]
        all_alloc=sum(p.stat().st_blocks*512 for r in roots for p in r.iterdir() if p.is_file())+sum(p.stat().st_blocks*512 for p in pathlib.Path(d).iterdir() if p.is_file())
        assert events()==ev
        print('UNIFIED PASS',json.dumps(dict(bits=bits,mode=mode,seed=seed,shards=4,requests=4000,distinct_words=len({b//64 for b in flips}),api_reads_per_pass=len(reads),native_sample_reads_per_orientation=48000,native_extra_reads_per_orientation=4096,base_alloc=sum(initial),total_file_alloc=all_alloc,reserved=sum((r/NAME).stat().st_blocks*512 for r in anchors(roots)),timings=timings,elapsed=time.monotonic()-t0,memory_events=events(),**stats)),flush=True)
if __name__=='__main__':bench(*map(int,sys.argv[1:]))
