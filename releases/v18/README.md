# V18 — archived release

SIMD indexing and packed helper storage.

Original files are preserved unchanged in `original/`; C/C++ readability copies are in `formatted/`. Python is preserved without reformatting. The historical raw logs are authoritative, not newly executed results.

## Original release notes

[Original notes](original/v18_README.md)

# V18 storage engine iteration

No new full-capacity record. V15's 373,000,503,296 Boolean record remains the largest verified. V18 uses the same physical codec, unchanged data generator for matched tests, no lazy inversion. Current conservative budget estimator predicts 372.14B with its configured margins; 400B is not feasible in this allocation. The local test files were removed after verification.

## Native core
`hybrid_v18.c` extends V16 with `v18_point.h` vectorized tag/mask rank using AVX-512 VPOPCNTDQ when available. Set `V18_SCALAR_RANK=1` to select scalar indexing. V16 phase-boundary memory budget remains unchanged. No live queue resizing or exclusive RAM/disk migration implemented.

```sh
gcc -O3 -march=native -pthread v18_rank_test.c -o rank_test
./rank_test
gcc -O3 -march=native -pthread -DBLOCK_SHIFT=16 -DTESTREADS=6000 -DTESTWRITES=1000 hybrid_v18.c -o v18
export V9_ENTROPY=1 V9_AIO=1 V9_Q=4 V11_POINT=1 V11_FAST=1 V12_WRITERS=4 V12_MAX_READERS=32 V12_FULL_POST=1 V13_CACHE=3 V14_BATCH=1 V15_RECLAIM=1 MALLOC_ARENA_MAX=2 V16_AUTO_Q=1 V16_BUFFER_CAP_MIB=128
./v18 4294967296 64 4 128 ./scratch
```

Rank test: six alternating runs, two million reads each, one compressed 64 KiB logical block, median of three each, verifies every lookup against original data. 4.29B native tests: two runs per variant, 30k reads and 1k writes per run, complete pre/post scans, no errors. Disk performance variable; no reliable cold-access acceleration. V18 SIMD rank microbenchmark exercises entropy mode 3; native tests also use this mode. Raw/mask fallback code retained but SIMD mask rank not separately stress-tested here.

## Persistent packed helper
`v18_packed.py` uses the existing C codec, Python allocator/control layer, packed 8-byte-aligned extents, 16-byte persistent index entries, best-fit free list, extent coalescing on sync and in-place compaction when holes exceed 10% (minimum 64 KiB). It does not integrate the original native C allocator. It retains existing binary protocol, resize and batched operations. Clean sync/reopen only: no journal, crash-atomic transactions or recovery guarantee; SQLite remains safer for transactional workloads. Single owner only; do not expose to untrusted data or network. Compaction moves data in place and can corrupt store if interrupted. Index/free-list Python objects and linear list operations may scale poorly; only small cache-resident helper workloads tested. No extra authorized remote storage provisioned. Compaction's temporary peak disk allocation can exceed logical data footprint.

```sh
gcc -O3 -march=native -pthread -fPIC -shared -DBLOCK_SHIFT=14 -Dmain=benchmark_main hybrid_v16.c -o v17_codec.so
V17_SQL_PAGE=2048 python v18_benchmark.py --mode packed --helpers 2
V17_SQL_PAGE=2048 python v18_benchmark.py --mode compressed --helpers 2
python v18_benchmark.py --mode packed --helpers 2 --kind random
python v18_compaction_test.py
```

`v18_packed_results.jsonl` initial no-compaction comparison; set V18_NO_COMPACT=1 to reproduce packed mode. `v18_compact_results.jsonl` two matched runs each, 32 MiB total logical payload, two helpers, 4 MiB decoded cache each, 100k reads/flips + 1k extra flips, sync and reopen full byte comparison. Same digest across original workload runs. `v18_compaction_stress.jsonl` alternating uniform/random distributions, full readback after each reopen. Timing includes sync for writes. Results are not full-scale or proof of superior durability. No storage artifact retained apart from source and logs.

## Files

- [hybrid_v16.c](original/hybrid_v16.c)
- [hybrid_v18.c](original/hybrid_v18.c)
- [v15_budget.py](original/v15_budget.py)
- [v15_point.h](original/v15_point.h)
- [v16_shards.py](original/v16_shards.py)
- [v17_compressed.py](original/v17_compressed.py)
- [v18_README.md](original/v18_README.md)
- [v18_benchmark.py](original/v18_benchmark.py)
- [v18_budget.txt](original/v18_budget.txt)
- [v18_compact_results.jsonl](original/v18_compact_results.jsonl)
- [v18_compaction_stress.jsonl](original/v18_compaction_stress.jsonl)
- [v18_compaction_test.py](original/v18_compaction_test.py)
- [v18_native_results.txt](original/v18_native_results.txt)
- [v18_packed.py](original/v18_packed.py)
- [v18_packed_results.jsonl](original/v18_packed_results.jsonl)
- [v18_point.h](original/v18_point.h)
- [v18_rank_results.txt](original/v18_rank_results.txt)
- [v18_rank_test.c](original/v18_rank_test.c)
- [v9_cache.h](original/v9_cache.h)
