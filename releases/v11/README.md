# V11 — archived release

Indexed point access and direct compressed-bit modification; 371B verification.

Original files are preserved unchanged in `original/`; C/C++ readability copies are in `formatted/`. Python is preserved without reformatting. The historical raw logs are authoritative, not newly executed results.

## Original release notes

[Original notes](original/v11_README.md)

# V11 compressed Boolean benchmark

Build on Linux x86-64 with GCC, AVX-512/BMI2, and native Linux AIO:

```sh
gcc -O3 -march=native -pthread -DBLOCK_SHIFT=16 hybrid_v11.c -o v11
V9_ENTROPY=1 V9_AIO=1 V9_Q=2 V11_POINT=1 V11_FAST=1 ./v11 371000000000 4360 4 128 /path/to/new/scratch.bin
```

This requires about 32 GB of free disk space plus 4 GiB RAM in the tested environment. The scratch file must not exist; it is unlinked immediately after opening and released at exit. Do not run without sufficient resource headroom. `V11_FAST=1` enables direct encoded bit reads and literal flips, with full recompression and relocation fallback. Omit to run the matched baseline. `hybrid_v11_indexed.c` and `v11_point_baseline.h` are the earlier indexed-only version.

The 371B run verifies every logical word after bulk inversion, then verifies 60,000 sampled point reads and all words in the 500 modified pages. It does not perform a second complete post-point-update scan. This is an ephemeral single-writer benchmark, not yet a persistent/crash-recoverable database. Compressed data is physically stored; the original generator is used only for initialization and the verification oracle. The 370B indexed-only run completed bulk verification and reads but stopped at the reserved space limit during random updates (exit 5). The successful 371B run adjusted compressed RAM allocation and group size to allow relocation headroom. The 1 MiB sweep was interrupted during its point-read phase and is not a completed comparison.

Logs: `v11_371b_results.txt`, `v11_full_results.txt`, `v11_smoke.txt`, `v11_block_sweep.txt`, `v11_fast_compare.txt`. Each reported point-update run includes final fdatasync. Individual writes are not independently durable transactions. The codec supports arbitrary bit patterns, but the high-capacity results depend on the original compressible distribution and are not worst-case capacity guarantees.

## Files

- [hybrid_v11.c](original/hybrid_v11.c)
- [hybrid_v11_indexed.c](original/hybrid_v11_indexed.c)
- [v11_371b_results.txt](original/v11_371b_results.txt)
- [v11_README.md](original/v11_README.md)
- [v11_block_sweep.txt](original/v11_block_sweep.txt)
- [v11_fast_compare.txt](original/v11_fast_compare.txt)
- [v11_full_results.txt](original/v11_full_results.txt)
- [v11_point.h](original/v11_point.h)
- [v11_point_baseline.h](original/v11_point_baseline.h)
- [v11_smoke.txt](original/v11_smoke.txt)
- [v9_cache.h](original/v9_cache.h)
