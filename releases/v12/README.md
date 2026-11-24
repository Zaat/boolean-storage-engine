# V12 — archived release

Parallel writers and full post-update verification.

Original files are preserved unchanged in `original/`; C/C++ readability copies are in `formatted/`. Python is preserved without reformatting. The historical raw logs are authoritative, not newly executed results.

## Original release notes

[Original notes](original/v12_README.md)

# V12 compressed Boolean storage benchmark

Derived from V11, using the identical `orig()` initialization distribution. Build on Linux x86-64 with GCC, AVX-512/BMI2, and native Linux AIO:

```sh
gcc -O3 -march=native -pthread -DBLOCK_SHIFT=16 -DTESTREADS=6000 -DTESTWRITES=1000 hybrid_v12.c -o v12
V9_ENTROPY=1 V9_AIO=1 V9_Q=2 V11_POINT=1 V11_FAST=1 V12_WRITERS=4 V12_FULL_POST=1 ./v12 371000000000 4360 4 128 /path/to/new/scratch.bin
```

This full-size command requires approximately 32 GB of free disk space and a 4 GiB or larger RAM allowance with enough headroom for the OS/runtime. The scratch file must not exist and is unlinked immediately after opening. It is automatically released when the benchmark exits. Use a smaller dataset to start, e.g. 8589934592 bits and 128 logical RAM MiB. The program stores compressed data physically; the deterministic generator is used for initialization and verification, not for reads.

V12 adds group-locked parallel point writers (separate scratch buffers per thread) and an optional sector-only read path (`V12_SECTOR=1`). Whole-group locking protects adjacent packed blocks sharing a sector. Reads and writes are separate benchmark phases; simultaneous reads and writes are not yet supported by an exposed thread-safe interface. `V12_MAX_READERS` controls the power-of-two reader sweep (default 8). `V12_FULL_POST=1` checks every word again after point updates, including unaffected pages. `V9_BUFFERED=1` opts into OS page caching; measured system-call bytes are not device-level hardware I/O counters. Final `fdatasync` is included in the write benchmark but individual updates are not individually durable transactions. This is not yet a persistent database. No lazy inversion or overlays replace physically stored values.

Matched runs used `-DTESTREADS=6000 -DTESTWRITES=2000`, 8589934592 bits, 128 MiB logical RAM, 4 bulk workers and 128 blocks/group. See `v12_matched.txt`. Each configuration is a single trial; timing varies with underlying storage load. Buffered results should not be extrapolated to full capacity. The capacity benchmark uses 1000 writes. Compression supports arbitrary values but the full-size capacity depends on the compressible workload; sustained arbitrary mutations can exhaust relocation capacity. Reclamation of old relocated extents is not implemented in this version.

## Files

- [hybrid_v12.c](original/hybrid_v12.c)
- [v12_371b_results.txt](original/v12_371b_results.txt)
- [v12_README.md](original/v12_README.md)
- [v12_matched.txt](original/v12_matched.txt)
- [v12_point.h](original/v12_point.h)
- [v9_cache.h](original/v9_cache.h)
