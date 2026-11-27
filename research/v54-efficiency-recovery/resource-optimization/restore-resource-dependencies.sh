#!/bin/sh
# Run from disposable checkout, not a live store.
set -eu
cd "$(dirname "$0")"
mkdir -p src baseline-src
cp ../../../releases/v53/src/*.h src/
cp ../decoder-iteration2/golomb11.h src/
cp ../v54-next/integrated/staged54.c baseline-src/
cp ../relocation-arena/src/reloc54.c baseline-src/
cp ../inversion-optimization/src/invert54.c baseline-src/
cp ../relocation-arena/relocate.py ../relocation-arena/session54.py .
cp ../automatic-compaction/auto54.py ../automatic-compaction/test_auto54.py .
cp ../global-addressing/global54.py .
cp ../packed-extents/test_packed.py .
cp ../inversion-optimization/patch54.py ../inversion-optimization/test_inversion54.py ../inversion-optimization/bench_inversion54.py .
cp ../global-inversion/packed54.py ../global-inversion/global_auto54.py ../global-inversion/test_global_invert54.py .
cp ../recovery-reservation/reserve54.py ../recovery-reservation/test_reserve54.py ../recovery-reservation/bench_reserve54.py .
sha256sum -c resource-SHA256SUMS
