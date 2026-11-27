# V54 physically reserved inversion journal — research checkpoint

## Scope
Optional physically preallocated 16 MiB redo payload slot per shard, bound to the operation, with global coordinator support. This is not a complete ENOSPC-proof transaction reservation and is not the final capacity mode. Retain ordinary binary/patch redo and all existing admission guards. No release or capacity record; no personal devices used.

## Implementation
`reserve54.py provision ROOT` acquires the cooperative shard lock, rejects pending operations, checks filesystem and cgroup headroom, creates an exclusive regular file with `posix_fallocate`, syncs and verifies actual allocated blocks. No sparse fallback. `INV_RESERVE=1` selects this optional mode when starting a new inversion. A global start requires all shards already provisioned. Per-shard and global intent persist reservation identity, so later configuration changes do not switch the mode of a pending operation. The 64-byte marker binds device, inode, exact payload length and SHA-256. Slot data is synchronized before marker publication; no backing writes before publication. Replay validates slot and payload before existing redo validation and uses physical after-images. The marker is retired after existing cursor publication; the fixed slot is then reusable. Ordinary and patch payload formats are unchanged. A normal-mode optimization skips identical before/after writes (e.g. unchanged index) after validation, without skipping explicit fault injection points. `reserve54.py release ROOT` rejects pending local inversion, global barrier, or packed redo, then removes the slot; an unmarked shard whose slot disappears during global barrier installation causes fail-closed coordinator recovery. Unused reservation remains allocated until explicitly released.

## Actual results
- Exact previous global-inversion archive verified via SHA256SUMS before edits; native binaries reused unchanged. All test stores disposable, no production store changes.
- 24 independent process-death cases (12 each on overlay and tmpfs), covering partial slot write, complete write, slot sync, marker write/sync/rename/dirsync, partial physical write, data sync, cursor rename, retirement and retirement sync. Reopened with INV_RESERVE=0 and verified reservation policy remains bound, exact full complements and reverse snapshots, same allocated slot inode/size/blocks. No new claims of power-loss durability.
- Five missing/sparse/replaced/corrupt-payload/corrupt-marker rejections before data writes. Global missing reservation rejects before intent; lost bound reservation rejects before physical writes. Four mixed-tier shards, interrupted second shard, restart with mode disabled, exact full snapshots; 64 MiB actual allocated slots. Lifecycle rejects release pending, releases full slot after completion. Ordinary-mode mixed-tier double inversion regression passed.
- Four matched global benchmarks, 1,610,612,736 simultaneously stored bits per trial, four shards, 2 disk/2 tmpfs, mixed B2b modes 4/5 and two seeds, order ordinary/reserved/reserved/ordinary. Each passed four native base hash comparisons/full scans, 12 relocated frames, 12 replacement words and 1,044 ordered reads. Base allocation 75,735,040 B unchanged; 52 chunks, peak logical journal 3,172,566 B, cumulative 151,522,016 B per run. Ordinary elapsed 2.789513/2.971735 s (mean 2.880624); reserved 2.986872/3.132348 s (mean 3.059610; +6.21%). Preflight means 1.052015/1.015076 s respectively; reserved provisioning ~3.34 ms, 67,108,864 B physical reservation retained unchanged across each trial. No new cgroup max/OOM events reported. The final addition of the provisioning memory guard was tested in the repeated interruption and lifecycle/global tests; timing trials preceded that guard addition. Small sample, not controlled cold disk or full-scale performance. Previous global 3.175 s is historical, not a controlled speedup comparator.

## Limitations and next decision
Physically preallocating the journal payload reduces reliance on fresh allocation but does not guarantee all metadata writes, filesystem COW, or RAM allocations under exhaustion. No deliberate full-filesystem test or host-power-loss qualification. Existing guard remains unchanged, so forward progress can still stop on low headroom. Four shards cost 64 MiB; 22 shards at 16 MiB each would cost 352 MiB (20 disk shards alone 320 MiB), exceeding the V53 measured 144.23 MiB disk margin above its 1 GiB reserve. Do not attempt full scale with per-shard reservation. Next design one reusable slot per storage tier under global ownership (two 16 MiB slots for the previous disk/tmpfs layout), bind every marker and active shard to that reservation, account for metadata and memory separately, test fail-closed recovery and capacity exhaustion under bounded test filesystems. Then compact the resident extent index and profile native transaction validation/copy overhead. Preserve V53 official 700,004,171,776-bit result; V54 remains unqualified.

## Reproduction
From archive, check `sha256sum -c reservation-SHA256SUMS`. In a disposable repository checkout use `sh restore-reservation-dependencies.sh` first. Linux GCC/OpenMP/zstd, Python 3. Compile unchanged native sources:
```
gcc -O3 -march=native -DBLOCK_SHIFT=12 -fopenmp src/staged54.c -lzstd -o staged54
gcc -O3 -march=native -DBLOCK_SHIFT=12 -fopenmp src/reloc54.c -lzstd -o reloc54
gcc -O3 -march=native -DBLOCK_SHIFT=12 -fopenmp src/invert54.c -lzstd -o invert54
python test_reserve54.py faults /mnt/data 0 12
python test_reserve54.py faults /dev/shm 0 12
python test_reserve54.py rejects
python test_reserve54.py globaltest
python test_reserve54.py global_admission
python test_reserve54.py lifecycle
python test_global_invert54.py correctness
INV_RESERVE=0 python bench_reserve54.py
INV_RESERVE=1 python bench_reserve54.py
```
Run separately to avoid command timeout. No new sanitizer claim for this Python-only change.
