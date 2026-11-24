#!/bin/bash
set -eu
cd /mnt/data/v31_work
D=$(mktemp -d /mnt/data/v31-matched.XXXXXX)
trap 'rm -f "$D/back.bin"; rmdir "$D"' EXIT
for n in 1 2; do
  if [ "$n" = 1 ]; then unset V26_REVERSE; else export V26_REVERSE=1; fi
  MALLOC_ARENA_MAX=2 V31_MAPPED=1 V31_WINDOW_MIB=32 V26_COMPARE=1 V25_CHUNK_MIB=1 /tmp/v31hybrid 4096 256 "$D/back.bin" > "matched$n.txt" 2>&1
  rm "$D/back.bin"
done
