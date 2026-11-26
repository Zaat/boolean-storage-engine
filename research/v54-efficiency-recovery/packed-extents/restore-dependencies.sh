#!/bin/sh
# Run from a disposable copy of packed-extents in its repository location.
set -eu
cd "$(dirname "$0")"
mkdir -p src
for f in frozen_corpus.h legacy_guard.h pair3.h pair3_reference.h point_native.h run6.h scalar46.h v40_mutation.h v40_pool.h; do cp "../../../releases/v53/src/$f" src/; done
cp ..//decoder-iteration2/golomb11.h src/
cp ../v54-next/integrated/staged54.c src/
cp ../relocation-arena/src/reloc54.c src/
cp ../relocation-arena/relocate.py ../relocation-arena/session54.py .
sha256sum -c SHA256SUMS
