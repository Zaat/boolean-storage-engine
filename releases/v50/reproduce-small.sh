#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
d=$(mktemp -d)
trap 'rm -f "$d/shard-0" "$d/shard-1" "$d/shard-0.pool" "$d/shard-1.pool" "$d/staged50"; rmdir "$d"' EXIT
gcc -O3 -march=native -DBLOCK_SHIFT=12 -fopenmp src/staged50.c -lzstd -o "$d/staged50"
# 16 groups total, 8 per shard, 67,108,864 bits; all simultaneously resident.
for phase in init mutate scan0 invert scan1; do
  for i in 0 1; do
    V49_WORKERS=4 timeout 20 "$d/staged50" "$phase" "$((i*8))" 8 16 3 0 2 "$d/shard-$i"
  done
done
