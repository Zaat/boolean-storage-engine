# V25 — archived release

Native SIMD physical bulk inversion; V24 capacity remains the record.

Original files are preserved unchanged in `original/`; C/C++ readability copies are in `formatted/`. Python is preserved without reformatting. The historical raw logs are authoritative, not newly executed results.

## Original release notes

[Original notes](original/v25_README.md)

# V25 – native packed bulk physical inversion
V24 remains the maximum verified capacity: 373,024,620,544 Booleans, 24,117,248 above V15. V25 adds a physical in-place SIMD inversion operation on the native hybrid format; it handles relocated extents by sorting physical addresses and grouping exactly adjacent live extents. No generated-state substitution or lazy inversion. It assumes exclusive access and clean synchronization, not crash atomicity. The optional comparison path decodes, inverts, and re-encodes fixed-length pages as a benchmark, not a general variable-length rewrite operation.

The buffer selector samples the cgroup limit/current usage before allocating per-worker windows. It is a conservative initial buffer selection, not a guarantee against total memory pressure or an automatically reconfigurable controller. Dirty-window waves synchronize before advising the kernel to drop cached pages. The implementation has not been tested at the 373B limit. The historical 20.709 Gbit/s bulk record belongs to the older hybrid engine.

Results: 512+64 MiB logical, recode 4.737 vs SIMD 6.276 Gbit/s; 2048+64 MiB, 5.112 vs 7.266 Gbit/s, same disk bytes written in each comparison. Each run: 48,000 read checks, 4,000 random flips (including duplicates/boundaries), full verification after random flips and after each inversion, zero errors. Recode first then SIMD; one trial per size, different window sizes. A 6144+128 MiB attempt verified the random changes and recode inversion (5.811 Gbit/s), but the execution tool timed out during SIMD; no SIMD result is claimed. All benchmark backing files were released. See raw logs. Codec test exercises all four modes and verifies 320 inversion/decode passes.

## Build and run
Linux x86-64 with AVX-512/BMI2, GCC, OpenMP and Linux AIO. Use fresh disposable paths with sufficient resources. The program leaves backing files in place; remove them manually after the test. The RAM-backed tier is volatile. `V25_COMPARE=1` runs both methods, otherwise only direct SIMD. `V25_CHUNK_MIB` sets requested per-worker window (default 1 MiB); actual window may be reduced by sampled headroom.

```
gcc -O3 -march=native -pthread -fopenmp v25_hybrid.c -o v25hybrid
V25_COMPARE=1 ./v25hybrid 512 64 /path/to/fresh-file
V25_COMPARE=1 V25_CHUNK_MIB=4 ./v25hybrid 2048 64 /path/to/another-fresh-file
gcc -O3 -march=native -pthread -fopenmp v25_codec_test.c -o v25codec && ./v25codec
```

Next: minimize sync and read/write overhead using aligned, disjoint physical windows and queued direct I/O, and validate memory budget under full-capacity pressure. 400B capacity still requires additional backing or a genuinely better encoding for the unchanged data distribution.

## Files

- [hybrid_v18.c](original/hybrid_v18.c)
- [v15_373b_results.txt](original/v15_373b_results.txt)
- [v18_point.h](original/v18_point.h)
- [v24_core_full.h](original/v24_core_full.h)
- [v24_full.txt](original/v24_full.txt)
- [v24_large.h](original/v24_large.h)
- [v24_native.h](original/v24_native.h)
- [v25_README.md](original/v25_README.md)
- [v25_bulk.h](original/v25_bulk.h)
- [v25_codec_results.txt](original/v25_codec_results.txt)
- [v25_codec_test.c](original/v25_codec_test.c)
- [v25_hybrid.c](original/v25_hybrid.c)
- [v25_large.txt](original/v25_large.txt)
- [v25_medium.txt](original/v25_medium.txt)
- [v25_smoke.txt](original/v25_smoke.txt)
- [v9_cache.h](original/v9_cache.h)
