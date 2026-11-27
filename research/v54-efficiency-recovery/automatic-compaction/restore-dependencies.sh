#!/bin/sh
set -eu
cd "$(dirname "$0")"
mkdir -p src
cp ../../../releases/v53/src/*.h src/
cp ../decoder-iteration2/golomb11.h src/
cp ../v54-next/integrated/staged54.c src/
cp ../relocation-arena/src/reloc54.c src/
cp ../relocation-arena/relocate.py ../relocation-arena/session54.py .
cp ../packed-extents/test_packed.py .
cp ../global-addressing/global54.py .
sha256sum -c auto-SHA256SUMS
