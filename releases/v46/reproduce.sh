#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
D=$(mktemp -d /mnt/data/v46-backing.XXXXXX)
trap 'rm -f "$D/base" "$D/base.pool" "$D/bench"; rmdir "$D"' EXIT
gcc -O3 -march=native -Wall -Wextra bench46.c -lzstd -llz4 -o "$D/bench" 2>build-warnings.txt
for type in 0 1 2 3 4 5; do
  for seed in 0 0xD1B54A32D192ED03; do
    if [[ $type == 1 && $seed != 0 ]]; then continue; fi
    "$D/bench" "$type" "$seed" "$D/base" | tee "profile-$type-$seed.txt"
    rm -f "$D/base" "$D/base.pool"
  done
done
