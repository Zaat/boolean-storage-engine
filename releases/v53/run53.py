#!/usr/bin/env python3
"""Fresh exclusive-owner stage supervisor; never automatically replay uncertain writes."""
import os,sys,time,json,subprocess,signal
from pathlib import Path
root=Path(__file__).resolve().parent; cg=Path('/sys/fs/cgroup'); pre=json.loads((root/'preflight.json').read_text()); plan=pre['plans'][1 if pre['plans'][1]['modeled_go'] else 0];assert plan['modeled_go']
paths={'disk':Path('/mnt/data/v53-store'),'ram':Path('/dev/shm/v53-store')}; mem=lambda:int((cg/'memory.current').read_text()); events=lambda:dict((k,int(v)) for k,v in (l.split() for l in (cg/'memory.events').read_text().splitlines())); avail=lambda path:os.statvfs(path).f_bavail*os.statvfs(path).f_frsize
DG=pre['hard_disk_reserve']+pre['extra_each'];MG=pre['memory_limit']-pre['hard_ram_reserve']-pre['extra_each'];state=root/'run-plan.json';S=plan['shards'];order=[(stage,s) for stage in ('init','mutate','scan0','invert','scan1') for s in (sorted(S,key=lambda s:s['tier']!='ram') if stage=='init' else S)]
if sys.argv[1]=='setup':
 assert not state.exists() and not any(p.exists() for p in paths.values());assert int((cg/'memory.max').read_text())==pre['memory_limit'];assert avail('/mnt/data')>=plan['disk_backing_allowance']+DG+8*1024**2;assert avail('/dev/shm')>=plan['ram_backing_allowance'];assert mem()<pre['operating_assumption']
 for p in paths.values():p.mkdir(mode=0o700)
 state.write_text(json.dumps(dict(plan=plan,paths={k:str(v) for k,v in paths.items()},disk_guard=DG,mem_guard=MG,initial_events=events(),initial_memory=mem(),initial_disk=avail('/mnt/data')),indent=2)+'\n');sys.exit(0)
initial=json.loads(state.read_text())['initial_events'];start=int(sys.argv[1]);count=int(sys.argv[2]) if len(sys.argv)>2 else 1
assert 0<=start<len(order) and start+count<=len(order)
for j in range(start):
 st,s=order[j];r=json.loads((root/'stages'/f'{st}-{s["id"]:02}.json').read_text());assert r['passed']
for j in range(start,start+count):
 stage,s=order[j];i=s['id'];path=paths[s['tier']]/f'shard-{i}';side=Path(str(path)+'.pool');label=f'{stage}-{i:02}';outpath=root/'stages'/f'{label}.txt';before=events();peak=mem();minimum=avail('/mnt/data');t=time.monotonic();reason=None
 assert not outpath.exists() and peak<=MG and minimum>=DG and all(before[k]==initial[k] for k in ('oom','oom_kill','max'))
 if stage=='init':assert not path.exists() and not side.exists()
 else:
  assert path.stat().st_size==s['base_length'] and side.exists()
  if j==len(S):
   for x in S:assert (paths[x['tier']]/f'shard-{x["id"]}').stat().st_size==x['base_length']
 cmd=['/tmp/v53-release',stage,str(s['first']),str(s['groups']),str(plan['groups']),'3','0','3',str(path)]
 env={k:v for k,v in os.environ.items() if k not in ('V52_PREV1','V52_PREV2','V53_PREV3','V52_START_INV','V52_UNMUTATED','V49_WORKERS')};env['V49_WORKERS']='2'
 with outpath.open('x') as out:
  p=subprocess.Popen(cmd,env=env,stdout=out,stderr=subprocess.STDOUT,start_new_session=True)
  try:
   while p.poll() is None:
    peak=max(peak,mem());minimum=min(minimum,avail('/mnt/data'));ev=events()
    if peak>MG or minimum<DG or any(ev[k]>initial[k] for k in ('oom','oom_kill','max')) or time.monotonic()-t>25:reason='resource/time guard';break
    time.sleep(.05)
  finally:
   if p.poll() is None:os.killpg(p.pid,signal.SIGKILL);p.wait()
 peak=max(peak,mem());minimum=min(minimum,avail('/mnt/data'));after=events();length=path.stat().st_size if path.exists() else 0;allocated=sum(x.stat().st_blocks*512 for x in (path,side) if x.exists());log=outpath.read_text();passed=p.returncode==0 and reason is None and f'PASS stage={stage} ' in log and length==s['base_length'] and allocated<=s['backing_allowance'] and peak<=MG and minimum>=DG and all(after[k]==initial[k] for k in ('oom','oom_kill','max'));rec=dict(stage=stage,id=i,logical_bits=s['logical_bits'],returncode=p.returncode,stop=reason,wall=time.monotonic()-t,peak_cgroup=peak,minimum_disk=minimum,actual_length=length,planned_length=s['base_length'],actual_allocated=allocated,planned_allowance=s['backing_allowance'],event_delta={k:after[k]-v for k,v in before.items()},passed=passed);(root/'stages'/f'{label}.json').write_text(json.dumps(rec,indent=2)+'\n');print(f'{j} {label} {passed} {rec["wall"]:.2f}s peak={peak} free={minimum}',flush=True);assert passed
