import os,sys,time,subprocess,tempfile,json,signal,ctypes
from pathlib import Path
C=Path('/sys/fs/cgroup');lim=int((C/'memory.max').read_text());reserve=512*2**20
mem=lambda:int((C/'memory.current').read_text())
disk=lambda:(lambda x:x.f_bavail*x.f_frsize)(os.statvfs('/mnt/data'))
ev=lambda:{k:int(v) for k,v in (x.split() for x in (C/'memory.events').read_text().splitlines())}
assert Path('/dev/shm/v52-owned-600b/shard-12').stat().st_blocks*512>=1757233152
assert disk()>2**30+32*2**20
res=[]
with tempfile.TemporaryDirectory(prefix='v52-held-',dir='/mnt/data') as d:
 p=Path(d)/'scratch'; env=dict(os.environ,V49_WORKERS='2',V52_PREV1='0',V52_PREV2='0',V52_START_INV='0');
 for phase in ['init','mutate','scan0','invert','scan1']:
  before=ev();start=time.monotonic();peak=mem();low=disk();reason=''
  with tempfile.TemporaryFile() as f:
   proc=subprocess.Popen(['/tmp/v52-staged',phase,'0','128','128','3','0','2',str(p)],env=env,stdout=f,stderr=subprocess.STDOUT)
   try:
    while proc.poll() is None:
     peak=max(peak,mem());low=min(low,disk()); after=ev()
     if peak>lim-reserve or low<2**30 or time.monotonic()-start>15 or any(after[k]!=before[k] for k in ['max','oom','oom_kill']): reason='guard';proc.kill();break
     time.sleep(.05)
    rc=proc.wait(timeout=3)
   finally:
    if proc.poll() is None:proc.kill();proc.wait()
   f.seek(0);out=f.read().decode();print(out,flush=True)
  row=dict(phase=phase,peak_cgroup=peak,min_disk=low,elapsed=time.monotonic()-start,rc=rc,reason=reason);print(json.dumps(row),flush=True);res.append(row);assert rc==0 and not reason and 'PASS stage='+phase in out
print('PASS held-RAM scratch protocol',json.dumps(res))
