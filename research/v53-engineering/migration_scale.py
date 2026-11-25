import os,sys,tempfile,subprocess,time,hashlib,json,glob
from pathlib import Path
root=Path(__file__).parent;groups=int(sys.argv[1]);env=dict(os.environ,V49_WORKERS='2',V53_BATCH='4096');peak=0;scratch=0;minfree=10**20
with tempfile.TemporaryDirectory(prefix='v53-scale-migrate-',dir='/mnt/data') as d:
 p=Path(d)/'data';logs=[];times={};
 def run(label,cmd):
  global peak,scratch,minfree
  t=time.monotonic();lf=root/'logs'/f'migration-scale-{label}.txt'
  with lf.open('w') as f:
   c=subprocess.Popen(cmd,env=env,stdout=f,stderr=subprocess.STDOUT)
   try:
    while c.poll() is None:
     cur=int(Path('/sys/fs/cgroup/memory.current').read_text());peak=max(peak,cur);v=os.statvfs(d);minfree=min(minfree,v.f_bavail*v.f_frsize);sizes=[]
     for n in glob.glob(str(p)+'.*'):
      if n.endswith('.pool'):continue
      try:sizes.append(os.stat(n).st_blocks*512)
      except FileNotFoundError:pass
     scratch=max(scratch,sum(sizes));assert cur<3758096384 and minfree>=1073741824 and scratch<=32*1024**2,'guard';assert time.monotonic()-t<28,'timeout';time.sleep(.05)
    assert c.returncode==0,(label,c.returncode,lf.read_text())
   finally:
    if c.poll() is None:c.kill();c.wait()
  times[label]=time.monotonic()-t;print(label,round(times[label],3),flush=True)
 def engine(exe,stage,a):run(stage+str(a),[exe,stage,'0',str(groups),str(groups),'3','0',str(a),str(p)])
 engine('/tmp/v52-baseline','init',2);engine('/tmp/v52-baseline','mutate',2);engine('/tmp/v52-baseline','scan0',2);before=p.stat().st_blocks*512;pool=Path(str(p)+'.pool');digest=hashlib.sha256(pool.read_bytes()).hexdigest();run('convert',[sys.executable,str(root/'migrate53.py'),str(p),'/tmp/v53-convert']);after=p.stat().st_blocks*512;assert digest==hashlib.sha256(pool.read_bytes()).hexdigest();engine('/tmp/v53-candidate','scan0',3);engine('/tmp/v53-candidate','invert',3);engine('/tmp/v53-candidate','scan1',3);res={'bits':groups*4194304,'base_before':before,'base_after':after,'pool_unchanged_during_conversion':True,'peak_cgroup':peak,'peak_sampled_scratch':scratch,'min_free_disk':minfree,'times':times};print(json.dumps(res));(root/'logs'/'migration-scale-summary.json').write_text(json.dumps(res,indent=2)+'\n')
