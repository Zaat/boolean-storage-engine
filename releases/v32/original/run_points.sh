#!/bin/bash
set -eu
cd /mnt/data/v32_work
D=$(mktemp -d /mnt/data/v32-points.XXXXXX)
trap 'rm -f "$D/back.bin"; rmdir "$D"' EXIT
for n in 1 2 3 4; do
    exe=bin/v32new32
    opts=(); if (( n==2 || n==3 )); then opts=(V32_PREFIX_WRITE=1); fi
    env MALLOC_ARENA_MAX=2 V27_SKIP_BULK=1 "${opts[@]}" "$exe" 4096 256 "$D/back.bin" > "point$n.txt" 2>&1
    rm "$D/back.bin"
    echo "trial $n completed"; grep -E 'parallel_write|write32 |verify window' "point$n.txt"
done
