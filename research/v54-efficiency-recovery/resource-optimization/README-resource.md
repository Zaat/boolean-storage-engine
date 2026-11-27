# V54 resource optimization batch — shared reservations and compact resident indexes

## Scope and design
The previous `recovery-reservation` archive was restored and its 43 checksums verified before changes. This batch combines three resource improvements without changing physical Boolean semantics or on-disk base format. No new record or numbered release. All stores in this checkpoint were disposable; no personal device compute.

- `INV_RESERVE=shared` selects a shared, preallocated 16 MiB redo payload per filesystem in the global coordinator. The first shard in manifest order on each device is the anchor. Explicitly provision anchors with `reserve54.provision(root)` before starting, and release them with `reserve54.release(root)` after completion. The ordinary and dedicated modes remain supported. Global state binds the shared mode and each shard's reservation identity. All shard locks and barriers are required before writes; only one shard is inverted at a time. Local replay uses the anchor slot but its own redo marker. During completion, clear dependent barriers/receipts before anchor barriers, so an anchor cannot be released during dependent cleanup. Restart may use a different environment setting but the persisted mode wins. Do not use older inversion tooling on pending shared operations. Same device grouping assumes cooperative stores on a common filesystem; this is not a quota/COW/power-loss guarantee.
- The native benchmark engine, relocation worker and inversion planner share `src/resident_index54.h`. V54 keeps its 8-byte disk extent index in memory, not an expanded 16-byte copy. V53 remains E16. Index validation retains bounds, contiguity, encoded mode, reserved bits, file length and length/cap checks. Initial group commit and native inversion use explicit checked get/set rather than expanded entry pointers. Disk bytes, frame layout and actual values are unchanged. The Python router's conservative E16 admission allowance remains unchanged; do not count the entire theoretical all-resident saving as available RAM at full scale.
- Constrained-storage tests use a private mount namespace and isolated 32 MiB tmpfs, not the main filesystem. The unmodified production provisioning guard rejects this filesystem. Only the fault test uses direct scratch-slot allocation and a test-only `Inversion.guard` override to exercise real ENOSPC. Exhaustion before marker publication leaves base/arena/directory unchanged; exhaustion after marker publication retains redo and barrier, then resumes after removing filler. This demonstrates safe interruption, not guaranteed progress when full. Metadata and working-memory guards remain required; no dedicated metadata reserve or ENOSPC-proof host filesystem guarantee.

## Actual qualification results
- 15 independent four-shard process-death scenarios across barrier installation, shared slot reuse, partial physical writes, cursor commit, retirement, shard transitions, global publication and cleanup, with exact full complement/reversal, bound slot identities, release and mode switch recovery. Three repeated-death cases and five missing/replaced/sparse/corrupt slot/marker rejections with no further physical changes. Two targeted sanitizer reader/planner shared-mode repeats and one patch-journal repeat passed. Ordinary four-shard double-inversion regression passed. The first isolated-namespace ENOSPC test failed due to scratch directory permissions before test execution; reran using `/tmp`, both actual exhaustion cases passed. Mount removed and no scratch roots retained.
- Four matched 1,610,612,736-Boolean mixed disk/tmpfs trials (dedicated/shared/shared/dedicated), four shards per trial, 2 disk/2 RAM, B2b modes 4/5, two frozen seeds. All four native base hash comparisons/full scans per trial, 12 relocated frames, 12 replacement words and 1,044 ordered reads per trial verified. 75,735,040 B base unchanged, 52 chunks, 3,172,566 B peak payload, 151,522,016 B cumulative payload per trial. Dedicated 64 MiB vs shared 32 MiB physical journal allocation, mean execution 3.101334 vs 3.052765 s (-1.57%, small sample); preflight 1.009543 vs 1.059630 s. No new cgroup max/OOM events. At the previous 22-shard layout, two shared slots project 32 MiB vs 352 MiB dedicated, saving 320 MiB; not a 700B trial.
- Native compact-index regression: 18 mode/profile combinations, all five stages each compared to previous native implementation (90 candidate stages), exact base/pool SHA-256 per phase and native full scans. All 18 repeated under ASan/UBSan (90 candidate stages). Six malformed index cases each rejected by four reader/planner binaries (regular and sanitizer). No changed disk format or generator. Two matched 4,831,838,208-bit PAIR3 E8 trials (seed 0 and 15111065706836454659), baseline vs compact, alternating order across stages; old mean five-stage elapsed 6.893136 s, new 6.720140 s (-2.51%), exact base/pool hashes per stage and zero verification errors, unchanged base allocation. Small sample, not a full-scale I/O comparison; no claim of material timing improvement. Each candidate uses 1,179,648 bytes resident index vs 2,359,296 bytes before.
- Actual 17,179,869,184-bit B2b E8 store with 524,288 frames, 811,491,328 B base. Exact index allocation 8,388,608 -> 4,194,304 B. Reader startup VmRSS 9,228 -> 5,100 KiB; planner startup VmRSS 9,188 -> 5,060 KiB. 256 deterministic decoded frame read replies and three binary planner chunks hash-identical to respective older workers. Startup RSS is sampled, not peak; cgroup and page-cache effects differ from index allocation. 8,000-group max E8 shard saves 7.8125 MiB index RAM; 21,362,432 V53-record-sized frames would save ~162.98 MiB if all were E8 and simultaneously resident, but our bounded open-worker policy does not hold all indexes simultaneously.
- Automatic-compaction admission and mixed-tier router regressions passed, then 1,048,576 localized mutation requests across 65,536 distinct words on 8,388,608 bits, 128 maintenance commits, peak pool 8,192, peak arena 258,048 B, zero residual arena, final backing 401,408 B, 12.327888 s. Full snapshots on every pass and exact original base hash, no change to workload qualification; not uniform random mutations over 700B. All current scratch roots removed. Cgroup memory.events zero at completion (not continuously sampled).

