#!/usr/bin/env python3
"""Exact packed-size plan, not materialization. Conservative per-shard rounding/pool.
Requires complete contiguous size-only CSV. Never allocates payload.
"""
import csv,glob,json,os,sys,hashlib
from pathlib import Path
ROOT=Path(__file__).parent
G=4194304; P=4096; M=1024**2; HARD_DISK=1024*M; HARD_RAM=512*M; EXTRA=128*M
MAX_GROUPS=8000; POOL=4000*16+32 # worst case each shard, one new history
OPERATING=1100*M # explicit provisional assumption: ambient + all nonpayload runtime/cache
META=16*M # disk allowance outside payload
roundp=lambda n:(n+P-1)//P*P
rows=[tuple(map(int,r)) for p in sorted((ROOT/'logs').glob('range-*.csv')) for r in csv.reader(p.open())]
assert len(rows)==166894 and all(r[0]==i and r[1]>0 and r[2]==128 for i,r in enumerate(rows))
prefix=[0]
for _,n,_ in rows:prefix.append(prefix[-1]+n+128*16)
def budget(path):
 s=os.statvfs(path);return s.f_bavail*s.f_frsize
memmax=int(Path('/sys/fs/cgroup/memory.max').read_text());cur=int(Path('/sys/fs/cgroup/memory.current').read_text());disk=budget('/mnt/data');shm=budget('/dev/shm')
# Prioritize disk; cap RAM by BOTH tmpfs and cgroup after runtime/reserves.
D=disk-HARD_DISK-EXTRA-META; R=min(shm,memmax-HARD_RAM-EXTRA-OPERATING)
def shard(i,a,b,t):
 base=prefix[b]-prefix[a]+32;return dict(id=i,first=a,groups=b-a,tier=t,logical_bits=(b-a)*G,base_length=base,base_rounded=roundp(base),pool_allowance=roundp(POOL),backing_allowance=roundp(base)+roundp(POOL))
def plan(target):
 n=(target+G-1)//G;a=0;ds=rs=0;ss=[]
 while a<n:
  b=min(a+MAX_GROUPS,n);x=shard(len(ss),a,b,'disk')
  if ds+x['backing_allowance']<=D:
   ss.append(x);ds+=x['backing_allowance'];a=b;continue
  lo,hi=a,b
  while hi-lo>1:
   m=(hi+lo)//2
   if ds+shard(len(ss),a,m,'disk')['backing_allowance']<=D:lo=m
   else:hi=m
  if lo>a:
   x=shard(len(ss),a,lo,'disk');ss.append(x);ds+=x['backing_allowance'];a=lo
  break
 while a<n:
  b=min(a+MAX_GROUPS,n);x=shard(len(ss),a,b,'ram');ss.append(x);rs+=x['backing_allowance'];a=b
 assert sum(s['groups'] for s in ss)==n
 return dict(target=target,rounded_bits=n*G,groups=n,exact_padded_index=prefix[n],disk_backing_allowance=ds,ram_backing_allowance=rs,total_allowance=ds+rs,disk_margin_after_all_reserves=D-ds,ram_margin_after_all_reserves=R-rs,modeled_go=ds<=D and rs<=R,shards=ss)
result=dict(disk_available=disk,tmpfs_available=shm,memory_limit=memmax,memory_current=cur,operating_assumption=OPERATING,hard_disk_reserve=HARD_DISK,hard_ram_reserve=HARD_RAM,extra_each=EXTRA,disk_metadata_allowance=META,disk_budget=D,ram_budget=R,plans=[plan(650_000_000_000),plan(700_000_000_000)])
print(json.dumps(result,indent=2))
