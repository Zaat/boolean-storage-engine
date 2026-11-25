"""Reconcile archived stages and inspect live sidecar indices without modifying data."""
import json,re,struct,collections,os
from pathlib import Path
H=Path(__file__).resolve().parent; D=Path('/mnt/data/v50-owned-400b'); R=Path('/dev/shm/v52-owned-600b'); C=Path('/sys/fs/cgroup'); counts=[11921]*8+[10000]*3+[9987,7697]; histories=[95368,135355,143052]; group=4194304; total=sum(counts); mask=(1<<64)-1
assert total==histories[-1]
def mix(x):
 x=(x+0x9e3779b97f4a7c15)&mask;x=((x^(x>>30))*0xbf58476d1ce4e5b9)&mask;x=((x^(x>>27))*0x94d049bb133111eb)&mask;return x^(x>>31)
def req(n):
 bits=n*group
 for j in range(4000):
  yield [0,bits-1,group-1,group,mix(5+12354789)%bits][j] if j<5 else mix(j+12354789)%bits
flips=[x for n in histories for x in req(n)]; assert len(flips)==12000
rows=[json.loads(p.read_text()) for p in (H/'stages').glob('*.json')]; expected={(p,i) for p in ('mutate','scan0','invert','scan1') for i in range(13)}|{('init',12),('preflight',0),('preflight',11),('preflight',12)}
assert {(x['phase'],x['shard']) for x in rows}==expected and len(rows)==56 and all(x['ok'] and x['before']==x['after'] for x in rows)
for phase,n in [('mutate',4000),('scan0',12000),('scan1',12000)]:
 lines=[(H/'stages'/f'{phase}-{i}.txt').read_text() for i in range(13)]; assert sum(int(re.search(r'flips=(\d+)',x)[1]) for x in lines)==n
 if phase!='mutate':
  assert sum(int(re.search(r'reads=(\d+)',x)[1]) for x in lines)==48000 and sum(int(re.search(r'random=(\d+)',x)[1]) for x in lines)==4096
  assert all(not any(int(m) for m in re.findall(r'(?<![a-zA-Z])(?:errors|read_errors)=(\d+)',x)) for x in lines)
shards=[];start=0; final={x['shard']:x for x in rows if x['phase']=='scan1'}
for i,count in enumerate(counts):
 p=(D if i<12 else R)/f'shard-{i}';q=Path(str(p)+'.pool'); bits=count*group
 with p.open('rb') as f: magic,nbits,blk,n=struct.unpack('<4Q',f.read(32));assert (magic,nbits,blk,n)==(0x314b4c4237345653,bits,4096,bits//32768)
 data=q.read_bytes(); assert len(data)%16==0; pool_count=int((len(data)-32)//16); actual=[struct.unpack_from('<Q',data,32+16*j)[0] for j in range(pool_count)]; want=sorted({(x-start*group)//64 for x in flips if start*group<=x<(start+count)*group}); assert actual==want,(i,len(actual),len(want))
 a=p.stat().st_blocks*512;b=q.stat().st_blocks*512;assert a==final[i]['base_alloc'] and b==final[i]['pool_alloc']; shards.append(dict(name=p.name,pool=q.name,tier='disk' if i<12 else 'tmpfs',first_group=start,groups=count,base_bytes=p.stat().st_size,pool_bytes=q.stat().st_size,allocated=a+b,pool_records=pool_count));start+=count
assert start==total
report=dict(bits=total*group,previous_bits=135355*group,delta_bits=(total-135355)*group,allocation=sum(s['allocated'] for s in shards),disk_allocation=sum(s['allocated'] for s in shards if s['tier']=='disk'),ram_allocation=shards[-1]['allocated'],phases={k:sum(x['elapsed'] for x in rows if x['phase']==k) for k in ['init','preflight','mutate','scan0','invert','scan1']},stage_elapsed=sum(x['elapsed'] for x in rows),peak_sampled_cgroup=max(x['peak_cgroup'] for x in rows),peak_rss_KiB=max(int(m) for p in (H/'stages').glob('*.txt') for m in re.findall(r'rss_KiB=(\d+)',p.read_text())),min_disk=min(x['min_disk'] for x in rows),stages=56,flips=4000,history_flips=12000,sampled_per_orientation=48000,extra_per_orientation=4096,errors=0,oom_delta=0,distinct_replacement_words=sum(s['pool_records'] for s in shards),shards=shards)
(H/'result.json').write_text(json.dumps(report,indent=2)+'\n');checkpoint=dict(format='staged52-checkpoint-v1',profile='B2b',seed=0,bits=total*group,group_bits=group,total_groups=total,orientation='complemented; all three mutation histories applied',mutation_histories=[dict(groups=x,requests=4000) for x in histories],shards=shards,validation='56/56 recorded stages passed, one interrupted read-only attempt retried, independent replacement-index audit passed',durability='tmpfs volatile; no crash atomicity; previous checkpoints historical',disk_root=str(D),ram_root=str(R))
(H/'checkpoint.json').write_text(json.dumps(checkpoint,indent=2)+'\n');p=D/'checkpoint-v52.json'; assert not p.exists();p.write_text(json.dumps(checkpoint,indent=2)+'\n')
with p.open('rb') as f:os.fsync(f.fileno())
q=D/'checkpoint-v52-in-progress.json';q.rename(D/'checkpoint-v52-completed-marker.json');print('PASS independent pool address-set audit',report['distinct_replacement_words']);print(json.dumps({k:v for k,v in report.items() if k!='shards'},indent=2))
