#!/bin/bash
set -eu
cd /mnt/data/v32_work
D=$(mktemp -d /mnt/data/v32-final.XXXXXX)
trap 'rm -f "$D/back.bin"; rmdir "$D"' EXIT
for g in 16 32; do
    bin/test$g "$D/back.bin" > "test$g.txt" 2>&1
    rm "$D/back.bin"
done
