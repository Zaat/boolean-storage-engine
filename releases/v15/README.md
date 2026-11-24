# V15 — archived release

Memory-aware buffers and original-slot reclamation; 373,000,503,296 bits verified.

Original files are preserved unchanged in `original/`; C/C++ readability copies are in `formatted/`. Python is preserved without reformatting. The historical raw logs are authoritative, not newly executed results.

## Original release notes

[Original notes](original/v15_README.md)

# V15 compressed Boolean storage engine

Build: `gcc -O3 -march=native -pthread -DBLOCK_SHIFT=16 -DTESTREADS=6000 -DTESTWRITES=1000 hybrid_v15.c -o v15`

Full-scale run (Linux x86-64 with AVX-512/BMI2):

```sh
export V9_ENTROPY=1 V9_AIO=1 V9_Q=1 V11_POINT=1 V11_FAST=1 V12_WRITERS=4 V12_MAX_READERS=64 V12_FULL_POST=1 V13_CACHE=3 V14_BATCH=1 V15_RECLAIM=1 MALLOC_ARENA_MAX=2
./v15 373000000000 4592 4 128 /mnt/data/v15scratch
```

The scratch path must not exist; the backing file is unlinked after creation and released at exit. Benchmark uses the unchanged deterministic V9 distribution for initialization and verification only. All data explicitly represented; no lazy inversion. Arbitrary distributions supported by codec fallback, but cannot be promised to fit at this capacity. Random writes grouped and final fdatasync included; not per-operation durable. Concurrent mixed read/write coherence and crash recovery remain unimplemented. The I/O byte counters are system-call bytes, not actual device writes.

V15 sizes AIO, bulk verification and post-verification buffers to the actual largest disk extent, skips unused decoded buffers in fast readers, uses 32-bit post-verification update indexes, and optionally reclaims full aligned sectors of original disk slots when a block is relocated. Retired originals are never reused as the block's original location. The boundary sectors of each original slot remain reserved to avoid interfering with adjacent live blocks. Allocator free extents are reused only when large enough; full fragmentation stress testing is still pending. `V15_RECLAIM` enables original-slot retirement. No live shared write-back cache is implemented. The budget estimator is separate and advisory, not an automatic runtime memory controller.

Environment: writable overlay had 32,028,053,504 bytes available at initial audit, cgroup hard RAM limit 4,294,967,296 bytes, no swap, CPU quota 4 cores. Underlying installed libraries mostly reside in read-only lower layer. Removed 28 explicitly identified generated benchmark executables from /tmp, releasing 1,241,088 allocated bytes; retained all source/logs; no system services or packages removed. `/dev/shm` shares RAM; no independent backing. Current resource availability can change. Budget reports were generated after benchmark release. `v15_budget.py` uses measured ratio and conservative margins; actual successful run was close to the limit and does not satisfy the default conservative margin.

Results: `v15_373b_results.txt` is the full run, both full readbacks zero errors plus 36,000 random read checks and 1,000 random updates. `v15_smoke.txt` and `v15_reuse.txt` are the smaller tests. No benchmark backing file retained. V14 throughput remains faster; V15 reached new capacity with reduced queue depth. Cross-session timing is variable. Previous source remains preserved separately.

## Files

- [hybrid_v15.c](original/hybrid_v15.c)
- [v15_373b_results.txt](original/v15_373b_results.txt)
- [v15_README.md](original/v15_README.md)
- [v15_budget.py](original/v15_budget.py)
- [v15_budget_373b.txt](original/v15_budget_373b.txt)
- [v15_budget_400b.txt](original/v15_budget_400b.txt)
- [v15_point.h](original/v15_point.h)
- [v15_reuse.txt](original/v15_reuse.txt)
- [v15_smoke.txt](original/v15_smoke.txt)
- [v9_cache.h](original/v9_cache.h)
