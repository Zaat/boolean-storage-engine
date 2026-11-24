# V30 — Streaming index, compact ordering and new capacity record

**373,100,118,016 physically stored, individually mutable Booleans** verified before and after physical inversion: +75,497,472 over V24's previous all-time capacity record and +763,363,328 over V29's native full-inversion milestone. The underlying lossless codec and benchmark distribution are unchanged. No lazy inversion or generator substitution. This remains a volatile RAM + persistent disk research prototype, not crash-atomic storage.

## Changes

- `stream30` writes the original disk-format index in 128-entry batches, with 1 MiB payload buffering and 64 MiB dirty-wave synchronization; header written after payload/index construction. `V30_LEGACY_INIT=1` uses the original initializer. Failure before header completion is not a valid initialized store. At full scale the explicit staging drops from 33,088,640 to 3,180,672 bytes (~90.4%); this is workspace, not total resident memory. Disk format unchanged.
- With `V30_COMPACT_ORDER` the native extent layout, arena compaction and V25 bulk order use 32-bit page IDs and a context-aware comparator against full 48-bit offsets, instead of 64-bit packed sort keys. This halves the explicit temporary ordering arrays, not the persistent index. Earlier builds retain legacy packed ordering by default.
- Automatic mode samples the unchanged workload via V28 and determines disk size; after disk initialization and index opening it recalculates RAM size from actual cgroup headroom and disk compression ratio plus a conservative margin. `V30_FIXED_PLAN=1` retains the initial plan. The final record run uses the exact fixed sizes selected by the first automatic attempt.
- Full readback advises away the backing file's clean cache at the phase boundary and trims freed allocator staging before the bulk memory guard runs. This does not clear system caches or relax resource limits. Cache advice is advisory, and memory remains bounded by the cgroup.
- V25 bulk scheduling and buffered point writes remain defaults. V29 sparse and direct AIO remain optional; no new cold-write throughput record claimed.

## Correctness and matched initialization measurements

- Byte-for-byte equivalence of legacy and streaming disk initializers over 32 MiB logical data: 25,624,512 file bytes, 2,048 blocks, zero errors. Four separate 4 GiB logical initialization trials, two per path in legacy/stream/stream/legacy order: all output file SHA-256 hashes match. Mean process RSS and elapsed time below (initialization only; disk/cache timing varies).

| Initializer | Mean peak RSS (MiB) | Mean elapsed (s) |
| --- | ---: | ---: |
| Legacy | 14.79 | 6.570 |
| Streaming | 3.79 | 4.977 |

- 5 explicit full-width ordering cases (including 48-bit offsets and tie-breaking), 192 replan combinations, 2 boundary tests; zero errors. Existing 320 codec round trips, 5,120 arena checks, 498 budget/boundary/queue cases, four sparse sync/reopen transactions and both final smoke tests passed. No compiler formatter binary available; source follows existing project style.

## Full-scale validation

The first automatic attempt selected 39,890 MiB logical disk + 4,587 MiB logical RAM after the disk-side replan, totaling 373,100,118,016 bits. It passed all sampled reads/point modifications and the complete post-update scan, but the bulk headroom guard stopped safely because reclaimable disk cache remained charged to the cgroup. No new OOM event. `full_first.txt` preserves the failed inversion attempt; it is not counted as a full-inversion result.

After adding cache advice and allocator trimming at the verification phase boundary, the exact same size and distribution were tested again. `full.txt`: 48,000 sampled reads, 4,000 physical flips, 29.416426 s complete pre-inversion scan, 28.512642 s physical inversion (13.085 logical Gbit/s, 31,921,518,752 disk payload bytes submitted), 32.462272 s complete post-inversion scan after disk reopen. Both scans consumed all 4,000 flips and reported zero errors. Process exited 0; no additional OOM events or kills. Peak RSS 3,631,336 KiB; disk allocation 31,944,347,648 bytes, RAM payload 3,670,903,224 bytes, combined persistent/volatile index 22,772,224 bytes (disk index is included in disk allocation). RAM is physically materialized, not just reserved virtual space. Backing files removed. Different conditions than V29 and V24; cross-session performance comparisons are descriptive, not matched speed records.

## Reproduce

Linux x86-64 GCC, AVX-512/BMI2/VPOPCNTDQ, OpenMP, Linux AIO. Fresh disposable paths only; never run near-capacity tests on production storage. Use a dedicated temporary directory and clean it up afterward.

```sh
gcc -O3 -march=native -pthread -fopenmp v30_hybrid.c -o /tmp/v30hybrid
gcc -O3 -march=native -pthread -fopenmp v30_init_test.c -o /tmp/v30init_test
/tmp/v30init_test /tmp/fresh-old.bin /tmp/fresh-new.bin
V29_VERIFY_KIB=1024 V26_COMPARE=1 /tmp/v30hybrid 16 4 /tmp/fresh-smoke.bin
# Only in the disposable constrained test environment:
MALLOC_ARENA_MAX=2 V25_CHUNK_MIB=1 V29_VERIFY_KIB=1024 /tmp/v30hybrid 39890 4587 /tmp/fresh-full.bin
# Resource-aware planning (capacity varies):
V28_RAM_RESERVE_MIB=64 V28_DISK_RESERVE_MIB=32 V29_VERIFY_KIB=1024 /tmp/v30hybrid auto auto /tmp/fresh-auto.bin
```

Raw session scripts retain sandbox-specific paths. Earlier smoke and first full run predate the cache-boundary fix. Final source and all archived artifacts are checksummed; original raw historical records remain unchanged. GitHub CI and tag publication are tracked independently.
