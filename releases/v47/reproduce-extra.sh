#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
D=$(mktemp -d /mnt/data/v47-extra.XXXXXX)
trap 'rm -f "$D/base" "$D/base.pool" "$D/bench"; rmdir "$D"' EXIT
gcc -O3 -march=native -DBLOCK_SHIFT=19 bench47.c -lzstd -o "$D/bench"
for p in 3 5; do
 "$D/bench" "$p" 0 1 "$D/base" | tee "control-adaptive512-$p.txt"
 rm -f "$D/base" "$D/base.pool"
done
gcc -O1 -g -march=native -DBLOCK_SHIFT=12 -DCORPUS_BLOCKS=8 -fsanitize=address,undefined -fno-omit-frame-pointer -no-pie bench47.c -lzstd -o "$D/bench"
for p in 0 1 3 5; do
 ASAN_OPTIONS=detect_leaks=1:abort_on_error=1 UBSAN_OPTIONS=halt_on_error=1 "$D/bench" "$p" 0 1 "$D/base"
 rm -f "$D/base" "$D/base.pool"
done | tee sanitizer.txt
gcc -O3 -march=native -DBLOCK_SHIFT=12 -DCORPUS_BLOCKS=1152 bench47.c -lzstd -o "$D/bench"
for p in 3 5; do
 label=B2b; if [[ $p == 5 ]]; then label=B3; fi
 timeout 90 "$D/bench" "$p" 0 1 "$D/base" | tee "scale-$label-4KiB.txt"
 rm -f "$D/base" "$D/base.pool"
done
