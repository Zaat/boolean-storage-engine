import os,sys,time,subprocess,signal,json,ctypes,struct
from pathlib import Path
H=Path(__file__).resolve().parent; D=Path('/mnt/data/v50-owned-400b'); L=H/'stages'; C=Path('/sys/fs/cgroup'); lim=int((C/'memory.max').read_text()); old=95368; total=135355; counts=[11921]*8+[10000]*3+[9987]; first=[sum(counts[:i]) for i in range(len(counts))]; assert sum(counts)==total
phases=['init','mutate','scan0','invert','scan1']; phase=sys.argv[1]; assert phase in phases
indices=list(map(int,sys.argv[2:])) if len(sys.argv)>2 else list(range(8 if phase=='init' else 0,12)); assert all((8 if phase=='init' else 0)<=i<12 for i in indices)
def mem():return int((C/'memory.current').read_text())
def events():return {k:int(v) for k,v in (x.split() for x in (C/'memory.events').read_text().splitlines())}
def disk():
 s=os.statvfs(D);return s.f_bavail*s.f_frsize
def ok(p,i):
 f=L/f'{p}-{i}.json';return f.exists() and json.loads(f.read_text())['ok']
def parent_death():
 parent=os.getppid();ctypes.CDLL(None).prctl(1,signal.SIGKILL,0,0,0)
 if os.getppid()!=parent or parent==1:os._exit(99)
def validate_header(i):
 p=D/f'shard-{i}';s=Path(str(p)+'.pool');assert p.is_file() and s.is_file()
 with p.open('rb') as f:magic,bits,blk,n=struct.unpack('<4Q',f.read(32));assert magic==0x314b4c4237345653 and bits==counts[i]*4194304 and blk==4096 and n==bits//32768
for j in range(8):validate_header(j)
for p in phases[:phases.index(phase)]:assert all(ok(p,i) for i in range(8 if p=='init' else 0,12)), 'prior phase incomplete'
if phase!='init':
 for i in range(12):validate_header(i)
for i in indices:
 p=D/f'shard-{i}';side=Path(str(p)+'.pool'); rec=L/f'{phase}-{i}.json'; assert not rec.exists() and not (L/f'{phase}-{i}.txt').exists(),'refuse replay'
 if phase=='init':assert not p.exists() and not side.exists() and disk()>int(counts[i]*228298.485*1.002)+2**30+4*2**20,'preflight'
 else:validate_header(i)
 assert mem()<lim-256*2**20 and disk()>2**30
 before=events();start=time.monotonic();peak=mem();low=disk();reason='';rc=-1;proc=None
 try:
  with (L/f'{phase}-{i}.txt').open('w') as log:
   proc=subprocess.Popen(['/tmp/v51-staged',phase,str(first[i]),str(counts[i]),str(total),'3','0','2',str(p)],stdout=log,stderr=subprocess.STDOUT,env={**os.environ,'V49_WORKERS':'4','V51_PREV_GROUPS':str(old)},preexec_fn=parent_death)
   while proc.poll() is None:
    m=mem();d=disk();peak=max(peak,m);low=min(low,d);dt=time.monotonic()-start;ev=events()
    if dt>30 or m>lim-256*2**20 or d<2**30 or any(ev[k]!=before[k] for k in ['oom','oom_kill','max']):
     reason=f'guard dt={dt:.3f} memory={m} disk={d}';proc.kill();break
    time.sleep(.15)
   rc=proc.wait(timeout=3)
 finally:
  if proc and proc.poll() is None:proc.kill();proc.wait()
  elapsed=time.monotonic()-start;out=(L/f'{phase}-{i}.txt').read_text();after=events();good=rc==0 and not reason and 'PASS stage='+phase in out and all(after[k]==before[k] for k in ['oom','oom_kill','max']);record=dict(phase=phase,shard=i,groups=counts[i],bits=counts[i]*4194304,ok=good,rc=rc,reason=reason,elapsed=elapsed,peak_cgroup=peak,min_disk=low,base_alloc=p.stat().st_blocks*512 if p.exists() else 0,pool_alloc=side.stat().st_blocks*512 if side.exists() else 0,before=before,after=after);rec.write_text(json.dumps(record,indent=2)+'\n');print(json.dumps(record),flush=True);print(out.strip(),flush=True)
  if not good:sys.exit(2)
