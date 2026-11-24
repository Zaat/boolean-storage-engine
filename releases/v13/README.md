# V13 — archived release

Shared resources, extent reuse and reader scaling; 372B verification.

Original files are preserved unchanged in `original/`; C/C++ readability copies are in `formatted/`. Python is preserved without reformatting. The historical raw logs are authoritative, not newly executed results.

## Original release notes

[Original notes](original/v13_README.md)

# V13 compressed Boolean storage benchmark

Build on Linux x86-64 with GCC, AVX-512/BMI2 and native Linux AIO:

```sh
gcc -O3 -march=native -pthread -DBLOCK_SHIFT=16 -DTESTREADS=6000 -DTESTWRITES=1000 hybrid_v13.c -o v13
V9_ENTROPY=1 V9_AIO=1 V9_Q=2 V11_POINT=1 V11_FAST=1 V12_WRITERS=4 V12_MAX_READERS=32 V12_FULL_POST=1 V13_CACHE=2 ./v13 8589934592 128 4 128 /path/to/new/scratch.bin
```

V13 inherits V12's actual stored compressed data, exact indexed read and physically modified payload; no generated reads, implicit inversion or lazy write overlays. The deterministic generator initializes data and supplies the verification reference. All paths remain ephemeral benchmarks, not crash-durable databases. The scratch filename must not exist, and the file is unlinked immediately on opening; closing the process releases it.

Changes:
- `V13_CACHE=2`: per-thread 16-slot compressed read cache with two-access admission using a 1024-entry recent-key filter. `=1` admits every block; `=0` disables cache. Only read phases use it; no concurrent read/write coherence is claimed. RAM-backed blocks bypass the cache. At most ~1 MiB per reader with 64 KiB logical blocks.
- `V13_HOT=1`: 80% hotspot requests distributed across 16 disk blocks; remaining requests uniform. Without it, requests are uniform. Exact same seeds across comparable trials.
- Aligned relocated extents are recycled using size buckets, splitting oversized free extents; original packed slots can be reused by their own blocks on shrink. No coalescing or disk hole punching; cumulative reclaimed bytes count reusable extents, not bytes returned to the OS. The original packed layout is not compacted.
- `V13_REUSE_TEST=1`: repeated pairs of flips in initially uniform words of 16 disk blocks (one writer for the supplied benchmark). Forces decode/recompression on both flips to exercise return to the original slot. Do not use if fewer than 16 disk blocks.
- `V13_VERIFY_WORKERS`: parallel full post-write verification (default bulk worker count).
- `V12_MAX_READERS=32`: sweeps 4,8,16,32 readers, plus one separate single-reader run.

Matched hotspot commands are the command above with `V12_WRITERS=1 V13_HOT=1 V13_REUSE_TEST=1`, and `V13_CACHE=0` or `2`. Logs record one trial each, including full verification. Point update timing includes final fdatasync, not durability per update. System-call bytes are not physical device counters. `point_index_bytes` is the inherited V12 counter and omits the new 4-byte-per-block relocation-capacity array. No full-capacity result should be claimed unless its log shows `exit=0` and zero errors. The 400B target is contingent on available backing storage and compressibility. The current host limit is 4 GiB RAM, ~32 GB free disk (decimal), and four CPU equivalents. Fully arbitrary 400B Boolean values need up to 50 GB; our synthetic distribution's statistical payload is ~38.09 GB at 400B, plus metadata and relocation headroom.

Successful full-capacity command: same as initial command, with `372000000000 4480 4 128` as numeric arguments. Logs in the archive are verbatim. 

## Files

- [hybrid_v13.c](original/hybrid_v13.c)
- [v12_371b_results.txt](original/v12_371b_results.txt)
- [v13_372b_results.txt](original/v13_372b_results.txt)
- [v13_README.md](original/v13_README.md)
- [v13_hot_0.txt](original/v13_hot_0.txt)
- [v13_hot_2.txt](original/v13_hot_2.txt)
- [v13_point.h](original/v13_point.h)
- [v13_uniform.txt](original/v13_uniform.txt)
- [v9_cache.h](original/v9_cache.h)
