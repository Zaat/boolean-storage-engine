#!/bin/sh
# Run in a disposable repository checkout from this checkpoint directory.
set -eu
cd "$(dirname "$0")"
mkdir -p src
cp ../../../releases/v53/src/*.h src/
cp ../decoder-iteration2/golomb11.h src/
cp ../v54-next/integrated/staged54.c src/
cp ../relocation-arena/src/reloc54.c src/
cp ../relocation-arena/relocate.py ../relocation-arena/session54.py .
cp ../recoverable-inversion/packed54.py .
cp ../automatic-compaction/auto54.py ../automatic-compaction/global_auto54.py ../automatic-compaction/test_auto54.py .
cp ../global-addressing/global54.py .
cp ../packed-extents/test_packed.py .
