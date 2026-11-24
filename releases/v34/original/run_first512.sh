#!/bin/bash
set -u
cd /mnt/data/v34_work
D=$(mktemp -d /mnt/data/v34-full.XXXXXX)
trap 'rm -f "$D/back.bin"; rmdir "$D"' EXIT
cat /sys/fs/cgroup/memory.events > oom512_before.txt
{ date -u; uname -a; gcc --version | head -1; df -B1 /mnt/data; cat /sys/fs/cgroup/memory.max /sys/fs/cgroup/memory.current /sys/fs/cgroup/cpu.max; cat /proc/swaps; } > environment512.txt
free=$(df -B1 --output=avail /mnt/data | tail -1)
cur=$(cat /sys/fs/cgroup/memory.current)
if (( free < 31990000000 || cur > 580000000 )); then
  printf 'preflight guard disk=%s current=%s\n' "$free" "$cur" > full512.txt
  exit 2
fi
rc=0
MALLOC_ARENA_MAX=2 V34_TIGHT=1 V34_PUNCH=1 V22_DIRECT=1 V25_CHUNK_MIB=2 V29_VERIFY_KIB=1024 /tmp/v34hybrid512 40060 4644 "$D/back.bin" > full512.txt 2>&1 || rc=$?
printf 'exit_status=%s\n' "$rc" >> full512.txt
cat /sys/fs/cgroup/memory.events > oom512_after.txt
exit "$rc"
