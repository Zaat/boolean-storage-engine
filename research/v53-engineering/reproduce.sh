#!/bin/bash
set -euo pipefail
# argument is path to restored exact V52 release directory
cd "$(dirname "$0")"
V52=$(realpath "${1:?exact V52 source directory required}")
(cd "$V52" && sha256sum -c SHA256SUMS)
gcc -O3 -march=native -DBLOCK_SHIFT=12 -fopenmp "$V52/src/staged52.c" -lzstd -o /tmp/v52-baseline
gcc -O3 -march=native -DBLOCK_SHIFT=12 -fopenmp src/staged53.c -lzstd -o /tmp/v53-candidate
gcc -O3 -march=native src/convert53.c -o /tmp/v53-convert
gcc -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer -no-pie src/pair_test.c -o /tmp/v53-pair-test
ASAN_OPTIONS=detect_leaks=1 UBSAN_OPTIONS=halt_on_error=1 /tmp/v53-pair-test
gcc -O1 -g -DBLOCK_SHIFT=12 -fopenmp -fsanitize=address,undefined -fno-omit-frame-pointer -no-pie src/staged53.c -lzstd -o /tmp/v53-san
python smoke53.py /tmp/v53-san 3
python bench.py 64 0 bp screen0
python bench.py 64 15111065706836454659 pb screen1
python bench.py 1152 0 bp scale0
python bench.py 1152 15111065706836454659 pb scale1
for p in 0 1 2 4 5; do python bench.py 8 0 bp fallback$p "$p"; done
python migrate_test.py /mnt/data
python migrate_test.py /dev/shm
python fault_test.py
python mixed_migration.py
python migration_scale.py 1152
