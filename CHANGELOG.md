# Release history

Reconstructed archive; release numbers are historical, not SemVer. Older-chat families are separately inventoried.

## [V55](releases/v55/README.md)

**750,000,275,456 B2b Booleans fully verified** (+4.8947% vs V54), frozen seed 0, 21 disk + 2 authoritative tmpfs shards. Q32 mode 7 uses one explicit physical polarity selector per 32 alternating maximal runs; native sparse journal encoding/decoding, 2,048-frame transactions and four planner workers. 183/183 stages, 46 full shard scans, 4,000 mutation requests, 11,177 recoverable physical inversion commits, 32,388,567,040 B total backing, 3,173,101,568 B peak sampled cgroup, zero verification errors or new max/OOM events. B1 remains 375,004,332,032 (V34); disk-only B2b remains 567,720,017,920 (V51). No general power-loss or full-filesystem forward-progress guarantee. Native replay and expanded transactions passed bounded recovery tests. Independent B4 pilot and simulated metadata ENOSPC tests passed; not comprehensive real-data or reboot qualification. Exact 180,000-group sizing and the full 750B sealed qualification archive are retained. Matched 6.44B Q32 vs Q4 trials reduced physical backing 3.81%, journal payload 81.62% and inversion time 19.35%. 4,096-frame setting remains experimental; 2,048 used for the record.

## [V54](releases/v54/README.md)

**715,003,002,880 B2b Booleans fully verified** (+2.142677% vs V53). Q4 explicit four-run selectors, optimized G11 lengths, E8 resident index, packed relocations, automatic compaction, shared reserved redo, resumable global preflight and inversion, bounded cache windows and resource-monitored runner. 23 shards; 179/179 stages, 46 scans, 4,000 flips, 21,309 physical inversion commits, 32,100,339,712 bytes backing, 2,903,498,752 bytes peak sampled cgroup; zero errors and new max/OOM events. Original B1 unchanged. No host-power-loss or full-ENOSPC guarantee; recovery performance gate remains unmet.

## [V53](releases/v53/README.md)

**700.004B B2b fully verified** (+16.6667%). New explicit-polarity paired-run Rice3 codec and existing fallbacks, exact full-range and per-tier planner, byte-identical encoder optimization, bounded redo RUN6 conversion (disposable tests), independent global read API, four-history sanitizer regression, fresh 22-shard full build, 110/110 stages and zero errors/OOM. 33.235 GB backing, 3.104 GB peak sampled cgroup. Original B1 unchanged. No live migration or general crash-atomic mutations.

## [V52](releases/v52/README.md)

**600.004B B2b fully verified hybrid milestone** (+5.6865%): append one volatile RAM-backed shard, bounded two-worker I/O, three cumulative mutation histories, complete inversion and scans. 32.659 GB actual backing, 56/56 recorded stages, zero errors/OOM. Four sanitizer profiles and independent replacement-index audit. One read-only tool timeout safely retried. B1 unchanged; V51 remains disk-only record.

## [V51](releases/v51/README.md)

**567.720B B2b fully verified** (+41.93%): reuse V50 checkpoint, append four shards, verify cumulative old/new mutation history and physical inversion. 30.902 GB actual allocation, 52/52 stages, zero errors/OOM. Primary B1 unchanged. No new format; JSON checkpoint metadata replaces stale SQLite for this store.

## [V50](releases/v50/README.md)

400,002,383,872 B2b bits fully verified across eight simultaneously present shards. Bounded cache and staged reopen; optional metadata catalog. Primary B1 unchanged.

## [V49](releases/v49/README.md)

Four-worker scaling; 50,000,297,984 B2b bits verified; 30.31 s whole test.

## [V48](releases/v48/README.md)

Optional RUN6 explicit-polarity representation, 51.1% lower full-test time at 4.83B. Primary preflight no-go.

## [V47](releases/v47/README.md)

Adaptive 4/16/64 KiB microblocks; 52 completed trials, B2b/B3 4.83B verified.

## [V46](releases/v46/README.md)

Frozen benchmark suite and codec screening; 11 trials passed.

## [V45](https://github.com/Zaat/boolean-storage-engine/tree/v45-shared-verification-audit)

Shared verification and resource audit; capacity gate blocked.

## [V44](https://github.com/Zaat/boolean-storage-engine/tree/v44-fused-verification)

Fused verification and bounded workspace; capacity gate blocked.

## [V43](https://github.com/Zaat/boolean-storage-engine/tree/v43-parallel-streaming)

Parallel streaming; 375.0547B materialized, incomplete verification; not a record.

## [V42](https://github.com/Zaat/boolean-storage-engine/tree/v42-integrated-capacity)

375.0505B materialized and pre-inversion scan passed; incomplete protocol.

## [V41](https://github.com/Zaat/boolean-storage-engine/tree/v41-resource-efficient)

Bounded I/O and exact size planning.

## [V40](https://github.com/Zaat/boolean-storage-engine/tree/v40-fixed-footprint)

Fixed-footprint replacement pool and native integration probe.

## [V39](https://github.com/Zaat/boolean-storage-engine/tree/v39-sandbox-exceptions)

Exception representation and mutation growth study.

