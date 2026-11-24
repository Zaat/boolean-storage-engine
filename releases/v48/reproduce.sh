#!/usr/bin/env bash
set -eu
# Bounded screening + one scale pair; no full-capacity attempt.
cd "$(dirname "$0")"
D=$(mktemp -d /mnt/data/v48-repro.XXXXXX)
trap 'rm -f "$D/base" "$D/base.pool" "$D/screen" "$D/scale" "$D/unit" "$D/san" "$D/plan"; rmdir "$D"' EXIT
gcc -O3 -march=native -fopenmp planner/plan_scalar.c -o "$D/plan"
"$D/plan" 376000000000 /mnt/data
cd run6
gcc -O3 -march=native -DBLOCK_SHIFT=12 bench48.c -lzstd -o "$D/screen"
for seed in 0 0xD1B54A32D192ED03; do
  for mode in 1 2 2 1; do
    /usr/bin/time -f 'wall=%e rss=%M' "$D/screen" 3 "$seed" "$mode" "$D/base"
    rm "$D/base" "$D/base.pool"
  done
done
gcc -O3 -march=native -DBLOCK_SHIFT=12 -DCORPUS_BLOCKS=1152UL bench48.c -lzstd -o "$D/scale"
for mode in 2 1; do
  /usr/bin/time -f 'wall=%e rss=%M' "$D/scale" 3 0 "$mode" "$D/base"
  rm "$D/base" "$D/base.pool"
done
gcc -O1 -g -DBLOCK_SHIFT=12 -fsanitize=address,undefined -fno-omit-frame-pointer -no-pie run6_test.c -lzstd -o "$D/unit"
ASAN_OPTIONS=detect_leaks=1 "$D/unit"
gcc -O1 -g -DBLOCK_SHIFT=12 -DCORPUS_BLOCKS=8UL -fsanitize=address,undefined -fno-omit-frame-pointer -no-pie bench48.c -lzstd -o "$D/san"
for profile in 0 1 3 4 5; do
  ASAN_OPTIONS=detect_leaks=1 "$D/san" "$profile" 0 2 "$D/base"
  rm "$D/base" "$D/base.pool"
done
