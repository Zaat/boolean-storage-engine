#!/bin/bash
set -eu
cd /mnt/data/v31_work
D=$(mktemp -d /mnt/data/v31-tests.XXXXXX)
trap 'rm -f "$D"/*.bin; rmdir "$D"' EXIT
C=(-O3 -march=native -pthread -fopenmp)
for pair in '14 16' '15 32'; do
  read -r shift kib <<< "$pair"
  gcc "${C[@]}" -DBLOCK_SHIFT="$shift" v31_format_test.c -o "/tmp/v31format$kib"
  gcc "${C[@]}" -DBLOCK_SHIFT="$shift" v30_init_test.c -o "/tmp/v31init$kib"
  /tmp/v31init"$kib" "$D/old.bin" "$D/new.bin" > "init$kib.txt"
  rm "$D/old.bin" "$D/new.bin"
  /tmp/v31format"$kib" create "$D/f$kib.bin" >> format.txt
  /tmp/v31format"$kib" open "$D/f$kib.bin" >> format.txt
done
for pair in '16 32' '32 16'; do
  read -r reader file <<< "$pair"
  set +e
  /tmp/v31format"$reader" open "$D/f$file.bin" >> format.txt 2>&1
  rc=$?
  set -e
  echo "cross_open reader_KiB=$reader file_KiB=$file exit=$rc" >> format.txt
  test "$rc" = 2
done
for name in v25_codec_test v27_arena_test v28_budget_test v29_write_test; do
  gcc "${C[@]}" "$name.c" -o "/tmp/v31_$name"
  if [ "$name" = v29_write_test ]; then /tmp/v31_"$name" "$D/repeated.bin" > "$name.txt"; else /tmp/v31_"$name" > "$name.txt"; fi
done
