# V28 — Resource-aware capacity planning

V28 adds opt-in `auto auto` startup sizing and phase-boundary I/O queue selection to the V27 packed RAM engine. The on-disk format and deterministic physical workload are unchanged. The default bulk scheduler is still V25. No lazy inversion or generator substitution.

## Implementation and limits

- Samples 2,048 actual compressed blocks (32 MiB logical), adds a 0.0005 fractional compression-size margin, estimates disk and RAM index costs separately, and rounds allocation down to MiB. Reads `statvfs` and finite cgroup memory headroom; fails closed when those inputs are unavailable or inadequate. The estimator is workload-specific, not a bound on arbitrary incompressible data.
- Default disk reserve is 64 MiB, RAM reserve 128 MiB. These are estimates for this workload, not a guarantee against external competing allocations. `V28_RAM_RESERVE_MIB`, `V28_DISK_RESERVE_MIB`, `V28_DISK_CAP_MIB`, and `V28_RAM_CAP_MIB` are configurable; minimum reserves are 64 and 32 MiB respectively. `V28_PLAN_ONLY=1` prints the plan without creating storage. Explicit numeric sizes retain manual behavior.
- Random-read queue depths 16/32/64/128 are selected from observed cgroup headroom at phase boundaries, and random-write workers are reduced for low headroom. This is not a continuously adaptive scheduler or automatic hot/cold migration. No standalone cold-write performance improvement claimed.
- Full verification uses the existing actual decode-and-compare path after disk reopen. RAM-exclusive storage is volatile; clean-close persistence is not crash atomicity.

## Reproduce

Linux x86-64, GCC, AVX-512/BMI2/VPOPCNTDQ, OpenMP and Linux AIO. Use fresh disposable paths only. Near-capacity runs deliberately consume most of the sandbox and should never be run on shared or production storage.

```sh
gcc -O3 -march=native -pthread -fopenmp v28_hybrid.c -o /tmp/v28hybrid
gcc -O3 -march=native -pthread -fopenmp v28_budget_test.c -o /tmp/v28budget
/tmp/v28budget
V28_PLAN_ONLY=1 /tmp/v28hybrid auto auto /tmp/fresh.bin
V28_DISK_CAP_MIB=16 V28_RAM_CAP_MIB=4 V26_COMPARE=1 /tmp/v28hybrid auto auto /tmp/fresh-smoke.bin
# Only in a disposable constrained benchmark environment:
MALLOC_ARENA_MAX=2 V25_CHUNK_MIB=2 /tmp/v28hybrid auto auto /tmp/fresh-full.bin
```

The initial near-capacity attempt (371,162,349,568 bits) was interrupted by the execution tool timeout after random updates; it is not a completed capacity result. The retry was separately planned against higher observed memory use. Source changes after starting the retry only extracted the unchanged queue thresholds into a pure helper and added a main guard for unit tests; final smoke exercises the packaged code. Raw logs retained. V24's 373,024,620,544-bit capacity record remains unchanged.

## Verified results

Retry: 370,331,877,376 physically stored bits (39,850 MiB logical disk + 4,297 MiB logical RAM). Actual disk allocation 31,912,497,152 bytes; RAM compressed payload 3,438,807,656 bytes; combined index 22,603,264 bytes. 48,000 verified sampled reads (32,818 and 67,311/s), 4,000 physical random flips (3,236/s), full post-update scan 27.79 s, physical SIMD inversion 31.79 s (11.650 logical Gbit/s, 31,889,521,192 disk bytes submitted), full post-inversion reopen/scan 26.96 s. Both scans: zero errors, 4,000 flips consumed. Peak RSS 3,428,104 KiB, no additional cgroup OOM events during the run. Exit 0, scratch backing removed. No new all-time capacity or bulk-speed record. Single retry, not a matched performance comparison.

Final source: 490 budget combinations + 3 boundary and 5 queue cases, 320 codec round trips, 5,120 arena checks, two 167,772,160-bit smoke runs with both alternative bulk paths and full reopen readback; all passed. The preliminary smoke log predates the pure queue helper extraction. The retry and interrupted attempt remain archived. No personal computer used.
