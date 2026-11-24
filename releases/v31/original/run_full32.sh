#!/bin/bash
set -u
cd /mnt/data/v31_work
D=$(mktemp -d /mnt/data/v31-full32.XXXXXX)
trap 'rm -f "$D/back.bin"; rmdir "$D"' EXIT
cat /sys/fs/cgroup/memory.events > oom_before.txt
MALLOC_ARENA_MAX=2 V25_CHUNK_MIB=1 V29_VERIFY_KIB=1024 /tmp/v31hybrid32 39935 4597 "$D/back.bin" > full32.txt 2>&1
rc=$?
printf 'exit_status=%s\n' "$rc" >> full32.txt
cat /sys/fs/cgroup/memory.events > oom_after.txt
exit "$rc"
