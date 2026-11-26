# V54 packed overflow extent research checkpoint

## Design and scope
Separate experimental successor to relocation-arena. Immutable native V53/V54 base; authoritative directory, packed arena and replacement pool. No generated values used for retrieval. Eight-byte aligned variable-length compressed extents, first-fit allocation in committed holes, reuse of active extent when new encoding fits, otherwise allocate a nonoverlapping extent; old spans are reserved until commit. Reverting to original base releases the mapping. Directory version 2 rejects version 1. Bound: 16 MiB arena, 4096 mapped frames, 64 frames/transaction, 16000 pending words, 4096 flips/batch, 2 MiB metadata, 8 MiB redo. Preserve existing hard guards. Default cost-aware policy compares incremental encoded allocation plus conservative 112-byte new directory entry against 16 bytes per replacement word; forced compaction available. This is a heuristic, not exact filesystem cost minimization. The first 64 addressed frames are considered per pass, so retained sparse entries may delay later work. Not automatic compaction, not fit-first integration with the native mutable base.

Redo records before/after metadata and bounded variable extent byte images. Validate directory identities, epoch, offsets, non-overlap, bounds, unchanged hashes and after-images before writes. Publish and sync data and directory before truncation and punching whole 4096-byte free ranges; then sync arena and retire journal. Recovery after directory publication validates after-images and resumes reclamation without rewriting retired bytes. Unsupported punch falls back to retaining physical blocks; tail truncation still applies. Journal and atomic file publication use existing session helpers. Single cooperative owner, process-death testing only, no power-loss proof, no hostile-file audit. No legacy reader can see adopted state; initial adoption is not transactional. RAM volatile. All original base and retired original pool allocations charged. No full-scale capacity attempt, no new record, no personal device use.

## Matched measurements
Two frozen B2b G11 8,388,608-bit store configurations, seed 0, identical deterministic request sets, sequential disposable runs; exact decoded snapshots and reopens. Random 1,000 requests (997 distinct words), fixed vs forced packed vs cost-aware:

| Mode | Active extents | Encoded bytes | Arena logical bytes | Arena allocated bytes | Total allocated bytes | Pending words |
|---|---:|---:|---:|---:|---:|---:|
| Fixed | 253 | 386273 | 1036288 | 1036288 | 1458176 | 0 |
| Packed forced | 253 | 386273 | 387168 | 389120 | 811008 | 0 |
| Packed cost-aware | 0 | 0 | 0 | 0 | 425984 | 997 |

Initial total allocation 401408 B. Packed arena 62.451% less allocated than fixed; 99.268% payload utilization. Total includes base, original pool, current directory and arena; excludes peak transient journal and filesystem metadata. Cost-aware result preserves all modifications but deliberately does not absorb sparse words. Not a claim that 997 words fit indefinitely.

Matched localized sustained tests: 196608 flips across 65536 words, 48 compactions, full snapshot each pass; fixed 524288 B active arena and 933888 B total, packed 262144 B active arena and 671744 B total; packed reversion reclaims entire arena to 0 B and total to initial 401408 B; fixed retains 524288 B allocation. Elapsed 2.971 vs 2.934 s, one trial each, not statistically meaningful speed claim. Interior reclamation: 32 frames 49152 B allocated, 4 remain 8192 B allocated with logical file length unchanged (49136 B). Forced two-frame capacity case leaves six pending words intact at 4096-byte limit. Separate reuse test verifies committed freed extent reused before extending.

## Correctness
18 full profile/format combinations (3,4,5 x 0–5), 128 deterministic flips each, exact snapshots, reopen, revert, zero arena length. 26 disk and 26 tmpfs process interruptions (15 initial and 11 interrupted recovery per tier); 3 interrupted physical reclamation cases; 6 interrupted active rewrite/growth cases; 4 corrupt/stale journal rejections with no writes; targeted ASan/UBSan worker rerun of bounds and rejection tests passed. No full sanitizer suite or power loss claim. Combined fault test timed out in tmpfs portion; disk result complete; reran all RAM cases in two batches, removed identified abandoned scratch directory, tmpfs empty afterward. No continuous OOM monitoring claim. Prior relocation archive SHA256SUMS all verified before work.

## Reproduce
Use exact V54 relocation worker and native engine from previous checkpoint; compile from included src files with GCC, libzstd, OpenMP:
```
gcc -O3 -march=native -DBLOCK_SHIFT=12 -fopenmp src/staged54.c -lzstd -o staged54
gcc -O3 -march=native -DBLOCK_SHIFT=12 -fopenmp src/reloc54.c -lzstd -o reloc54
gcc -O1 -g -DBLOCK_SHIFT=12 -fopenmp -fsanitize=address,undefined -fno-omit-frame-pointer -no-pie src/reloc54.c -lzstd -o reloc54-san
python test_packed.py accounting
python test_packed.py stress
python test_packed.py profile
python test_packed.py faults /mnt/data
START=0 STOP=13 python test_packed.py faults /dev/shm
START=13 STOP=26 python test_packed.py faults /dev/shm
python test_packed.py reclaim
python test_packed.py rewrite
python test_packed.py bounds
RELOC_WORKER=$PWD/reloc54-san python test_packed.py bounds
```
Use a disposable copy; tests use hardcoded sandbox directories and resource guards. Source and logs in checkpoint; binaries not included. No new tag. Next: integrate fit-only path, packed overflow, and cost-aware pool policy into single session/global API; prioritize dense groups, automatic pressure-triggered compaction, test mixed locality and million mutations, then recoverable physical inversion. V53 official record unchanged.