## V38

Excluded personal-device experiment; no record.

## [V37](https://github.com/Zaat/boolean-storage-engine/tree/v37-capacity-preflight)

Exact capacity preflight.

## [V36](https://github.com/Zaat/boolean-storage-engine/tree/v36-partial-read)

Partial-read probe.

## [V35](https://github.com/Zaat/boolean-storage-engine/tree/v35-simd-verifier)

Standalone SIMD verification probe.

## [V34](releases/v34/README.md)

**375B milestone — 375,004,332,032 fully verified bits.** Optional 64/128/512 KiB geometries, narrow operational workspace, direct sector-preserving physical inversion, reclaim retired disk sectors, single-slot RAM updates and bounded compaction. Two complete scans and 4,000 point modifications passed, no new OOM events. Earlier 375B guard stops and 374.618B run retained. V32 remains the fast default.

## [V33](releases/v33/README.md)

**Experimental adaptive block storage.** Compact mode-3 headers, sparse bit positions, run transitions and periodic templates with exact exceptions integrated into packed RAM/disk extents. 28 final matched storage trials and all full readbacks passed; structured distributions save 83–98% additional space, unchanged workload 0.068%. V32 fast path and V31 capacity record unchanged.

## [V32](releases/v32/README.md)

**Experimental throughput improvements and repository refresh.** Bounded streaming bulk scheduler (+9–11% in matched tests), partial-read writer (69.84% fewer submitted read bytes, slower local updates), unchanged defaults and formats. Near-capacity run stopped at the memory-headroom guard before inversion; V31 remains the capacity record. Maintained source formatting, invariant comments, documentation navigation, visual capacity chart and full post-format regression verification.

## [V31](releases/v31/README.md)

Optional 32 KiB blocks with distinct format magic, entropy audit, and bounded mapped inversion experiment. New all-time 373,561,491,456-bit capacity record with full physical inversion and zero-error readbacks. 16 KiB and V25 bulk remain default.

## [V30](releases/v30/README.md)

Streaming disk index, compact temporary ordering, post-init RAM replan, phase-boundary cache advice. New all-time 373,100,118,016-bit capacity record, with complete physical inversion and two full readbacks.

## [V29](releases/v29/README.md)

Bounded verifier windows, experimental direct-AIO point updates and sparse index synchronization. 372.337B verified before and after full physical inversion; all-time capacity record unchanged.

## [V28](releases/v28/README.md)

Resource-aware automatic sizing and phase-boundary queue selection; 370.33B verified through physical inversion and complete readback. No new capacity record.

## [V27](releases/v27/README.md)

Packed RAM arena, best-fit extent reuse and in-place compaction; 38.65B verified with two full physical inversions. No new capacity record.

## [V26](releases/v26/README.md)

Aligned asynchronous direct physical inversion and byte-budgeted buffered inversion; both experimental. Counterbalanced comparisons, disk reopen after bulk operations and expanded smoke tests. No new capacity record; V25 scheduler remains default.

## [V25](releases/v25/README.md)

Native SIMD physical bulk inversion; V24 capacity remains the record.

## [V24](releases/v24/README.md)

Compact index; 373,024,620,544 bits verified, all-time capacity record.

## [V23](releases/v23/README.md)

Native unified volatile RAM and disk; 369.37B verified.

## [V22](releases/v22/README.md)

Parallel writes; 326.42B disk-only verified.

## [V21](releases/v21/README.md)

Queued I/O and parallel initialization; 274.88B disk-only verified.

## [V20](releases/v20/README.md)

Native disk streaming and out-of-core readback; 68.72B verified.

## [V19](releases/v19/README.md)

Native packed backend, direct write-back and exclusive tier migration prototype.

## [V18](releases/v18/README.md)

SIMD indexing and packed helper storage.

## [V17](releases/v17/README.md)

Compressed persistent helper and mixed backends.

## [V16](releases/v16/README.md)

Initial automatic I/O budgeting and sharded helper prototype.

## [V15](releases/v15/README.md)

Memory-aware buffers and original-slot reclamation; 373,000,503,296 bits verified.

## [V14](releases/v14/README.md)

Shared caching and grouped writes; 372B verification; interrupted 373B attempt retained.

## [V13](releases/v13/README.md)

Shared resources, extent reuse and reader scaling; 372B verification.

## [V12](releases/v12/README.md)

Parallel writers and full post-update verification.

## [V11](releases/v11/README.md)

Indexed point access and direct compressed-bit modification; 371B verification.

## [V10](releases/v10/README.md)

Indexed LRU and grouped updates; adaptive persistent state-store research.

## [V9](releases/v09/README.md)

Entropy codec, packed sub-blocks and 370B verification.

## [V8](releases/v08/README.md)

Sub-block caching and grouped I/O; 366B verification; experimental entropy coding.

## [V7](releases/v07/README.md)

Configurable AIO and cache; 365B verification and 20 Gbit/s logical modification.

## [V6](releases/v06/README.md)

Packed variable extents and compressed RAM; 360B verification; AIO and extent caching.

## [V5](releases/v05/README.md)

Packed masks and signs; 340B verification; worker and cache experiments.

