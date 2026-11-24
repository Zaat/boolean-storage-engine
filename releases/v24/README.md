# V24 — archived release

Compact index; 373,024,620,544 bits verified, all-time capacity record.

Original files are preserved unchanged in `original/`; C/C++ readability copies are in `formatted/`. Python is preserved without reformatting. The historical raw logs are authoritative, not newly executed results.

## Original release notes

[Original notes](original/v24_README.md)

# V24 — compact native hybrid storage

V24 uses an eight-byte GCC/x86-64 little-endian extent record (48-bit byte offset, 16-bit encoded length; alignment capacity derived from length). The on-disk magic changes; V22/V23 files are not directly compatible. The current compact sort key limits the implementation to fewer than 2^24 pages (256 GiB logical at 16 KiB/page) and physical offsets below 8 TiB. The code is an experimental single-owner storage benchmark, not a hardened or crash-atomic database. RAM-backed pages are authoritative and volatile. No lazy inversion or generated-data substitution: the reference generator is used only to initialize and independently verify stored data.

Changes: compact index integrated into stream initialization, reads, writes and reopen; disk-only pointer table omitted; RAM page guards removed (decoding uses padded scratch buffers, point reads use bounded encoded access); sorted layouts need no sort array, nonmonotonic layouts use eight-byte sort keys; buffered writes avoid direct-I/O scratch allocations. Optional two-bank write pipeline overlaps next-batch read/encode with prior-batch exact-byte writes and waits before reusing extents. It is not a continuous kernel AIO write queue and is disabled by default.

Results:
- Smoke 128+64 MiB logical: 1.61B bits, 48,000 reads, 4,000 flips, full verification zero errors. First full attempt failed with invalid extent after reads due to narrow GCC bitfield shift; retained log. Fixed by converting offset to uint64_t before shifting; 512+64 MiB regression test and wide-offset unit test pass.
- Full: 39,900+4,568 MiB logical = 373,024,620,544 bits; disk 31,952,535,552 bytes final allocation; RAM compressed payload 3,655,702,624 bytes; combined payload/accounting 33.16 GiB (excludes RAM allocator overhead); index 25,106,432 bytes (23.94 MiB, disk and RAM combined). 48,000 reads (36,445.95 and 58,288.80/s; aggregate ~44,849/s), 4,000 flips incl. duplicate and boundary tests (4,379.79/s), disk synchronized and reopened, every word checked including RAM. Full verification 25.921661 s, zero errors, 4,000 flips consumed, peak RSS 3,642,136 KiB. Memory cgroup was extremely close to the 4 GiB limit. Single successful full run; cross-session timings vary. Backing file removed.
- Matched optional write pipeline: 1024+64 MiB logical, two trials each. Mean disk flips/sec baseline 13,858.84 vs pipeline 12,844.30; identical submitted read/write traffic, four complete verification passes zero errors. Pipeline not recommended by default. Extra buffers and thread scheduling did not improve this workload.
- Capacity target 400B still constrained by storage; at 48.75 encoded bits per 64-bit word, 400B needs at least 38.0859375 decimal GB for benchmark payload before metadata and runtime headroom; arbitrary incompressible data needs 50 GB.

## Build
Linux GCC, OpenMP, AVX-512/BMI2, Linux AIO and direct I/O. Run smoke first with a fresh disposable path. Program doesn't delete files; remove them after use. Full test nearly exhausts disk and cgroup memory; do not run it without enough resources. `v24_full_hybrid.c` reproduces the pre-pipeline full build; `v24_hybrid.c` is the optional-pipeline build.

```sh
gcc -O3 -march=native -pthread -fopenmp v24_full_hybrid.c -o v24full
./v24full 128 64 /path/to/new-smoke-file
./v24full 39900 4568 /path/to/new-full-file
gcc -O3 -march=native -pthread -fopenmp v24_hybrid.c -o v24pipe
V24_PIPELINE=1 ./v24pipe 1024 64 /path/to/new-pipe-file
gcc -O3 v24_width_test.c -o widthtest && ./widthtest
```

Next: budget-aware buffer selection, direct native bulk inversion, automatic tier placement and sustained cold write acceleration; preserve fixed distribution and complete verification. Continuous kernel asynchronous writes and automatic tier placement remain pending.

## Files

- [hybrid_v18.c](original/hybrid_v18.c)
- [v18_point.h](original/v18_point.h)
- [v24_README.md](original/v24_README.md)
- [v24_core.h](original/v24_core.h)
- [v24_core_full.h](original/v24_core_full.h)
- [v24_first_attempt.txt](original/v24_first_attempt.txt)
- [v24_full.txt](original/v24_full.txt)
- [v24_full_hybrid.c](original/v24_full_hybrid.c)
- [v24_hybrid.c](original/v24_hybrid.c)
- [v24_large.h](original/v24_large.h)
- [v24_medium.txt](original/v24_medium.txt)
- [v24_native.h](original/v24_native.h)
- [v24_pipeline.txt](original/v24_pipeline.txt)
- [v24_smoke.txt](original/v24_smoke.txt)
- [v24_width_results.txt](original/v24_width_results.txt)
- [v24_width_test.c](original/v24_width_test.c)
- [v9_cache.h](original/v9_cache.h)
