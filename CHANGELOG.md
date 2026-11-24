# Release history

Reconstructed archive; release numbers are historical, not SemVer. Older-chat families are separately inventoried.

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

