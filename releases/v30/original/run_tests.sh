#!/bin/bash
set -euo pipefail
cd /mnt/data/v30_work
D=$(mktemp -d /mnt/data/v30-test.XXXXXX)
trap 'rm -rf -- "$D"' EXIT
for src in v30_init_test v30_init_bench v25_codec_test v27_arena_test v28_budget_test v29_write_test; do gcc -O3 -march=native -pthread -fopenmp "$src.c" -o "$D/$src"; done
"$D/v30_init_test" "$D/old.bin" "$D/new.bin" > init_test.txt 2>&1
rm -- "$D/old.bin" "$D/new.bin"
"$D/v25_codec_test" > codec.txt 2>&1
"$D/v27_arena_test" > arena.txt 2>&1
"$D/v28_budget_test" > budget.txt 2>&1
"$D/v29_write_test" "$D/repeated.bin" > sparse_stress.txt 2>&1
rm -- "$D/repeated.bin"
V29_VERIFY_KIB=1024 V29_SPARSE_SYNC=1 V26_COMPARE=1 /tmp/v30hybrid 16 4 "$D/smoke.bin" > final_smoke.txt 2>&1
rm -- "$D/smoke.bin"
V29_AIO_WRITE=1 V29_SPARSE_SYNC=1 V26_COMPARE=1 V26_DIRECT=1 V26_REVERSE=1 /tmp/v30hybrid 16 4 "$D/direct.bin" > final_direct.txt 2>&1
rm -- "$D/direct.bin"
for i in 1 2 3 4; do
 if [[ $i == 1 || $i == 4 ]]; then mode=legacy; else mode=stream; fi
 "$D/v30_init_bench" "$mode" 4096 "$D/bench.bin" > "init$i.txt" 2>&1
 sha256sum "$D/bench.bin" | cut -d' ' -f1 >> "init$i.txt"
 rm -- "$D/bench.bin"
done
printf 'exit_status=0\n'
