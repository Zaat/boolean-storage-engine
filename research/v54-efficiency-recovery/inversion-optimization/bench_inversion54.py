import pathlib, tempfile, subprocess, os, time, shutil, json, sys, hashlib
from inversion54 import Inversion
from auto54 import Store
HERE=pathlib.Path(__file__).resolve().parent
ENGINE=HERE/'staged54';WORKER=HERE/'reloc54';PLANNER=HERE/'invert54'
def stage(name,base,groups,seed,mode=4):
    env=dict(os.environ,V49_WORKERS='2');
    if name.startswith('scan'):env['V52_UNMUTATED']='1'
    t=time.monotonic();p=subprocess.run([ENGINE,name,'0',str(groups),str(groups),'3',str(seed),str(mode),str(base)],env=env,check=True,stdout=subprocess.PIPE,text=True);return time.monotonic()-t,p.stdout
def sha(p):
    h=hashlib.sha256()
    with p.open('rb') as f:
        for b in iter(lambda:f.read(1<<20),b''):h.update(b)
    return h.hexdigest()
def bench(groups,seed):
    with tempfile.TemporaryDirectory(prefix='inv54-bench-',dir='/mnt/data') as d:
        r=pathlib.Path(d);a=r/'adopted';a.mkdir();base=a/'base';native=r/'native';_,s=stage('init',base,groups,seed);print(s,flush=True);shutil.copyfile(base,native);shutil.copyfile(a/'base.pool',r/'native.pool');assert sha(base)==sha(native)
        with Store(a,WORKER,1<<20,4):pass
        initial=base.stat().st_blocks*512
        t,s=stage('invert',native,groups,seed);print(s,flush=True)
        t0=time.monotonic()
        with Inversion(a,PLANNER,WORKER,1024) as x:
            x.start();pre=time.monotonic()-t0;t1=time.monotonic();assert x.run();elapsed=time.monotonic()-t1;stats=dict(chunks=x.chunks,max_journal=x.maxjournal,submitted=x.submitted,journal_total=x.journal_total,patches=x.patches)
        assert sha(base)==sha(native)
        _,s=stage('scan1',base,groups,seed);print(s,flush=True)
        assert base.stat().st_blocks*512==initial
        print('BENCH PASS',json.dumps(dict(bits=groups*4194304,seed=seed,native_elapsed=t,preflight=pre,recoverable_run=elapsed,base_bytes=initial,**stats)),flush=True)
if __name__=='__main__':bench(int(sys.argv[1]),int(sys.argv[2]))
