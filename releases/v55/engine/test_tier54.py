"""Tier policy and cache eviction tests; never fill the shared filesystem."""
import os,tempfile,pathlib
from unittest.mock import patch
from tier54 import *
from run_qualification54 import safe,LIMIT

def run():
    assert fs_budget('/mnt/data')[0]==DISK_FLOOR
    assert fs_budget('/dev/shm')[0]==TMPFS_FLOOR
    for p,floor in [('/mnt/data',DISK_FLOOR),('/dev/shm',TMPFS_FLOOR)]:
        with tempfile.TemporaryDirectory(dir=p) as d:
            assert fs_budget(d)[0]==floor
            # Policy boundaries, without changing any real quotas.
            with patch('tier54.fs_budget',return_value=(floor,floor+123)):
                guard_fs(d,123,'bound')
                try:guard_fs(d,124,'bound');raise AssertionError('guard')
                except RuntimeError:pass
            f=os.open(pathlib.Path(d)/'f',os.O_CREAT|os.O_RDWR,0o600)
            try:
                os.write(f,b'x'*8192);os.fdatasync(f)
                evict_disk(f,0,8192);assert os.pread(f,8192,0)==b'x'*8192
            finally:os.close(f)
    with patch('tier54._statfs',None):assert fs_budget('/dev/shm')[0]==DISK_FLOOR
    assert safe(LIMIT-MEMORY_FLOOR,DISK_FLOOR,TMPFS_FLOOR)
    for c,d,r in [(LIMIT-MEMORY_FLOOR+1,DISK_FLOOR,TMPFS_FLOOR),(0,DISK_FLOOR-1,TMPFS_FLOOR),(0,DISK_FLOOR,TMPFS_FLOOR-1)]:assert not safe(c,d,r)
    print('TIER PASS filesystem identity, unknown fallback, exact guard boundaries, independent cgroup floor, eviction byte identity')
if __name__=='__main__':run()
