#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
# Only fresh disposable data; arguments exact previous V53 candidate and V52 source directories.
R=$(realpath "${1:?previous V53 candidate source dir}")
B=$(realpath "${2:?V52 source dir}")
(cd "$R" && sha256sum -c SHA256SUMS)
(cd "$B" && sha256sum -c SHA256SUMS)
for spec in "$R/src/staged53.c:/tmp/v53-candidate" "$B/src/staged52.c:/tmp/v52-baseline" "src/staged53.c:/tmp/v53-plus" "src/plan53.c:/tmp/v53-plan" "src/read53.c:/tmp/v53-read"; do gcc -O3 -march=native -DBLOCK_SHIFT=12 -fopenmp "${spec%:*}" -lzstd -o "${spec##*:}"; done
gcc -O3 -march=native src/convert53.c -o /tmp/v53-plus-convert
gcc -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer -no-pie src/pair_test.c -o /tmp/v53-plus-test
/tmp/v53-plus-test
for p in 0 1 2 3 4 5; do python compare.py 8 0 rp guard$p "$p"; /tmp/v53-plan 0 8 "$p" 0 2 check > "logs/plan-check-p$p.csv"; done
python compare.py 1152 0 rp scale0
python compare.py 1152 15111065706836454659 pr scale1
python test_read.py /tmp/v53-plus /tmp/v53-read
gcc -O1 -g -DBLOCK_SHIFT=12 -fopenmp -fsanitize=address,undefined -fno-omit-frame-pointer -no-pie src/staged53.c -lzstd -o /tmp/v53-plus-san
python smoke53.py /tmp/v53-plus-san 3
python migrate_test.py /mnt/data none,partial_payload,partial_index,truncate
python migrate_test.py /dev/shm none,partial_payload,partial_index,truncate
# Opt-in size-only plan. No dataset allocation; no persistent payload writes.
if [[ ${PLAN_FULL:-0} == 1 ]]; then
 for ((g=0;g<166894;g+=16000)); do n=$((166894-g)); (( n>16000 )) && n=16000 || true; /tmp/v53-plan "$g" "$n" 3 0 4 > "logs/range-$(printf '%06d' "$g").csv"; done
 python placement.py > logs/placement.json
fi
# Held-RAM qualification is NOT automatic. Review decision.md, live limits,
# placement and dedicated scratch paths, use held.py stages explicitly.
