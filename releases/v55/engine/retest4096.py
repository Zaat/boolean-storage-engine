import os, sys, tempfile
from guarded_monitor54 import run
frames, seed, groups, out = sys.argv[1:]
with tempfile.TemporaryDirectory(prefix='bse4096-retest-',dir='/mnt/data') as d, tempfile.TemporaryDirectory(prefix='bse4096-retest-',dir='/dev/shm') as r:
    os.environ.update(BSE_TEST_DISK=d,BSE_TEST_RAM=r, BSE_BENCH_FRAMES=frames,BSE_INVERT_WORKERS='4',INV_PATCH='1',INV_PATCH_NATIVE='1',INV_PATCH_DECODE_NATIVE='1')
    rc=run(out,[sys.executable,'qualify_global54.py',groups,seed,'6'],timeout=90)
sys.exit(rc)
