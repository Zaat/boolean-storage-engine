#!/usr/bin/env python3
import glob,re,csv,statistics,collections
from pathlib import Path

def fields(s):return dict(re.findall(r'(\w+)=([\w.,]+)',s))
rows=[]
for f in sorted(glob.glob('trial-*.txt')+glob.glob('control-adaptive512-*.txt')+glob.glob('scale-*.txt')):
 s=Path(f).read_text().splitlines(); init=fields(s[0]); mut=fields(s[1]); vr=[fields(l) for l in s if l.startswith('verify ')]; rr=[fields(l) for l in s if l.startswith('random ')]; iv=fields(next(l for l in s if l.startswith('invert '))); pa=fields(s[-1]); assert len(vr)==len(rr)==2 and s[-1].startswith('PASS ')
 assert all(v['errors']=='0' and v['read_errors']=='0' and v['flips']=='4000' and v['reads']=='52000' for v in vr) and all(v['errors']=='0' and v['reads']=='4096' for v in rr)
 total=int(pa['base_alloc'])+int(pa['pool_alloc']); bits=int(init['bits']); reads=sum(int(x['reads']) for x in rr)
 rows.append(dict(file=f,profile=int(init['profile']),seed=init['seed'],block=int(init['block']),adaptive=int(init['adaptive']),bits=bits,base_alloc=int(pa['base_alloc']),pool_alloc=int(pa['pool_alloc']),total_alloc=total,allocated_pct=total*800/bits,init_sec=float(init['seconds']),encode_check_sec=float(init['encode_check']),mutation_sec=float(mut['seconds']),invert_sec=float(iv['seconds']),verify_sec=sum(float(v['seconds']) for v in vr),random_mean_bytes=sum(int(v['submitted_read']) for v in rr)/reads,random_mean_us=sum(float(v['seconds']) for v in rr)*1e6/reads,rss_KiB=int(pa['rss_KiB']),mode_counts=init['modes'],records=int(mut['records'])))
with open('summary.csv','w',newline='') as f:
 w=csv.DictWriter(f,fieldnames=rows[0].keys());w.writeheader();w.writerows(rows)
d=collections.defaultdict(list)
for r in rows:
 if r['file'].startswith('trial-'):d[r['profile'],r['block']].append(r)
metrics=['allocated_pct','random_mean_bytes','random_mean_us','mutation_sec','invert_sec','verify_sec','init_sec']
with open('means.csv','w',newline='') as f:
 w=csv.DictWriter(f,fieldnames=['profile','block','n']+metrics);w.writeheader();
 for (p,b),v in sorted(d.items()):w.writerow(dict(profile=p,block=b,n=len(v),**{m:statistics.mean(x[m] for x in v) for m in metrics}))
