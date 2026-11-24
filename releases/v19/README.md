# V19 — archived release

Native packed backend, direct write-back and exclusive tier migration prototype.

Original files are preserved unchanged in `original/`; C/C++ readability copies are in `formatted/`. Python is preserved without reformatting. The historical raw logs are authoritative, not newly executed results.

## Original release notes

[Original notes](original/v19_README.md)

# V19 native packed storage prototype

V15's verified 373,000,503,296-bit capacity remains unchanged. No V19 full-capacity run. The conservative V15 budget estimator still predicts about 372.14B for this environment and the unchanged synthetic distribution; 400B does not fit under its configured safety margins. No generated-data or lazy inversion shortcuts. V19 tests use physically backed data, then remove temporary files.

## Native backend
`v19_native.c` includes V18 native codec and compressed bit indexing at 16 KiB logical block size. Native persistent 16-byte extent records, reusable holes, sorted-layout compaction, native grouped read/flip operations, bounded direct-mapped compressed write-back cache, direct encoded-bit updates with fallback to decode/recompress. Partial dirty ranges are written using buffered pwrite; byte counts are submitted write traffic, NOT measured physical device traffic. `v19_helper.py` exposes the same helper protocol via ctypes. One owner/thread per store, no network listener. Multiple helpers may run independently. `v19_tier()` moves a specified prefix of pages into exclusive compressed RAM, reclaims disk by in-place compaction, and can move them back. It is a checkpoint-controlled operation, not automatic live memory pressure adaptation. The caller must provision sufficient RAM/disk headroom; tiering is volatile until sync, and sync migrates all RAM pages back to disk. Total capacity beyond disk alone cannot be fully checkpointed without more backing. No transactional crash recovery, checksums of stored index, or robust untrusted-file validation; use SQLite when crash durability is required. In-place compaction and writes are not crash atomic. Free-list scans and layout sorting may become expensive on very large stores; full-scale performance untested. Dynamic I/O queue resizing and cold random access improvements remain pending.

## Build and reproduce
Requires Python 3, NumPy, GCC and Linux x86-64 with AVX-512/BMI2 as supported by the original codec.
```
gcc -O3 -march=native -pthread -fPIC -shared -DBLOCK_SHIFT=14 -Dmain=benchmark_main hybrid_v16.c -o v17_codec.so
gcc -O3 -march=native -pthread -fPIC -shared v19_native.c -o v19_native.so
python v19_benchmark.py --mode packed --helpers 2
python v19_benchmark.py --mode native --helpers 2
python v19_benchmark.py --mode native --kind random --helpers 2
python v19_sparse_test.py
python v19_tier_test.py
python v15_budget.py 400000000000
```

`v19_matched.jsonl`: two alternating trials per backend with 32 MiB total logical dataset, same workload, 100k reads and 101k flips per run, same hash, timed write includes sync. V19 direct cache and native operations tested together, so individual attribution is not possible. `v19_random.jsonl`: one random-data trial. `v19_final_smoke.jsonl`: final aligned cache build smoke test. `v19_sparse_results.jsonl`: two matched trials each, 16 MiB logical payload, 3000 individual flips, final fsync and full reopen comparison. `v19_tier_results.jsonl`: 64 MiB dataset, 4 migrations, 12k sampled reads and flips per step, complete comparisons before/after changes, final reopen. Disk and RAM figures are actual file allocation and compressed RAM payload, excluding process overhead and OS page cache. All tests passed; buffered/cache-resident performance is not full-capacity throughput.

## Files

- [hybrid_v16.c](original/hybrid_v16.c)
- [hybrid_v18.c](original/hybrid_v18.c)
- [v15_budget.py](original/v15_budget.py)
- [v15_point.h](original/v15_point.h)
- [v16_shards.py](original/v16_shards.py)
- [v17_compressed.py](original/v17_compressed.py)
- [v18_packed.py](original/v18_packed.py)
- [v18_point.h](original/v18_point.h)
- [v19_README.md](original/v19_README.md)
- [v19_benchmark.py](original/v19_benchmark.py)
- [v19_budget.txt](original/v19_budget.txt)
- [v19_final_smoke.jsonl](original/v19_final_smoke.jsonl)
- [v19_helper.py](original/v19_helper.py)
- [v19_matched.jsonl](original/v19_matched.jsonl)
- [v19_native.c](original/v19_native.c)
- [v19_random.jsonl](original/v19_random.jsonl)
- [v19_smoke.jsonl](original/v19_smoke.jsonl)
- [v19_sparse_results.jsonl](original/v19_sparse_results.jsonl)
- [v19_sparse_test.py](original/v19_sparse_test.py)
- [v19_tier_results.jsonl](original/v19_tier_results.jsonl)
- [v19_tier_test.py](original/v19_tier_test.py)
- [v9_cache.h](original/v9_cache.h)
