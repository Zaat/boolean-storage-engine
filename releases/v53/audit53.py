import json,os,re,struct,collections,sys,hashlib
from pathlib import Path
root=Path(__file__).resolve().parent
m=json.loads((root/'run-plan.json').read_text());plan=m['plan'];S=plan['shards'];G=4194304;N=plan['rounded_bits'];assert N==700004171776
rows=[json.loads(p.read_text()) for p in sorted((root/'stages').glob('*.json'))];assert len(rows)==110 and all(r['passed'] and r['returncode']==0 and r['stop'] is None and r['actual_length']==r['planned_length'] and r['actual_allocated']<=r['planned_allowance'] and all(r['event_delta'][k]==0 for k in ('max','oom','oom_kill')) for r in rows)
assert {(r['stage'],r['id']) for r in rows}=={(s,i) for s in ('init','mutate','scan0','invert','scan1') for i in range(22)}
mask=(1<<64)-1
def mix(x):
 x=(x+0x9e3779b97f4a7c15)&mask;x=((x^(x>>30))*0xbf58476d1ce4e5b9)&mask;x=((x^(x>>27))*0x94d049bb133111eb)&mask;return x^(x>>31)
flips=[mix(j+12354789)%N for j in range(4000)];flips[:5]=[0,N-1,G-1,G,mix(5+12354789)%N];counts=collections.Counter(flips);queries=[mix(j+89712)%N for j in range(48000)];extra=[mix(j+0xF5ED2E3)%N for j in range(4096)]
assert len(S)==22 and S[0]['first']==0
manifest={'format':'V53 PAIR3 adaptive','status':'clean_verified','logical_bits':N,'profile':'B2b','seed':0,'physical_orientation':1,'mutation_histories':[N],'shards':[]};alloc=collections.Counter();bits=collections.Counter();repl=0;end=0;frames=0
for s in S:
 i=s['id'];a=s['first']*G;b=a+s['logical_bits'];assert a==end;end=b
 path=Path(m['paths'][s['tier']])/f'shard-{i}';side=Path(str(path)+'.pool');assert path.stat().st_size==s['base_length'];actual=sum(p.stat().st_blocks*512 for p in (path,side));assert actual<=s['backing_allowance'];alloc[s['tier']]+=actual;bits[s['tier']]+=b-a
 with path.open('rb') as f:magic,n,block,count=struct.unpack('<QQQQ',f.read(32));assert magic==0x314b4c4233355653 and n==b-a and block==4096 and count==n//32768
 frames+=count
 raw=side.read_bytes();magic,words,n,h=struct.unpack_from('<QQQQ',raw);assert magic==0x31504f4f50303456 and words==(b-a)//64 and len(raw)==32+16*n
 entries=list(struct.iter_unpack('<QQ',raw[32:]));want=sorted({(x-a)//64 for x in flips if a<=x<b});assert [w for w,v in entries]==want
 fnv=14695981039346656037
 for byte in raw[32:]:fnv=((fnv^byte)*1099511628211)&mask
 assert (fnv^words^n)==h;repl+=n
 for stage in ('scan0','scan1'):
  log=(root/'stages'/f'{stage}-{i:02}.txt').read_text();m1=re.search(r'verify .*? errors=(\d+) read_errors=(\d+) flips=(\d+) reads=(\d+)',log);m2=re.search(r'random .*? reads=(\d+) .*? errors=(\d+)',log);assert m1 and m2
  fcount=sum(a<=x<b for x in flips);qcount=sum(a<=x<b for x in queries);ecount=sum(a<=x<b for x in extra);assert tuple(map(int,m1.groups()))==(0,0,fcount,qcount+fcount) and tuple(map(int,m2.groups()))==(ecount,0)
 log=(root/'stages'/f'init-{i:02}.txt').read_text();assert f'modes=0,0,0,0,{count} ' in log
 manifest['shards'].append(dict(id=i,first=s['first'],groups=s['groups'],tier=s['tier'],path=str(path),base_length=s['base_length'],allocated=actual,pool_entries=n,pool_sha256=hashlib.sha256(raw).hexdigest()))
assert end==N and frames==21362432
stage_times={s:sum(r['wall'] for r in rows if r['stage']==s) for s in ('init','mutate','scan0','invert','scan1')};peak=max(r['peak_cgroup'] for r in rows);minimum=min(r['minimum_disk'] for r in rows);rss=max(int(re.search(r'rss_KiB=(\d+)',p.read_text())[1]) for p in (root/'stages').glob('*.txt'));ev=dict((k,int(v)) for k,v in (l.split() for l in Path('/sys/fs/cgroup/memory.events').read_text().splitlines()));assert all(ev[k]==0 for k in ('max','oom','oom_kill'))
result=dict(status='verified',bits=N,stage_count=len(rows),stage_seconds=stage_times,stage_total=sum(stage_times.values()),allocations=dict(alloc),bits_by_tier=dict(bits),total_backing=sum(alloc.values()),raw_bytes=N//8,ratio=sum(alloc.values())/(N//8),frames=frames,flip_requests=len(flips),distinct_replacement_words=repl,read_requests_per_orientation=len(queries),extra_reads_per_orientation=len(extra),peak_cgroup=peak,minimum_disk=minimum,peak_rss_KiB=rss,memory_events=ev,verification_errors=0)
(root/'checkpoint.json').write_text(json.dumps(manifest,indent=2)+'\n');(root/'result.json').write_text(json.dumps(result,indent=2)+'\n');print(json.dumps(result,indent=2))
