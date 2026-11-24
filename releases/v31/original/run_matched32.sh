#!/bin/bash
set -eu
cd /mnt/data/v31_work
D=$(mktemp -d /mnt/data/v31-matched32.XXXXXX)
trap 'rm -f "$D/back.bin"; rmdir "$D"' EXIT
for n in 1 2; do
  MALLOC_ARENA_MAX=2 V25_CHUNK_MIB=1 /tmp/v31hybrid32 4096 256 "$D/back.bin" > "matched32_$n.txt" 2>&1
  rm "$D/back.bin"
done
