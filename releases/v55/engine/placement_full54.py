"""Exact size-only model for the qualified tier-aware policy. No materialization.
Keep the historical operating allowance and explicit hard/extra headroom.
The native legacy and old unified policies are comparison models only.
"""
import csv,glob,hashlib,json,os,pathlib
from tier54 import fs_budget,DISK_FLOOR,TMPFS_FLOOR,MEMORY_FLOOR
G=4194304; M=1<<20; P=4096; MAX_GROUPS=8000
HARD_DISK=1024*M; HARD_RAM=512*M; EXTRA=128*M; OPERATING=1100*M
MAX_STATE=2*M; JOURNAL=16*M; MARKER=4096; GLOBAL=512<<10
POOL=65536; DIR=2*M; ARENA=M; META=16*M; FS_SLOP=65536
paths=sorted(glob.glob('q4-evidence/q4-range-*.csv')); rows=[tuple(map(int,r)) for p in paths for r in csv.reader(open(p))]
assert len(rows)==170470 and all(len(r)==5 and r[0]==i and r[1]>0 and r[2]>0 and r[3:]==(128,128) for i,r in enumerate(rows))
roundp=lambda n:(n+P-1)//P*P
def avail(p):
    s=os.statvfs(p);return s.f_bavail*s.f_frsize
cg=pathlib.Path('/sys/fs/cgroup');dfloor,disk=fs_budget('/mnt/data');rfloor,ram=fs_budget('/dev/shm');limit=int((cg/'memory.max').read_text());current=int((cg/'memory.current').read_text());assert dfloor==DISK_FLOOR and rfloor==TMPFS_FLOOR
assert current<OPERATING
prefix={5:[0],6:[0]}
for r in rows:
    for mode in (5,6):prefix[mode].append(prefix[mode][-1]+r[mode-4]+128*8)
def shard(mode,a,b,t,unified):
    base=prefix[mode][b]-prefix[mode][a]+32
    return dict(first=a,groups=b-a,tier=t,bits=(b-a)*G,base_length=base,base_rounded=roundp(base),allowance=roundp(base)+FS_SLOP+POOL+(DIR+ARENA if unified else 0))
def layout(n,mode,policy,disk_extra=0):
    unified=policy!='native-legacy';ss=[];a=0;disk_charge=0
    def fs_fixed(t):
        if not unified:return HARD_DISK+EXTRA+META if t=='disk' else 0
        hard=rfloor if t=='ram' and policy=='unified-tier-aware' else HARD_DISK
        # Existing preflight: 3 journal maxima, 2 states, retained per-shard receipts, coordinator.
        return hard+3*JOURNAL+2*MAX_STATE+EXTRA+JOURNAL+META+(2*GLOBAL if t=='disk' else 0)
    def fs_charge(t,backing,count):return backing+fs_fixed(t)+(count*(MAX_STATE+MARKER) if unified else 0)
    while a<n:
        b=min(n,a+MAX_GROUPS);lo=a;hi=b+1
        while hi-lo>1:
            mid=(lo+hi)//2;x=shard(mode,a,mid,'disk',unified)
            if fs_charge('disk',disk_charge+x['allowance'],len(ss)+1)<=disk-disk_extra:lo=mid
            else:hi=mid
        if lo==a:break
        x=shard(mode,a,lo,'disk',unified);ss.append(x);disk_charge+=x['allowance'];a=lo
        if lo<b:break
    nd=len(ss);ram_charge=0
    while a<n:
        b=min(n,a+MAX_GROUPS);x=shard(mode,a,b,'ram',unified);ss.append(x);ram_charge+=x['allowance'];a=b
    nr=len(ss)-nd
    # Charge all retained receipt allowance and maximum guard workspace in addition to
    # historical operating envelope; this intentionally errs on the conservative side.
    cg_required=ram_charge+OPERATING+HARD_RAM+EXTRA+(JOURNAL+8*JOURNAL+len(ss)*(MAX_STATE+MARKER)+2*GLOBAL+2*MAX_STATE+META if unified else 0)
    dm=disk-fs_charge('disk',disk_charge,nd);rm=ram-fs_charge('ram',ram_charge,nr);cm=limit-cg_required
    return dict(mode=mode,policy=policy,bits=n*G,groups=n,padded_index=prefix[mode][n],disk_shards=nd,ram_shards=nr,disk_backing_allowance=disk_charge,ram_backing_allowance=ram_charge,disk_margin=dm,tmpfs_margin=rm,cgroup_margin=cm,modeled_go=min(dm,rm,cm)>=0,shards=ss)
plans=[];ceilings=[];balanced=[]
for mode in (5,6):
    for policy in ('native-legacy','unified-legacy','unified-tier-aware'):
        for target in (700_000_000_000,701_000_000_000,701_500_000_000,710_000_000_000,715_000_000_000):plans.append(dict(target=target,**layout((target+G-1)//G,mode,policy)))
        lo,hi=0,len(rows)+1
        while hi-lo>1:
            m=(hi+lo)//2
            if layout(m,mode,policy)['modeled_go']:lo=m
            else:hi=m
        ceilings.append(layout(lo,mode,policy))
# Keep a further 256 MiB disk margin for the proposed full run, on top
# of all historical floors and allowances. No reduction of cgroup reserve.
for target in (710_000_000_000,715_000_000_000):
    balanced.append(dict(target=target,extra_disk=258*M,**layout((target+G-1)//G,6,'unified-tier-aware',258*M)))
assert all(prefix[6][i]<=prefix[5][i] for i in (166894,170470))
print(json.dumps(dict(disk_available=disk,tmpfs_available=ram,memory_limit=limit,memory_current=current,operating_assumption=OPERATING,hard_disk=HARD_DISK,hard_ram=HARD_RAM,hard_tmpfs=rfloor,extra_each=EXTRA,filesystem_slop_per_shard=FS_SLOP,source_files={p:hashlib.sha256(open(p,'rb').read()).hexdigest() for p in paths},plans=plans,ceilings=ceilings,balanced=balanced),indent=2))
