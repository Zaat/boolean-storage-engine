import os,sys,time,subprocess,signal,shutil,json,ctypes,resource
from pathlib import Path
H=Path(__file__).resolve().parent; D=Path('/mnt/data/v50-owned-400b'); C=Path('/sys/fs/cgroup'); L=H/'stages'; L.mkdir(exist_ok=True)
N=95368; S=11921; B=N*4194304; limit=int((C/'memory.max').read_text())
def mem():return int((C/'memory.current').read_text())
def events():return {k:int(v) for k,v in (x.split() for x in (C/'memory.events').read_text().splitlines())}
def disk():return shutil.disk_usage('/mnt/data').free
def done(s,i):
 p=L/f'{s}-{i}.json';return p.exists() and json.loads(p.read_text())['ok']
def parent_death():
 parent=os.getppid();ctypes.CDLL(None).prctl(1,signal.SIGKILL,0,0,0)
 if os.getppid()!=parent or parent==1:os._exit(99)
phase=sys.argv[1]; indices=[int(x) for x in sys.argv[2:]]; phases=['init','mutate','scan0','invert','scan1']; assert phase in phases and all(0<=i<8 for i in indices)
if phase=='init' and not D.exists():
 assert disk()>int(B/8*.45)+2**30 and limit-mem()>1024**3;D.mkdir(mode=0o700)
assert D.is_dir(); prior=phases[:phases.index(phase)];assert all(done(s,i) for s in prior for i in range(8)), 'prior phase incomplete'
for i in indices:
 assert not (L/f'{phase}-{i}.json').exists(), 'no repeated stage'
 base=D/f'shard-{i}';before=events();start=time.monotonic();peak=mem();low=disk();reason='';rc=-1;p=None
 try:
  with (L/f'{phase}-{i}.txt').open('w') as log:
   p=subprocess.Popen(['/tmp/v50-staged',phase,str(i*S),str(S),str(N),'3','0','2',str(base)],stdout=log,stderr=subprocess.STDOUT,env={**os.environ,'V49_WORKERS':'4'},preexec_fn=parent_death)
   while p.poll() is None:
    m=mem();d=disk();peak=max(peak,m);low=min(low,d);dt=time.monotonic()-start
    if dt>28 or m>limit-256*2**20 or d<2**30 or events()['oom']!=before['oom']:
     reason=f'guard dt={dt:.3f} memory={m} disk={d}';p.kill();break
    time.sleep(.15)
   rc=p.wait(timeout=3)
 finally:
  if p and p.poll() is None:p.kill();p.wait()
  elapsed=time.monotonic()-start;out=(L/f'{phase}-{i}.txt').read_text(); ok=rc==0 and not reason and 'PASS stage='+phase in out
  record=dict(phase=phase,shard=i,groups=S,bits=S*4194304,ok=ok,rc=rc,reason=reason,elapsed=elapsed,peak_cgroup=peak,min_disk=low,base_alloc=base.stat().st_blocks*512 if base.exists() else 0,pool_alloc=Path(str(base)+'.pool').stat().st_blocks*512 if Path(str(base)+'.pool').exists() else 0,before=before,after=events());(L/f'{phase}-{i}.json').write_text(json.dumps(record,indent=2)+'\n');print(json.dumps(record),flush=True); print(out.strip(),flush=True)
  if not ok:sys.exit(2)
