# V17 — compressed persistent helper integration

V15's 373,000,503,296-bit local benchmark remains the capacity record. V17 does not establish a new full-scale record. All V17 experiments ran in a single authorized local cgroup, with 4 GiB limit. No remote system has been provisioned or tested.

## Build and run
Requires Linux x86-64 AVX-512/BMI2, gcc, Python 3, NumPy for benchmark only, SQLite (Python stdlib). Native codec is reused from `hybrid_v16.c` (16 KiB block build), retaining constant, mask/literal, entropy and raw modes. The original C allocator is not integrated; a separate SQLite transaction/index layer wraps the native codec.

```sh
gcc -O3 -march=native -pthread -fPIC -shared -DBLOCK_SHIFT=14 -Dmain=benchmark_main hybrid_v16.c -o v17_codec.so
python v17_benchmark.py --mode raw --helpers 2
V17_SQL_PAGE=2048 python v17_benchmark.py --mode compressed --helpers 2 --cache 4
V17_SQL_PAGE=2048 python v17_benchmark.py --mode compressed --helpers 4 --cache 2
python v17_benchmark.py --mode compressed --helpers 2 --kind random
python v17_controller.py
```

`v17_matched.jsonl` contains raw/compressed matched two-helper runs, plus an earlier four-helper trial whose first boundary probes differed; use `v17_four_optimized.jsonl` and `v17_page_sweep.jsonl` for consistent indices. Each main test uses 32 MiB logical data, 100k batched reads, 100k timed flips including sync, 1k extra flips, and full byte comparison after reopening. Original distribution is V16 splitmix-based data; random is unrestricted splitmix output. Same-reference SHA256 across raw and compressed original runs with the same indices. `v17_mixed_results.json` verifies mixed raw/compressed helpers, uneven shard sizes and budget shrink/grow. All timings single trials, cached small datasets, not cold or full-scale I/O benchmarks.

## Cache and durability
The decoded cache evicts dirty pages to compressed SQLite records and commits on SYNC/RESIZE/QUIT. The local controller uses one shared cgroup budget, not a sum of helper budgets; resize shrinks before grows. It measures payload bytes, not total RSS or OS page cache; adjusts at explicit checkpoints, not continuously. This is a persistent disk-backed cache, not an exclusive RAM/disk capacity tier. Unsynchronized writes are not promised durable. SQLite atomicity applies per shard only. No cross-shard transaction, crash-injection testing, authenticated networking, or concurrent clients on one protocol stream. Native codec assumes valid trusted records, not hardened against corrupt/untrusted input. Local helper resource discovery uses cgroup and statvfs, remote resource identity must be explicitly provisioned and assigned. Do not expose this protocol on an unauthenticated socket.

## Next
Keep V15/V16 bulk engine as primary local high-capacity implementation. Implement a persistent packed-extent native backend, then compare with SQLite wrapper and raw backend on larger-than-RAM datasets. Use authorized independent storage for 400B; 30B raw bits need 3.75 GB payload, plus overhead and safety margin. No extra local allocation has been obtained. Data files from benchmark runs are released; only source and logs preserved.
