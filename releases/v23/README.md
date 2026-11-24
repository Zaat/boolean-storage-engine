# V23 — archived release

Native unified volatile RAM and disk; 369.37B verified.

Original files are preserved unchanged in `original/`; C/C++ readability copies are in `formatted/`. Python is preserved without reformatting. The historical raw logs are authoritative, not newly executed results.

## Original release notes

[Original notes](original/v23_README.md)

# V23 — unified native disk and exclusive compressed RAM shards

V23 integrates the V22 packed disk backend and the V19 native codec/cache into a single-process benchmark address space. Disk offsets cover the first logical shard; RAM offsets cover the second. RAM pages are authoritative and volatile, not disk copies. The disk shard is synchronized and reopened before full post-update verification; the RAM shard stays in memory. This is not a fully persistent hybrid store, a public ordered batch API, a crash-atomic transaction system, or an automatic migration controller. Writes use V22 bounded parallel blocking I/O, not continuous async writes. Reference generator is used only for initialization and validation. No lazy inversion.

## Results
- Smoke: 128 MiB disk + 64 MiB RAM logical; 1,610,612,736 bits; 48,000 sampled reads and 4,000 flips; full verification zero errors.
- Large: 39,680 MiB disk + 4,352 MiB RAM logical = 43 GiB = 369,367,187,456 bits. Disk init 23.536758 s, RAM init 1.297868 s. Two 24,000-point uniform batches 29,953.16 and 67,455.66 reads/s; aggregate 41,485/s. 4,000 flips including boundary and duplicate cases, 3,757.10 flips/s including disk sync. Complete post-update verification 24.679354 s, zero errors; all 4,000 flips consumed. Peak RSS 3,560,988 KiB. Final disk allocation 31,796,576,256 bytes; compressed RAM payload 3,482,804,000 bytes (excludes allocator and guard overhead). Disk+RAM payload accounting = 32.8565 GiB. Run succeeded; backing file deleted by wrapper after run. Prior original engine 373B record remains higher. Timings are single-session results and variable.
- Compact index prototype: round-trip all 16,384 index entries of a real 256 MiB logical file, zero errors. 16-byte -> 8-byte entry using 32-bit 8-byte offset units and 16-bit encoded size. 32 GiB offset range; use wider representation for larger stores. Not integrated into V23 storage format. Estimated 19.375 MiB savings in V23 disk index at 38.75 GiB logical.

## Build and reproduce
Linux with GCC, OpenMP, AVX-512/BMI2 and direct I/O/AIO. Choose a new disposable file and adequate physical resources. The large test leaves only about 220 MiB disk headroom and was close to the memory limit; prefer the smoke test first. Program does not delete the backing file. RAM portion is lost on exit.
```
gcc -O3 -march=native -pthread -fopenmp v23_hybrid.c -o v23_hybrid
./v23_hybrid 128 64 /path/to/new-smoke-file
./v23_hybrid 39680 4352 /path/to/new-large-file
# optional compact-index check on a valid V22/V23 disk file
gcc -O3 v23_index_test.c -o v23_index_test
./v23_index_test /path/to/new-smoke-file
```

## Files

- [hybrid_v18.c](original/hybrid_v18.c)
- [v18_point.h](original/v18_point.h)
- [v19_native.c](original/v19_native.c)
- [v20_large.c](original/v20_large.c)
- [v23_README.md](original/v23_README.md)
- [v23_hybrid.c](original/v23_hybrid.c)
- [v23_index_results.txt](original/v23_index_results.txt)
- [v23_index_test.c](original/v23_index_test.c)
- [v23_large_results.txt](original/v23_large_results.txt)
- [v23_smoke.txt](original/v23_smoke.txt)
- [v23_v22_core.h](original/v23_v22_core.h)
- [v9_cache.h](original/v9_cache.h)
