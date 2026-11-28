"""Matched normal-mode reference protocol. Each trial retains its full store for all five stages."""
import json,os,pathlib,re,subprocess,sys,tempfile,time
HERE=pathlib.Path(__file__).resolve().parent
STAGES=('init','mutate','scan0','invert','scan1')
def run(groups,seed,mode):
    exe='staged53' if mode==3 else 'staged54'
    with tempfile.TemporaryDirectory(prefix='qual54-native-',dir=os.environ.get('BSE_TEST_DISK','/mnt/data')) as d:
        p=pathlib.Path(d)/'base';out={};t0=time.monotonic()
        for stage in STAGES:
            t=time.monotonic();r=subprocess.run([HERE/exe,stage,'0',str(groups),str(groups),'3',str(seed),str(mode),p],env=dict(os.environ,V49_WORKERS='4'),check=True,stdout=subprocess.PIPE,text=True)
            assert 'PASS stage='+stage in r.stdout
            print(r.stdout,end='',flush=True)
            out[stage]=time.monotonic()-t
        print('QUAL PASS',json.dumps(dict(bits=groups*4194304,groups=groups,seed=seed,mode=mode,base_alloc=p.stat().st_blocks*512,pool_alloc=(p.parent/'base.pool').stat().st_blocks*512,elapsed=time.monotonic()-t0,stages=out)),flush=True)
if __name__=='__main__':run(*map(int,sys.argv[1:]))