## Reproduction
Extract archive, or restore dependencies from a disposable checkout using `sh restore-resource-dependencies.sh`. Verify `sha256sum -c resource-SHA256SUMS`. Linux GCC, OpenMP, libzstd, Python 3. The baseline sources are exact previous native sources, in `baseline-src/`, with common unchanged codec headers in `src/`.
```
for n in staged54 reloc54 invert54; do
  gcc -O3 -march=native -DBLOCK_SHIFT=12 -fopenmp src/$n.c -lzstd -o $n
  gcc -O3 -march=native -DBLOCK_SHIFT=12 -fopenmp -Isrc baseline-src/$n.c -lzstd -o $n-old
  gcc -O1 -g -DBLOCK_SHIFT=12 -fopenmp -fsanitize=address,undefined -fno-omit-frame-pointer -no-pie src/$n.c -lzstd -o $n-san
done
python test_resource54.py cases 0 4
python test_resource54.py cases 4 9
python test_resource54.py cases 9 15
python test_resource54.py repeats
python test_resource54.py reject_cases
RELOC_WORKER=$PWD/reloc54-san INV_PLANNER=$PWD/invert54-san python test_resource54.py cases 5 6
RELOC_WORKER=$PWD/reloc54-san INV_PLANNER=$PWD/invert54-san python test_resource54.py cases 12 13
INV_PATCH=1 python test_resource54.py cases 5 6
INV_RESERVE=0 python test_global_invert54.py correctness
python test_index54.py profiles
python test_index54.py profiles 1
python test_index54.py rejects
python test_index54.py bench 1152 0 4 0
python test_index54.py bench 1152 15111065706836454659 4 1
python test_index54.py resident 4096 4
INV_RESERVE=1 python bench_resource54.py
INV_RESERVE=shared python bench_resource54.py
python test_auto54.py policy
python test_auto54.py globaltest
python test_auto54.py stress
```
For exhaustion test only, requires permitted Linux user/mount namespace. Never run against a live store:
```
unshare -Urnm sh -ec 'd=$(mktemp -d); trap '\''umount "$d"; rmdir "$d"'\'' EXIT; mount -t tmpfs -o size=32m tmpfs "$d"; PYTHONDONTWRITEBYTECODE=1 python test_resource54.py exhaustion "$d"'
```
Run commands separately to avoid session limits.

## Decision and next batch
Keep compact native resident index and shared reservation as tested research candidates. No extra disk compression or new capacity record: on-disk E8 and Golomb savings were previous research. Global recoverable inversion still substantially slower than native; dedicated metadata reserve and true full-filesystem forward progress are not complete. Remaining performance batch: native journal replay/validation and less Python copying, avoid redundant full preflight planning with safe persisted evidence, improve reads/mutations, qualify on multi-billion-bit matched workloads. Fit-first base mutation integration and cross-shard atomic mutations remain unqualified; scope final V54 before release. No host-power-loss claim. Official V53 capacity remains 700,004,171,776 B2b Booleans. Original B1 unchanged.
