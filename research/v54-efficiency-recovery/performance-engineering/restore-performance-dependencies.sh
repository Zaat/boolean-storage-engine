#!/bin/sh
# Use only in disposable repository checkout, never live storage.
set -eu
cd "$(dirname "$0")"
(cd ../resource-optimization && sh restore-resource-dependencies.sh)
mkdir -p src baseline-src reference
for f in ../resource-optimization/src/*.h; do cp "$f" src/; done
cp ../resource-optimization/src/staged54.c src/
cp ../resource-optimization/baseline-src/*.c baseline-src/
for f in ../resource-optimization/*.py; do
    n=$(basename "$f")
    case "$n" in inversion54.py|global_invert54.py) continue;; esac
    cp "$f" .
done
cp ../resource-optimization/inversion54.py ../resource-optimization/global_invert54.py reference/
cp ../resource-optimization/src/invert54.c ../resource-optimization/src/reloc54.c reference/
sha256sum -c performance-SHA256SUMS
