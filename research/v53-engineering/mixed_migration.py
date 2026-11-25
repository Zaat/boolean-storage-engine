import os,sys,tempfile,subprocess,hashlib
from pathlib import Path
root=Path(__file__).parent
with tempfile.TemporaryDirectory(prefix='v53-mixed-',dir='/mnt/data') as d,tempfile.TemporaryDirectory(prefix='v53-mixed-',dir='/dev/shm') as r:
 paths=[Path(d)/'s0',Path(r)/'s1',Path(d)/'s2',Path(r)/'s3']; count=4
 def run(stage,i,total,p1,p2,p3,inv,adapt):
  env=dict(os.environ,V49_WORKERS='2',V52_PREV1=str(p1),V52_PREV2=str(p2),V53_PREV3=str(p3),V52_START_INV=str(inv));cmd=['/tmp/v53-candidate',stage,str(i*count),str(count),str(total),'3','0',str(adapt),str(paths[i])];p=subprocess.run(cmd,env=env,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True,timeout=15);assert p.returncode==0,p.stdout;print(p.stdout.strip(),flush=True)
 for n in range(1,4):
  total=n*count;p1=count if n>1 else 0;p2=2*count if n>2 else 0;inv=(n-1)%2
  run('init',n-1,total,p1,p2,0,inv,2)
  for stage in ['mutate','scan0','invert','scan1']:
   for i in range(n):run(stage,i,total,p1,p2,0,inv,2)
 for i,p in enumerate(paths[:3]):
  pool=Path(str(p)+'.pool');digest=hashlib.sha256(pool.read_bytes()).digest();subprocess.run([sys.executable,str(root/'migrate53.py'),str(p),'/tmp/v53-convert'],check=True,timeout=15);assert hashlib.sha256(pool.read_bytes()).digest()==digest;print('MIGRATED',i,flush=True)
 run('init',3,4*count,count,2*count,3*count,1,3)
 for stage in ['mutate','scan0','invert','scan1']:
  for i in range(4):run(stage,i,4*count,count,2*count,3*count,1,3)
print('PASS migrated three histories, appended fourth, full mixed-tier protocol')
