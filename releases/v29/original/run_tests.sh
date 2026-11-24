#!/bin/bash
set -euo pipefail
cd /mnt/data/v29_work
# Wait only for the active full-scale experiment from this same session.
for n in $(seq 1 150); do if grep -q '^exit_status=' full.txt && ! pgrep -f '^/tmp/v29hybrid auto auto ' >/dev/null; then break; fi; sleep 1; done
if pgrep -f '^/tmp/v29hybrid auto auto ' >/dev/null; then exit 4; fi
D=$(mktemp -d /mnt/data/v29-tests.XXXXXX)
trap 'rm -f "$D"/*.bin; rmdir "$D"' EXIT
for f in v29_hybrid v29_write_test v25_codec_test v27_arena_test v28_budget_test; do gcc -O3 -march=native -pthread -fopenmp "$f.c" -o "$D/$f.bin"; done
"$D/v25_codec_test.bin" > codec.txt
"$D/v27_arena_test.bin" > arena.txt
"$D/v28_budget_test.bin" > budget.txt
"$D/v29_write_test.bin" "$D/repeated.bin" > sparse_stress.txt
rm "$D/repeated.bin"
V29_SPARSE_SYNC=1 V29_VERIFY_KIB=1024 V26_COMPARE=1 "$D/v29_hybrid.bin" 16 4 "$D/smoke.bin" > final_sparse.txt
rm "$D/smoke.bin"
V29_SPARSE_SYNC=1 V29_AIO_WRITE=1 V26_COMPARE=1 V26_DIRECT=1 V26_REVERSE=1 "$D/v29_hybrid.bin" 16 4 "$D/smoke.bin" > final_direct.txt
rm "$D/smoke.bin"
for i in 1 2 3 4; do
  if ((i%2)); then V29_VERIFY_KIB=4096 V27_SKIP_BULK=1 "$D/v29_hybrid.bin" 1024 64 "$D/test.bin" > verify$i.txt;
  else V29_VERIFY_KIB=1024 V27_SKIP_BULK=1 "$D/v29_hybrid.bin" 1024 64 "$D/test.bin" > verify$i.txt; fi
  rm "$D/test.bin"
done
for i in 1 2 3 4; do
  if ((i%2)); then V27_SKIP_BULK=1 "$D/v29_hybrid.bin" 4096 64 "$D/test.bin" > sparse$i.txt;
  else V29_SPARSE_SYNC=1 V27_SKIP_BULK=1 "$D/v29_hybrid.bin" 4096 64 "$D/test.bin" > sparse$i.txt; fi
  rm "$D/test.bin"
done
printf 'exit_status=0\n'
