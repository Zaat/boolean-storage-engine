# V14 — archived release

Shared caching and grouped writes; 372B verification; interrupted 373B attempt retained.

Original files are preserved unchanged in `original/`; C/C++ readability copies are in `formatted/`. Python is preserved without reformatting. The historical raw logs are authoritative, not newly executed results.

## Original release notes

[Original notes](original/v14_README.md)

# V14 compressed Boolean engine benchmark

Build on Linux x86-64, GCC with AVX-512 and BMI2. V13 retained separately. All data stored explicitly in RAM/disk in a lossless representation. The deterministic generator is used only to initialize and verify. No lazy inversion or pending write overlay survives the timed final fdatasync.

```sh
gcc -O3 -march=native -pthread -DBLOCK_SHIFT=16 -DTESTREADS=6000 -DTESTWRITES=4000 hybrid_v14.c -o v14
export V9_ENTROPY=1 V9_AIO=1 V9_Q=2 V11_POINT=1 V11_FAST=1 V12_WRITERS=4 V12_MAX_READERS=64 V12_FULL_POST=1
V13_HOT=1 V14_HOTWRITE=1 V13_CACHE=2 ./v14 8589934592 128 4 128 /tmp/v14scratch
V13_HOT=1 V14_HOTWRITE=1 V13_CACHE=3 V14_BATCH=1 ./v14 8589934592 128 4 128 /tmp/v14scratch
```

- V13_CACHE=3: shared 64-slot direct-mapped compressed read cache with two-hit admission, per-slot locks, cold-start reset for each reader sweep. ~4 MiB shared instead of ~1 MiB per reader. Only the read phase uses it; concurrent read/write coherence is not implemented.
- V14_BATCH: sort submitted XOR bit updates by block, perform direct changes in encoded data where possible, coalesce adjacent dirty sectors, or decode the partly modified payload and apply remaining flips then re-encode once. This is deferred batch execution, not individually synchronous writes; final fdatasync included in throughput. Multiple flips commute. Group locks protect packed neighboring disk sectors. Batch timing includes sorting.
- V14_HOTWRITE: 80% of requests targeted at 64 disk blocks, remaining uniform. V13_HOT controls reads separately (80% in 16 blocks). Leave both unset for uniform tests.
- Coalescing allocator: address-sorted free list with best-fit splitting, merging adjacent reusable relocated extents. Unit test checks bridge coalescence and reallocation without growing file; not a full fragmentation stress test. Original packed slots remain unreclaimed across blocks; file size does not shrink. Linear free-list scans could degrade for heavily fragmented workloads.
- The scratch filename must not already exist; the engine unlinks its own file immediately on creation. All benchmarks are ephemeral. No crash-recovery or durability-per-update guarantee. Direct I/O system-call byte counters are not physical device counters. The cache and batch paths are separately switchable; logs compare both enabled versus private caches and individual writes.
- Existing benchmark distribution: ~25% uniform 64-bit words, the remaining words drawn from three allowed low-bit symbols. Arbitrarily distributed data is supported via fallback but cannot be promised to fit at this scale. 400B entries require ~38.09 GB compressed payload for this distribution, and up to 50 GB if incompressible, excluding metadata. The available disk and RAM in this session remain limited to ~32.0 GB and 4 GiB respectively.

Full-scale attempt: rebuild with `-DTESTWRITES=1000`, keep common exports above, unset `V13_HOT` and `V14_HOTWRITE`, then `V13_CACHE=3 V14_BATCH=1 ./v14 373000000000 4608 4 64 /tmp/v14scratch`. Inspect `v14_373b_results.txt` for actual status, including exit code and error count.

Results: 373B attempt initialized but was killed (exit 137; cgroup OOM counters increased). Full 372B retry succeeded with `372000000000 4480 4 128`, all other full-run flags identical. 36,000 read checks, 1,000 uniform flips and complete post-update readback, zero errors. Full run peak 39,494 reads/s (64 readers); 2,651 batched uniform flips/s; 20.709 Gbit/s logical bulk inversion. The 4,000-update hotspot experiment showed 8,933 flips/s versus 1,443 individually, and shared cache peak 164,555 reads/s versus private peak 56,871. These are one trial per configuration, and timing varies across runs. Both completed matched runs had identical physical allocation and zero verification errors. The initial full 373B failure is preserved, not counted as a record.

## Files

- [hybrid_v14.c](original/hybrid_v14.c)
- [v14_372b_results.txt](original/v14_372b_results.txt)
- [v14_373b_results.txt](original/v14_373b_results.txt)
- [v14_README.md](original/v14_README.md)
- [v14_allocator_results.txt](original/v14_allocator_results.txt)
- [v14_allocator_test.c](original/v14_allocator_test.c)
- [v14_matched.txt](original/v14_matched.txt)
- [v14_point.h](original/v14_point.h)
- [v9_cache.h](original/v9_cache.h)
