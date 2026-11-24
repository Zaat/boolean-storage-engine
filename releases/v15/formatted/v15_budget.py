#!/usr/bin/env python3
"""Estimate a safe logical RAM/disk split; no allocation or system changes.
Calibrated for V9 entropy mode and the project's existing distribution only.
"""
import argparse, os, math
from pathlib import Path
p=argparse.ArgumentParser(); p.add_argument('bits',type=int);p.add_argument('--path',default='/mnt/data');p.add_argument('--ratio',type=float,default=35434348843/(372000161792/8));p.add_argument('--batch',type=int,default=128);p.add_argument('--ram-margin-mib',type=int,default=128);p.add_argument('--relocation-mib',type=int,default=32);a=p.parse_args()
MiB=2**20; block=65536; cg=Path('/sys/fs/cgroup'); s={k:int(v) for k,v in (line.split() for line in (cg/'memory.stat').read_text().splitlines())}; limit=int((cg/'memory.max').read_text()); fixed=s['anon']+s.get('shmem',0)+s.get('kernel',0)-s.get('slab_reclaimable',0); v=os.statvfs(a.path); disk=v.f_bavail*v.f_frsize; available=disk-(128+a.relocation_mib)*MiB; rounded=math.ceil(a.bits/(block*8))*block; disk_ratio=a.ratio+4095/(a.batch*block) # worst-case group padding
need=max(0,math.ceil((rounded-available/disk_ratio)/MiB)); budget=limit-fixed-a.ram_margin_mib*MiB; maxram=max(0,math.floor(budget/a.ratio/MiB)); maxbits=int((available/disk_ratio+maxram*MiB)*8)
print(f'fixed_memory_estimate={fixed} memory_limit={limit} available_disk={disk} reserved_disk={disk-available}');print(f'logical_RAM_MiB_min={need} logical_RAM_MiB_max={maxram} feasible_estimate={need<=maxram} estimated_max_bits={maxbits}');print('Estimate only; run with no other large benchmark active. Compression and kernel overhead can vary.')
