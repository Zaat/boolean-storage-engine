#!/bin/bash
set -eu
cd /mnt/data/v32_work
D=$(mktemp -d /mnt/data/v32-full.XXXXXX)
trap 'rm -f "$D/back.bin"; rmdir "$D"' EXIT
cat /sys/fs/cgroup/memory.events > oom_before.txt
{
    date -u
    uname -a
    gcc --version | head -1
    cat /sys/fs/cgroup/memory.max /sys/fs/cgroup/memory.current /sys/fs/cgroup/cpu.max
    cat /proc/swaps
    df -B1 /mnt/data /tmp /dev/shm
    cat /sys/fs/cgroup/memory.swap.max /sys/fs/cgroup/memory.swap.current
} > environment.txt
# Fixed geometry and conservative resource checks; require fresh file.
# Do not attempt on unrelated or production storage.
free=$(df -B1 --output=avail /mnt/data | tail -1)
cur=$(cat /sys/fs/cgroup/memory.current)
if (( free < 31990000000 || cur > 515000000 )); then
    printf 'guard: free=%s memory_current=%s\n' "$free" "$cur" > full32.txt
    exit 2
fi
rc=0
MALLOC_ARENA_MAX=2 V25_CHUNK_MIB=1 V29_VERIFY_KIB=1024 V32_STREAM=1 V32_WAVE_MIB=64 V32_PREFIX_WRITE=1 bin/v32new32 39935 4600 "$D/back.bin" > full32.txt 2>&1 || rc=$?
printf 'exit_status=%s\n' "$rc" >> full32.txt
cat /sys/fs/cgroup/memory.events > oom_after.txt
exit "$rc"
