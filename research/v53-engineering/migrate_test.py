import os,sys,tempfile,subprocess,hashlib,shutil,time
from pathlib import Path
root=Path(__file__).parent; tier=sys.argv[1]; points=['none','state','busy','before_intent','intent','partial_payload','payload','partial_index','index','sync','progress','unlink','truncate','final_header','final_state']
if len(sys.argv)>2:points=sys.argv[2].split(',')
def run(cmd,env=None,expected=0):
    p=subprocess.run(cmd,env=env,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True,timeout=15);assert p.returncode==expected,(p.returncode,p.stdout,cmd);return p.stdout
with tempfile.TemporaryDirectory(prefix='v53-migrate-',dir=tier) as d:
    base=Path(d)/'original';env=dict(os.environ,V49_WORKERS='2');groups='2'
    def engine(exe,stage,p,adapt,expect=0):return run([exe,stage,'0',groups,groups,'3','0',str(adapt),str(p)],env,expect)
    engine('/tmp/v52-baseline','init',base,2);engine('/tmp/v52-baseline','mutate',base,2);engine('/tmp/v52-baseline','scan0',base,2);before=os.stat(base).st_blocks*512;pool0=Path(str(base)+'.pool').read_bytes()
    for point in points:
        p=Path(d)/('case-'+point);shutil.copyfile(base,p);shutil.copyfile(str(base)+'.pool',str(p)+'.pool');cmd=[sys.executable,str(root/'migrate53.py'),str(p),'/tmp/v53-convert'];t=time.monotonic()
        if point=='none':run(cmd)
        else:
            run(cmd,dict(env,CRASH=point),77)
            # recovery restart; do not regenerate source
            run(cmd)
        run(cmd);assert Path(str(p)+'.pool').read_bytes()==pool0
        engine('/tmp/v53-candidate','scan0',p,3);engine('/tmp/v53-candidate','invert',p,3);engine('/tmp/v53-candidate','scan1',p,3)
        after=os.stat(p).st_blocks*512;assert after<before
        print(f'PASS {tier} {point} bytes={before}->{after} seconds={time.monotonic()-t:.4f}',flush=True)
        for f in Path(d).glob(p.name+'*'):f.unlink()
print('PASS suite',tier, len(points))
