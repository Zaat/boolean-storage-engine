#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
D=$(mktemp -d /mnt/data/v47-backing.XXXXXX)
trap 'rm -f "$D/base" "$D/base.pool" "$D/bench12" "$D/bench14" "$D/bench16" "$D/bench19"; rmdir "$D"' EXIT
for shift in 12 14 16 19; do
  gcc -O3 -march=native -DBLOCK_SHIFT="$shift" -Wall -Wextra bench47.c -lzstd -o "$D/bench$shift" 2>"build-$shift.txt"
done
if [[ $# == 0 ]]; then set -- 0 1 2 3 4 5; fi
for type in "$@"; do
 for seed in 0 0xD1B54A32D192ED03; do
  if [[ $type == 1 && $seed != 0 ]]; then continue; fi
  for shift in 19 12 14 16; do
    adaptive=1; if [[ $shift == 19 ]]; then adaptive=0; fi
    "$D/bench$shift" "$type" "$seed" "$adaptive" "$D/base" | tee "trial-$type-$seed-$shift.txt"
    rm -f "$D/base" "$D/base.pool"
  done
 done
done
