import os,sys,tempfile,subprocess,time,json
from pathlib import Path
root=Path(__file__).parent; groups=int(sys.argv[1]); seed=int(sys.argv[2]); order=sys.argv[3]; label=sys.argv[4]; prof=int(sys.argv[5]) if len(sys.argv)>5 else 3
for j,kind in enumerate(order):
    exe='/tmp/v52-baseline' if kind=='b' else '/tmp/v53-candidate'; adapt=2 if kind=='b' else 3
    with tempfile.TemporaryDirectory(prefix='v53-bench-',dir='/mnt/data') as d:
        env=dict(os.environ,V49_WORKERS='2'); t=time.monotonic(); logs=[]; elapsed={}
        for stage in ['init','mutate','scan0','invert','scan1']:
            begin=time.monotonic(); p=subprocess.run([exe,stage,'0',str(groups),str(groups),str(prof),str(seed),str(adapt),d+'/data'],env=env,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True,timeout=25); elapsed[stage]=time.monotonic()-begin; logs.append(p.stdout); assert p.returncode==0,(stage,p.stdout)
        backing=sum(os.stat(d+'/'+f).st_blocks*512 for f in ['data','data.pool']); result={'kind':kind,'groups':groups,'seed':seed,'profile':prof,'wall':time.monotonic()-t,'allocated':backing,'stages':elapsed}; (root/'logs'/f'{label}-{j}-{kind}.txt').write_text(''.join(logs)+'\n'+json.dumps(result)+'\n'); print(json.dumps(result),flush=True)
