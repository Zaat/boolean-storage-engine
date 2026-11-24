#!/bin/bash
set -u
cd /mnt/data/v29_work
D=$(mktemp -d /mnt/data/v29-full.XXXXXX)
trap 'rm -f "$D/back.bin"; rmdir "$D"' EXIT
cat /sys/fs/cgroup/memory.events > oom_before.txt
MALLOC_ARENA_MAX=2 V28_RAM_RESERVE_MIB=64 V28_DISK_RESERVE_MIB=32 V25_CHUNK_MIB=1 /tmp/v29hybrid auto auto "$D/back.bin" > full.txt 2>&1
rc=$?
printf 'exit_status=%s\n' "$rc" >> full.txt
cat /sys/fs/cgroup/memory.events > oom_after.txt
exit "$rc"
