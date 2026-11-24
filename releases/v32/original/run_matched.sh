#!/bin/bash
set -eu
cd /mnt/data/v32_work
D=$(mktemp -d /mnt/data/v32-matched.XXXXXX)
trap 'rm -f "$D/back.bin"; rmdir "$D"' EXIT
for n in 1 2 3 4; do
    exe=bin/v32; test "$n" -lt 3 || exe=bin/v32_32
    reverse=(); if (( n % 2 == 0 )); then reverse=(V26_REVERSE=1); fi
    env MALLOC_ARENA_MAX=2 V32_STREAM=1 V32_WAVE_MIB=64 V26_COMPARE=1 V25_CHUNK_MIB=2 "${reverse[@]}" "$exe" 4096 256 "$D/back.bin" > "matched$n.txt" 2>&1
    rm "$D/back.bin"
    echo "trial $n completed"; grep -E 'bulk25|bulk32|verify window' "matched$n.txt"
done
