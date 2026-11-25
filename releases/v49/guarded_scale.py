import os,sys,time,subprocess,signal,tempfile,shutil,json
from pathlib import Path
HERE=Path(__file__).resolve().parent
CG=Path('/sys/fs/cgroup')
def mem(): return int((CG/'memory.current').read_text())
def events(): return {k:int(v) for k,v in (l.split() for l in (CG/'memory.events').read_text().splitlines())}
def avail(): return shutil.disk_usage('/mnt/data').free
limit=int((CG/'memory.max').read_text())
bits=11921*4194304
raw=bits//8
index=11921*128*16+32
startmem=mem(); startdisk=avail(); before=events()
assert startdisk>raw+index+1024**3+2**20, 'disk preflight'
assert limit-startmem>3000000000+128*2**20, 'RAM cache and workspace preflight'
D=Path(tempfile.mkdtemp(prefix='v49-scale-',dir='/mnt/data'))
peak=startmem; low=startdisk; rc=-1; reason=''; t=time.monotonic(); p=None
try:
 with (HERE/'scale50.txt').open('w') as out,(HERE/'scale50-time.txt').open('w') as times,(HERE/'scale50-monitor.csv').open('w',buffering=1) as mon:
  mon.write('elapsed_s,cgroup_bytes,disk_available_bytes\n')
  p=subprocess.Popen(['/usr/bin/time','-f','wall=%e rss=%M','stdbuf','-oL','/tmp/v49-owned/scale50','3','0','2',str(D/'base')],stdout=out,stderr=times,env={**os.environ,'V49_WORKERS':'4'},start_new_session=True)
  while p.poll() is None:
   dt=time.monotonic()-t; m=mem(); d=avail(); peak=max(peak,m); low=min(low,d); mon.write(f'{dt:.3f},{m},{d}\n')
   if dt>=120 or m>limit-128*2**20 or d<1024**3 or events()['oom_kill']!=before['oom_kill']:
    reason=f'guard at {dt:.3f}s memory={m} disk={d}'; os.killpg(p.pid,signal.SIGTERM);break
   time.sleep(.25)
  try: rc=p.wait(timeout=3)
  except subprocess.TimeoutExpired: os.killpg(p.pid,signal.SIGKILL);rc=p.wait()
finally:
 if p is not None and p.poll() is None:
  os.killpg(p.pid,signal.SIGKILL);p.wait()
 for name in ['base','base.pool']:
  (D/name).unlink(missing_ok=True)
 D.rmdir()
 result=dict(bits=bits,exit_status=rc,reason=reason,elapsed=time.monotonic()-t,peak_cgroup_bytes=peak,minimum_disk_available=low,start_memory=startmem,start_disk=startdisk,after_memory=mem(),after_disk=avail(),before_events=before,after_events=events(),cleanup=not D.exists())
 (HERE/'scale50-result.json').write_text(json.dumps(result,indent=2)+'\n'); print(json.dumps(result))
