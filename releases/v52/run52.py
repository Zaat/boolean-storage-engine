"""Historical sandbox-only staged supervisor. Never run on an unrelated store."""
import os,sys,time,subprocess,signal,json,ctypes,struct
from pathlib import Path
H=Path(__file__).resolve().parent; D=Path('/mnt/data/v50-owned-400b'); R=Path('/dev/shm/v52-owned-600b'); L=H/'stages'; C=Path('/sys/fs/cgroup'); lim=int((C/'memory.max').read_text()); histories=[95368,135355,143052]; total=histories[-1]; counts=[11921]*8+[10000]*3+[9987,7697]; first=[sum(counts[:i]) for i in range(len(counts))];assert sum(counts)==total
phase=sys.argv[1]; phases=['init','preflight','mutate','scan0','invert','scan1'];assert phase in phases
indices=list(map(int,sys.argv[2:])); assert indices and all(0<=i<13 for i in indices)
def mem():return int((C/'memory.current').read_text())
def events():return {k:int(v) for k,v in (x.split() for x in (C/'memory.events').read_text().splitlines())}
def disk():s=os.statvfs(D);return s.f_bavail*s.f_frsize
def path(i):return (D if i<12 else R)/f'shard-{i}'
def ok(p,i):f=L/f'{p}-{i}.json';return f.exists() and json.loads(f.read_text())['ok']
def parent_death():
 parent=os.getppid();ctypes.CDLL(None).prctl(1,signal.SIGKILL,0,0,0)
 if os.getppid()!=parent or parent==1:os._exit(99)
def validate(i):
 p=path(i);s=Path(str(p)+'.pool');assert p.is_file() and s.is_file()
 with p.open('rb') as f:magic,bits,blk,n=struct.unpack('<4Q',f.read(32));assert magic==0x314b4c4237345653 and bits==counts[i]*4194304 and blk==4096 and n==bits//32768
for i in range(12):validate(i)
if phase!='init':
 validate(12);assert ok('init',12)
if phase in phases[2:]:assert ok('preflight',0) and ok('preflight',11) and ok('preflight',12)
for p in phases[2:phases.index(phase)]:assert all(ok(p,i) for i in range(13)), 'prior phase incomplete'
for i in indices:
 p=path(i);side=Path(str(p)+'.pool'); rec=L/f'{phase}-{i}.json';log=L/f'{phase}-{i}.txt';assert not rec.exists() and not log.exists(),'refuse replay'
 if phase=='init':assert i==12 and not p.exists() and not side.exists() and mem()+1824341072<lim-512*2**20;R.mkdir(mode=0o700,exist_ok=True)
 else:validate(i)
 assert mem()<lim-512*2**20 and disk()>2**30
 before=events();start=time.monotonic();peak=mem();low=disk();reason='';rc=-1;proc=None
 actual='scan0' if phase=='preflight' else phase; tg=total;p1=histories[0];p2=histories[1]
 if phase=='preflight':
  if i<12:tg=histories[1];p2=0
  else:p1=p2=0
 env={**os.environ,'V49_WORKERS':'2','V52_PREV1':str(p1),'V52_PREV2':str(p2),'V52_START_INV':'0'}
 if phase=='preflight' and i==12:env['V52_UNMUTATED']='1'
 try:
  with log.open('x') as out:
   proc=subprocess.Popen(['/tmp/v52-staged',actual,str(first[i]),str(counts[i]),str(tg),'3','0','2',str(p)],stdout=out,stderr=subprocess.STDOUT,env=env,preexec_fn=parent_death)
   while proc.poll() is None:
    m=mem();d=disk();peak=max(peak,m);low=min(low,d);dt=time.monotonic()-start;ev=events()
    if dt>28 or m>lim-512*2**20 or d<2**30 or any(ev[k]!=before[k] for k in ['oom','oom_kill','max']):
     reason=f'guard dt={dt:.3f} memory={m} disk={d}';proc.kill();break
    time.sleep(.05)
   rc=proc.wait(timeout=3)
 finally:
  if proc and proc.poll() is None:proc.kill();proc.wait()
  elapsed=time.monotonic()-start;out=log.read_text();after=events();peak=max(peak,mem());good=rc==0 and not reason and 'PASS stage='+actual in out and all(after[k]==before[k] for k in ['oom','oom_kill','max']);record=dict(phase=phase,shard=i,groups=counts[i],bits=counts[i]*4194304,ok=good,rc=rc,reason=reason,elapsed=elapsed,peak_cgroup=peak,min_disk=low,base_alloc=p.stat().st_blocks*512 if p.exists() else 0,pool_alloc=side.stat().st_blocks*512 if side.exists() else 0,before=before,after=after);rec.write_text(json.dumps(record,indent=2)+'\n');print(json.dumps(record),flush=True);print(out.strip(),flush=True)
  if not good:sys.exit(2)
