#!/bin/bash
set -eu
cd "$(dirname "$0")"
D=$(mktemp -d /mnt/data/v49-repro.XXXXXX)
trap 'rm -f "$D/base" "$D/base.pool" "$D/plan" "$D/old" "$D/new" "$D/san"; rmdir "$D"' EXIT
gcc -O3 -march=native -fopenmp plan_scalar.c -o "$D/plan"
"$D/plan" 376000000000 /mnt/data
gcc -O3 -march=native -DBLOCK_SHIFT=12 -DCORPUS_BLOCKS=1152UL bench48.c -lzstd -o "$D/old"
gcc -O3 -march=native -DBLOCK_SHIFT=12 -DCORPUS_BLOCKS=1152UL -fopenmp bench49.c -lzstd -o "$D/new"
for seed in 0 0xD1B54A32D192ED03; do
  if [ "$seed" = 0 ]; then order='base 1 2 4'; else order='4 2 1 base'; fi
  for w in $order; do
    b="$D/new"; [ "$w" != base ] || b="$D/old"
    V49_WORKERS="$w" /usr/bin/time -f 'wall=%e rss=%M' timeout 45 "$b" 3 "$seed" 2 "$D/base"
    rm "$D/base" "$D/base.pool"
  done
done
gcc -O1 -g -DBLOCK_SHIFT=12 -DCORPUS_BLOCKS=8UL -fopenmp -fsanitize=address,undefined -fno-omit-frame-pointer -no-pie bench49.c -lzstd -o "$D/san"
for profile in 0 1 3 4 5; do
  ASAN_OPTIONS=detect_leaks=1 V49_WORKERS=4 timeout 20 "$D/san" "$profile" 0 2 "$D/base"
  rm "$D/base" "$D/base.pool"
done
# Record run intentionally separate, after fresh preflight and user approval of environment.
# Compile scale50 with CORPUS_BLOCKS=11921UL, then run guarded_scale.py in a supported sandbox.
