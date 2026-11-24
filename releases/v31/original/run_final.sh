#!/bin/bash
set -eu
cd /mnt/data/v31_work
D=$(mktemp -d /mnt/data/v31-final.XXXXXX)
trap 'rm -f "$D"/*.bin; rmdir "$D"' EXIT
C=(-O3 -march=native -pthread -fopenmp)
# Build from final header in both geometries.
gcc "${C[@]}" v31_hybrid.c -o /tmp/v31hybrid
gcc "${C[@]}" -DBLOCK_SHIFT=15 v31_hybrid.c -o /tmp/v31hybrid32
V29_SPARSE_SYNC=1 V29_VERIFY_KIB=1024 V26_COMPARE=1 /tmp/v31hybrid 16 4 "$D/buffered.bin" > final16.txt
V29_SPARSE_SYNC=1 V29_AIO_WRITE=1 V26_COMPARE=1 V26_DIRECT=1 V26_REVERSE=1 /tmp/v31hybrid 16 4 "$D/direct.bin" > final_direct16.txt
V31_MAPPED=1 V26_COMPARE=1 /tmp/v31hybrid32 16 4 "$D/mapped32.bin" > final32.txt
