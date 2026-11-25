#!/usr/bin/env python3
"""Run one bounded stage of the disposable 700B tier qualification.
Creates only a dedicated temporary directory on each tier. No restart of
uncertain writes. Caller owns cleanup; do not use on existing stores.
"""
import os,sys,json,time,subprocess,signal
from pathlib import Path
root=Path(__file__).parent;plan=json.loads((root/'logs/placement.json').read_text())['plans'][1]
chosen=[plan['shards'][-2],plan['shards'][-1],max((s for s in plan['shards'] if s['tier']=='disk'),key=lambda s:s['backing_allowance'])]
stage=sys.argv[1];i=int(sys.argv[2]);assert stage in ('init','mutate','scan0','invert','scan1') and 0<=i<3
state_path=root/'logs/held-paths.json';paths=json.loads(state_path.read_text());s=chosen[i];path=Path(paths[s['tier']])/f'shard-{i}'
cg=Path('/sys/fs/cgroup');events=lambda:dict((k,int(v)) for k,v in (x.split() for x in (cg/'memory.events').read_text().splitlines()));mem=lambda:int((cg/'memory.current').read_text());disk=lambda:os.statvfs('/mnt/data').f_bavail*os.statvfs('/mnt/data').f_frsize
before=events();peak=mem();minimum=disk();t=time.monotonic();label=f'held-{stage}-{i}';cmd=['/tmp/v53-plus',stage,str(s['first']),str(s['groups']),str(plan['groups']),'3','0','3',str(path)]
assert peak<3758096384 and minimum>=1073741824
if stage=='init':assert not path.exists() and not Path(str(path)+'.pool').exists()
with (root/'logs'/f'{label}.txt').open('w') as out:
 p=subprocess.Popen(cmd,env=dict(os.environ,V49_WORKERS='2'),stdout=out,stderr=subprocess.STDOUT,start_new_session=True);reason=None
 try:
  while p.poll() is None:
   peak=max(peak,mem());minimum=min(minimum,disk());ev=events()
   if peak>3758096384 or minimum<1073741824 or any(ev[k]>before[k] for k in ('oom','oom_kill','max')) or time.monotonic()-t>25:
    reason='resource/time guard';break
   time.sleep(.05)
 finally:
  if p.poll() is None:os.killpg(p.pid,signal.SIGKILL);p.wait()
peak=max(peak,mem());minimum=min(minimum,disk());after=events();length=path.stat().st_size if path.exists() else 0;allocated=sum(x.stat().st_blocks*512 for x in (path,Path(str(path)+'.pool')) if x.exists());held_ram=sum(x.stat().st_blocks*512 for x in Path(paths['ram']).glob('shard-*'))
record=dict(stage=stage,id=i,returncode=p.returncode,stop=reason,wall=time.monotonic()-t,peak_cgroup=peak,minimum_disk=minimum,actual_length=length,planned_length=s['base_length'],actual_allocated=allocated,planned_allowance=s['backing_allowance'],held_ram=held_ram,event_delta={k:after[k]-v for k,v in before.items()});(root/'logs'/f'{label}.json').write_text(json.dumps(record,indent=2)+'\n');print(json.dumps(record),flush=True)
assert p.returncode==0 and reason is None and length==s['base_length'] and allocated<=s['backing_allowance'] and peak<=3758096384 and minimum>=1073741824 and all(record['event_delta'][k]==0 for k in ('oom','oom_kill','max'))
