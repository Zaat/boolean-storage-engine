import os,sys,tempfile,subprocess,shutil,struct
from pathlib import Path
b=sys.argv[1]; profile=int(sys.argv[2]); adapt=3
with tempfile.TemporaryDirectory(prefix='v52-test-',dir='/mnt/data') as d,tempfile.TemporaryDirectory(prefix='v52-test-',dir='/dev/shm') as r:
 paths=[Path(d)/'s0',Path(r)/'s1',Path(r)/'s2',Path(d)/'s3']; counts=[4,4,4,4]
 def run(stage,i,total,p1,p2,p3,inv,expect=0):
  env=dict(os.environ,V49_WORKERS='2',V52_PREV1=str(p1),V52_PREV2=str(p2),V53_PREV3=str(p3),V52_START_INV=str(inv),ASAN_OPTIONS='detect_leaks=1:halt_on_error=1',UBSAN_OPTIONS='halt_on_error=1'); cmd=[b,stage,str(i*4),'4',str(total),str(profile),'0',str(adapt),str(paths[i])]; p=subprocess.run(cmd,env=env,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True,timeout=15); print(p.stdout,flush=True); assert p.returncode==expect if expect==0 else p.returncode!=0
 for n in range(1,5):
  total=n*4;p1=4 if n>1 else 0;p2=8 if n>2 else 0;p3=12 if n>3 else 0;inv=(n-1)%2
  run('init',n-1,total,p1,p2,p3,inv)
  for stage in ['mutate','scan0','invert','scan1']:
   for i in range(n):run(stage,i,total,p1,p2,p3,inv)
 # corrupt header on disposable data only; require refusal
 with paths[2].open('r+b') as f:f.write(b'badmagic')
 run('scan1',2,16,4,8,12,1,1)
print('PASS four-history mixed-tier + corrupt header')
