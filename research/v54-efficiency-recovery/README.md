# V54 research checkpoint — compact index, Golomb-11, redo

Status: research only; V53 remains the verified release. No new capacity claim, no full-size run, no personal-device use. Current sandbox preflight: 4,294,967,296 B cgroup limit, 502,104,064 B current charge, ~30 GiB available overlay. No full-size feasibility preflight. Preserve prior B1 and B2b workloads and physical inversion semantics.

## Decision
Evaluate bounded codec/index prototypes before any new on-disk format. Favor real savings, exact round trips, no more than 5% integrated whole-protocol regression, no material peak-memory increase. Recovery must be idempotent after a process interruption; no SQLite, no crash-atomicity claim without tests. Full target only after actual integrated allocation and guarded placement.

## Matched microblock probe (sequential, no store capacity claim)
Frozen B2b generator from V53; 128 original 512 KiB groups per seed, 4 KiB microblocks; two seeds (0, d1b54a32d192ed03). Scalar reference Rice3 and Golomb-11 with explicit pair selectors. Every block decoded, physically complemented, compared against complement, complemented again and byte-compared. 32,768 total blocks, 1,073,741,824 logical bits examined. No generator used to decode. The reference is a scalar reimplementation, not a performance comparison with optimized V53. Candidate code is separate, not wired into the store. Extent prototype: 32-bit shard-relative offset, 13-bit length, 10-bit aligned capacity/8, 3-bit mode, 6 reserved bits. 20,560 pack/unpack cases and six rejection tests passed; existing modes 0–4 only; integrated Golomb mode/format version remains to be decided. Shard end <= 2^32, explicit overflow checks.

| Metric | Rice3 / E16 | Golomb11 / E8 |
|---|---:|---:|
| Padded payload | 50,454,864 | 49,991,696 |
| Index | 524,288 | 262,144 |
| Combined bytes | 50,979,152 | 50,253,840 |
| Encoding seconds, sum | 1.794961 | 1.774603 |
| Decode/invert/check seconds, sum | 2.433678 | 2.858071 |

1.4228% combined saving; simple projection ~710.1B at V53 backing budget. Excludes per-file headers, pools and placement. Not a capacity record. Check phase ~17.4% slower than scalar comparator; do not promote yet. Small ASan/UBSan run (four groups per seed) passed.

Raw probe output:
```
index: 20560 round trips, 6 rejection checks PASS
seed=0000000000000000 blocks=16384 bits=536870912 rice_len=25169257 golomb_len=24938867 rice_padded=25228224 golomb_padded=24996128 base16=25490368 candidate8=25127200 rice_encode_s=0.898650 golomb_encode_s=0.890406 rice_check_s=1.220390 golomb_check_s=1.435640 PASS
seed=d1b54a32d192ed03 blocks=16384 bits=536870912 rice_len=25168153 golomb_len=24938194 rice_padded=25226640 golomb_padded=24995568 base16=25488784 candidate8=25126640 rice_encode_s=0.896311 golomb_encode_s=0.884197 rice_check_s=1.213288 golomb_check_s=1.422431 PASS
```

## Bounded redo prototype
Single owner, one 4 KiB page, 4,160 B checksummed after-image record. Publish journal with atomic replacement, file and directory sync; apply page, sync data; publish epoch; unlink journal and sync directory. Kill child at 13 transaction points and 9 recovery points on each of overlay and tmpfs; repeated recovery must produce exact expected bytes and epoch. Five malformed journal rejection tests per tier. All 44 process-death cases and 10 rejection cases passed. First subprocess-based attempt timed out without summary and is excluded; final test uses fork with freshly opened handles, emitted Python multithreaded-fork warning. Not power-loss testing, not multi-shard atomicity, not engine-integrated or long-lived durability. Temporary disposable files cleaned by harness. No new payload retained.

```
/mnt/data: 13 transaction interruptions, 9 repeated recovery interruptions, 5 rejection cases PASS; journal 4160 bytes
/dev/shm: 13 transaction interruptions, 9 repeated recovery interruptions, 5 rejection cases PASS; journal 4160 bytes
```

## Evidence integrity
Exact source, logs and SHA256SUMS are now in [v54-research/](v54-research/); every file was read back from GitHub and matched the local Git blob hash and content.

```
e35bbdd7797d9ce3c5e52655766a3fe484c3ccea13ef876b9fb7a9b9e123113a  probe.c
15309307e80da1c86b3e8079e64f6b94959fc33d9ed4e45aff81519d3447ec02  probe.log
00913989fe1c509822de6834c0d877658b343dcbc255f546241dd72ed429de25  recovery.py
513bbe26c0ad50929d6c3c0660b641f96cf7ce53a21313450320969da4109f4c  recovery.log
28eaaf2b110018a9dc7e46f148f92fa45dd88ab9310bc30b035ef808d78338ee  sanitizer.log
```

## Next
1. Recover exact V53 source into sandbox; verify checksums, baseline optimized PAIR3.
2. Implement E8 as separately versioned on-disk format; validate cross-format rejection, bounds and large offset arithmetic; include full pool/index/metadata accounting.
3. Optimize Golomb11 reader/writer; compare full matched 4.83B trials on frozen seeds, all profiles and sanitizer cases; preserve existing fast paths.
4. Integrate bounded after-image transactions with actual extents, replacement pool and persistent manifest; test independent exec/reopen, interruption across real stages, journal corruption, stale epoch, capacity guards. RAM is volatile.
5. Establish reusable global API and sustained updates; full-scale 710B feasibility only if actual size, peak, time and hard reserves pass. No V54 release until meaningful integrated result. B1 and B4 remain separate tracks.


## Integration pass — measured results (pre-release)

Exact tagged V53 archive restored from the original publication bundles: 255 Git blobs checked, 254 SHA-256 entries verified. New source under [v54-next/](v54-next/). Mode 4 uses E8 index plus unchanged PAIR3, mode 5 E8 plus G11 fast path and legacy fallbacks. Distinct V54 file magic; 32-bit offsets, maximum 8000 groups and worst-case 4 GiB shard bound; 32 KiB serial index conversion workspace. In-memory E16 is unchanged. G11 selectors are explicit, and every selector physically complemented; all fallback modes retained. No V53 file migration, no integrated journal or native global reader yet.

Fast isolated implementation: byte equality with scalar codec on 32768 microblocks, both seeds; verify includes decoding and validation-only in both orientations, double inversion exact. Small sanitizer probe passed. Do not compare its timing directly with earlier differently scoped checks.

Six counterbalanced complete 4.831838208B-bit stores (sequential trials, not simultaneous across trials), two workers, frozen B2b seeds 0 and 15111065706836454659, mode order 3/4/5 and 5/4/3. Exact V53 comparator. Each trial includes initialization, 4000 mutation requests, complete two-orientation scans, sampled and random readback, physical inversion, reopen per stage. 1 GiB disk / 512 MiB RAM reserves and 25s stage limit sampled; disposable backing cleaned. All 30 stages pass, no new cgroup max/OOM events.

| Mode | Mean backing bytes | Mean stage elapsed | Max RSS KiB |
|---|---:|---:|---:|
| V53 PAIR3 E16 | 229474304 | 12.604 s | 95504 |
| V54 PAIR3 E8 | 228294656 | 14.231 s | 95504 |
| V54 G11 E8 | 226209792 | 17.481 s | 95528 |

Index-only saves 0.514%; runtime varies (-1.98%, +26.01% by seed). Combined saves 1.423%, but mean wall is +38.70% vs V53. Peak sampled cgroup ~627.8 MB baseline and ~626.9 MB G11; no material increase. All 60 small sanitizer stages across 6 profiles and 2 modes pass, plus 6 header/index/cross-format rejection tests; guard script rerun produces identical output. No claim of exhaustive validation. Source and logs have exact Git blob readback verification. Capacity extrapolation ~710B at V53 backing budget, not a placement plan or verified record.

**Decision:** retain both as opt-in research. Neither currently meets the predeclared <=5% integrated elapsed regression gate; E8 needs repeated controlled timings; G11 requires targeted decoder/encoder optimization or rejection. Do not start 710B allocation; do not tag V54. Prior V53 baseline and B1/B2b records unchanged. Engine-level idempotent recovery and reusable global API pending. 

Reproduction (Linux GCC, OpenMP, libzstd; from repo root with V53 archive present):
```sh
cd research/v54-efficiency-recovery/v54-next
sha256sum -c integration-SHA256SUMS
cp ../../../releases/v53/src/*.h integrated/
gcc -O3 -march=native -DBLOCK_SHIFT=12 -fopenmp ../../../releases/v53/src/staged53.c -lzstd -o /tmp/v53-base
gcc -O3 -march=native -DBLOCK_SHIFT=12 -fopenmp integrated/staged54.c -lzstd -o /tmp/v54-int
gcc -O1 -g -DBLOCK_SHIFT=12 -fopenmp -fsanitize=address,undefined -fno-omit-frame-pointer -no-pie integrated/staged54.c -lzstd -o /tmp/v54-int-san
python guard54.py
# For matched rerun, use a separate copy to avoid overwriting historical logs.
# python bench54.py MODE SEED 1152 3
```

## Decoder iteration 2 — bounded optimization

[Exact source, benchmark logs, checksums and reproduction instructions](decoder-iteration2/README.md). Eight complete 1.611B trials, 40/40 stages, 60 sanitizer stages, six rejection cases, 30 paired phase hash comparisons. Optimized G11 is 4.33% faster than prior G11 but 18.63% slower than V53; remain opt-in. E8-only shows 0.514% allocation savings and 1.57% lower elapsed here, previous larger timings variable; replicate. All 19 checkpoint files read back byte-identical. No new capacity or release. Next prioritize engine-integrated recovery and reusable API; no full-scale attempt yet.

## Session and atomic pool recovery checkpoint

[Source, test logs, checksums and reproduction instructions](session-recovery/README-session.md). Single-shard reusable C worker and Python transactional pool session for V53/V54, generator-independent read and bounded arbitrary flips; 32/32 process interruption cases on disk and tmpfs, 11/11 corrupt/stale rejection cases, 12 profile/format cases plus 12 sanitizer-worker repeats, three existing native pool compatibility cases and 16,000-record cap. Two 1.611B trial stores, 128 reads per seed: mean reuse 15.069 ms versus reopen per request 342.660 ms (~22.74x lifecycle overhead reduction; not cold-disk I/O). All 14 new files read back byte-identical. Base unmodified, RAM volatile, only cooperative exclusive ownership and atomic single-pool publication tested, no crash-safe inversion or multi-shard transaction claim. Next multi-shard routing, sustained mutation/compaction and journaled physical inversion. No new capacity/release.

## Global addressing and bounded sessions

[Source, logs, checksums and reproduction](global-addressing/README.md). Global address router across up to 256 contiguous shards, LRU limit 1–4 workers, grouped ordered reads and existing single-shard atomic mutation; explicitly rejects cross-shard atomic batches before writes. 41.943M bits simultaneously mixed disk/tmpfs across four shards; 538 boundary/random/duplicate reads, four native full scans after reversal, reopen and interruption recovery, nine invalid manifest/limit cases; sanitizer-worker repeat passed. Separate 1.074B four-disk-shard API trial: 256 round-robin reads, grouped calls ~18–19 ms at 1–2 open workers versus ~609–710 ms individual calls with repeated reopening; deliberately adverse access pattern, not cold I/O. Four workers avoid churn, ~14.8 ms individual (single trial). All seven files read back byte-identical. RAM volatile; no multi-owner/snapshot/cross-shard atomicity or durable inversion claim. Next pool compaction and multi-shard recovery. No new record/release.

## Bounded fit-only compaction

[Implementation, tests, logs and checksums](fit-compaction/README.md). In-place frame reencoding, bounded 64-frame redo journal, no base allocation growth, skip unfittable frames and preserve their replacement words. Session guard rejects pending compaction redo. B0 sustained trial: 131,072 requests, 65,536 unique words, 16 compactions, zero residual pool, 4.320 s, full final scan. All 18 format/profile combinations and sanitizer-planner repeats passed exact full snapshots, native physical inversion and both scan orientations. 52 disk/tmpfs process-death cases, six malformed/stale journal rejections. B2b fit rates 445/997 (PAIR3), 423/997 (G11); 16k pool cap not yet removed for arbitrary workloads. All 13 new files read back byte-identical. Explicit recovery, cooperative exclusive owner only; no power-loss or cross-shard guarantee. Next bounded overflow/relocation and capacity accounting, integrated auto-compaction and journaled physical inversion. No new record/release.

## Relocatable compressed extent arena

[Implementation, test evidence and checksums](relocation-arena/README.md). Separate experimental immutable-base store with bounded 4 KiB overflow slots, atomic directory/pool publication, explicit physical compressed frame after-images and process-interruption replay. B2b G11 sustained trial: 196,608 flips across 65,536 words, 48 compactions, 2.890 s, zero residual pool, 512 KiB arena high-water reused. All 18 format/profile snapshots, 44 disk/tmpfs relocation interruptions, 6 active-slot rewrite/reuse interruptions, 11 pool-only interruptions, 6 invalid journal rejections and 9 targeted sanitizer-worker cases passed. Two incomplete batches excluded and scratch cleaned. 253 random-mutated B2b G11 frames required 1,036,288 B allocated for 386,273 B encoded; not suitable for default capacity mode. All 16 files read back byte-identical. No physical deallocation, transparent legacy compatibility, automatic compaction, multi-shard integration or recoverable inversion yet. Next packed variable extents, fit-first selection and sparse pool cost comparison. No new record or release.

## Packed variable-sized overflow extents

[Implementation, matched measurements and test evidence](packed-extents/README.md); run `sh restore-dependencies.sh` in a disposable repository checkout to restore the existing exact dependencies before checking the archive manifest. Eight-byte aligned packed arena, committed-hole reuse, cost-aware sparse retention, recoverable tail truncation and interior whole-page hole punching. Matched 8.389M B2b G11 random trials: same 253 relocated frames, 386273 B encoded, fixed 1036288 B vs packed 389120 B actual arena (-62.45%), total 1458176 vs 811008 B; cost-aware retention 425984 B total with 997 pending words. Matched localized 196608 flips/48 compactions: packed arena 262144 B vs fixed 524288 B, reversion releases packed arena entirely. Interior reclaim 49152 -> 8192 B with four live frames preserved. 18 full profile/format snapshots, 52 process interruptions on disk/tmpfs, 3 reclamation and 6 rewrite/growth interruptions, four malformed journal rejections and targeted sanitizer checks. 14 new source/evidence files read back byte-identical. No fit-first/global integration or automatic pressure management yet; pool and arena limits remain, sparse groups may delay later candidates. One incomplete fault batch excluded and tmpfs scratch removed. Next automatic compaction and integrated fit-first/packed overflow session, million-flip stress; recoverable physical inversion remains pending. No new capacity or release.

## Automatic compaction and packed global sessions

[Implementation, source, logs and checksums](automatic-compaction/README-auto.md). Dense-first pressure admission with bounded cost-aware/forced maintenance, root-based packed multi-shard router with bounded open sessions. Localized B2b G11 stress: 1,048,576 flip requests, 65,536 distinct words, 8.389M simultaneous bits, 128 maintenance commits, peak pool 8192, peak observed arena 258048 B, final arena zero, 12.854 s, exact snapshots and base hash. Separate random B2b trial: 32,768 requests over 16.777M bits, 15 maintenance commits, backing 794624 -> 2101248 B, 11.331 s, exact snapshots/reopen; longer timed-out attempt excluded and scratch removed. Three admission policy cases, twelve maintenance interruption cases, four mixed-tier shard full snapshots and 508 ordered reads, duplicate/cross-shard rejections and sanitizer-worker repeats passed. Fifteen checkpoint files read back byte-identical. Immutable base, no fit-first integration, global atomicity or recoverable inversion yet; bounded rejection remains necessary. Next journaled physical inversion and unified build/performance qualification. No new capacity or release.

## Recoverable physical inversion — single-shard implementation

[Implementation, tests and checksums](recoverable-inversion/README-inversion.md). Bounded native physical after-images for all six codecs; checksummed intent/redo and monotonic cursor, base/arena/pool phases, compatible packed-reader barrier and explicit resume. 18 full format/profile cases and 18 sanitizer-planner repeats, 24 forced codec sanitizer tests, 50 disk/tmpfs process-death cases plus 4 intent cuts, 6 invalid redo rejections and a valid ZSTD arena-growth preflight rejection passed. Two sequential 1.611B-bit B2b PAIR3 E8 trials, 48 chunks each; native wall 0.305741/0.270391 s, preflight 1.752978/1.831512 s, recoverable run 3.787905/3.576500 s, max live journal 4231679 B, exact native base hashes and zero full-scan/read errors, unchanged base allocation. Recovery path misses performance gate; retain experimental, no full-scale attempt. 23 new files read back byte-identical. Global inversion coordination, reserved workspace, persistent native planner and efficient binary/patch journaling pending. No host power-loss guarantee; ZSTD packed aligned-size changes rejected before intent; no new capacity or release.

## Persistent native inversion planner and binary/patch redo

[Source, raw logs, tests and checksums](inversion-optimization/README-fast.md). Persistent binary native planner, parallel two-worker full complement validation, bounded binary before/after journal; optional sparse changed-span journal validates both reconstructed full image hashes, falls back for dense changes. Final two-seed 1.611B trials: binary 1.673 s mean recovery, 152169055 B cumulative journal, 3173860 B peak; patch 2.184 s, 13049747 B cumulative, 272366 B peak (-91.42% journal payload, +30.56% elapsed). First parallel pair 1.558 s vs historical 3.682 s. Larger two-seed 4.832B trials: native 0.792 s, preflight 2.319 s, binary recovery 4.684 s, 144 chunks each, max journal 3174052 B; exact hashes, full verification, unchanged base allocation. Binary and patch each passed 18 profile/format snapshots, 18 sanitizer-planner repeats, 50 process deaths, 4 intent cuts, 6 malformed/stale rejection cases and ZSTD growth rejection. Patch unit: 27 reconstruction, 17 corruption rejection, bounded span fallback. One incomplete timing trial excluded and scratch reclaimed. Recovery still fails performance gate. Patch reduces journal bytes, not full base writes. No global coordination, dedicated reserve, host-power-loss qualification, new capacity or release. Next global coordinator and reservation, then native recovery path profiling.

## Global recoverable physical inversion coordinator

[Source, tests, logs and checksums](global-inversion/README.md). Global intent bound to manifest, all shard barriers before physical writes, retained local done receipts, monotonic global cursor, idempotent cleanup. Mixed-tier 16.777M full snapshots/double inversion, native sanitizer planner/reader and optional patch repeats passed; 25 coordinator cuts, 5 repeated recovery scenarios, 4 patch-mode cut cases, 7 rejection cases, post-completion cleanup mutation preservation and missing RAM fail-closed tests. Larger 1.611B simultaneous bits, 4 shards, 2 disk/2 tmpfs, B2b modes 4/5 and two frozen seeds: 75735040 B base, 52 chunks, 3172566 B peak live journal, 151522016 B cumulative, 1.133785 s preflight, 3.175199 s recovery vs 0.372860 s native shard wall sum. Four exact native base hashes/full scans, 12 relocated frames, 12 replacement words and 1044 global read complements, zero errors and no new max/OOM events. Aggregate headroom estimate only, not dedicated reservation. Incomplete combined fault batch excluded and its two scratch roots removed; completed separate reruns. No power-loss or cross-shard atomic mutation guarantee; no performance promotion or capacity claim. Next dedicated replay reservation and native transaction path optimization. V53 remains official.

## Physically reserved inversion redo payload

[Implementation, tests, logs and checksums](recovery-reservation/README-reservation.md). Optional physically preallocated 16 MiB reusable slot per shard; synchronized payload and 64-byte checksummed publication marker, operation-bound slot identity and persisted global configuration, explicit release, ordinary binary/patch compatibility. 24 disk/tmpfs process interruption cases with configuration-switch recovery and double full snapshots, 5 invalid reservations rejected before writes, missing/lost global reservation rejection, mixed-tier second-shard interruption, release lifecycle and ordinary-mode regression passed. Four matched 1.611B mixed-tier trials in ordinary/reserved/reserved/ordinary order: unchanged 75,735,040 B base, 52 chunks, 3,172,566 B peak logical journal, ordinary 2.881 s vs reserved 3.060 s mean (+6.21%), exact base hashes, all overlays/pool/1044 reads verified, no new max/OOM events. Four slots consume 64 MiB, 22 would consume 352 MiB; unsuitable for full-scale default. Final memory guard addition followed timing trials and passed repeated interruption/lifecycle/global tests. Payload reservation is not complete ENOSPC-proof recovery; metadata and workspace still require headroom, no power-loss qualification. Next shared per-tier slot, metadata reservation, bounded exhaustion testing, compact resident index and native performance. No new capacity or release.

## Resource optimization batch

[Implementation, reproducible tests and raw evidence](resource-optimization/README-resource.md). Shared 16 MiB journal per filesystem, persisted operation policy/identity, anchor-last barrier cleanup; 15 process interruptions, 3 repeated-death tests, 5 corruption/missing-slot rejections, targeted sanitizer and patch-journal repeats, ordinary mode regression. Actual isolated 32 MiB tmpfs ENOSPC before and after redo publication, production guard rejected undersized FS; test-only override, safe resume after freeing filler, not full-FS forward progress. Compact resident E8 index integrated in native engine/reader/planner, V53 E16 preserved: 18 native and 18 sanitizer five-stage matched profile trials, 6 malformed index types rejected by four binaries. Two 4.832B matched PAIR3 E8 trials, mean old/new five-stage elapsed 6.893/6.720 s, exact hashes, no allocation growth. Actual 17.180B store: index 8 -> 4 MiB, reader/planner startup RSS each reduced 4128 KiB, identical reply hashes. Four 1.611B mixed-tier dedicated/shared/shared/dedicated trials, actual reservation 64 -> 32 MiB, execution mean 3.101/3.053 s, exact native hashes/full scans/overlay/pool/1044 reads, no new max/OOM events. 22-shard projection saves 320 MiB reserve allocation. Million-flip localized regression passed (1,048,576, 128 maintenance commits, 12.328 s), no residual arena. First namespace setup failed on permissions, rerun successful; scratch reclaimed. No new capacity or release. Next performance batch: native journal validation/replay, redundant preflight elimination with safe evidence, access throughput, multi-billion matched benchmarks. Metadata reservation, full-FS forward progress, fit-first integration, cross-shard atomic mutation and host-power-loss remain unqualified. V53 remains official.

## Performance engineering batch

[Implementation, matched benchmarks and test evidence](performance-engineering/README-performance.md). Bulk native frame hex conversion, fixed-length codec preflight validation and direct physical pair-selector inversion with independent exact output verification, persisted global preflight identity reuse under coordinator barrier, optional native bounded index/torn-image validation with Python fallback. Actual matched 1.611B and 4.832B single-shard total inversion 2.557->1.820 s and 7.853->5.207 s; four-shard mixed-tier 1.611B 4.228->2.082 s and 4.832B 12.280->5.911 s including preflight, same journal/physical allocations, exact native base hashes, full scans and overlays/pool/1044 reads. Larger global recovery run still 5.73x native base-only inversion, original performance gate not passed. Actual 4.832B G11 4152 word queries same store ABBA mean 1.241643->0.224751 s, identical hash, not cold-cache. Million localized mutations 12.188->9.465 s; 32768 random mutations 11.055->3.484 s with same storage growth/maintenance and exact snapshots. 18 full profile/format and 18 sanitizer repeats, 24 forced codec sanitizer cases, 50 disk/tmpfs interruption cases, four intent cuts, six invalid redo and ZSTD growth rejection, 15 shared coordinator cuts, three repeated cuts, five shared reservation and seven stale-global rejection cases, one shared patch cut, four fallback repeated-death cases, 5120 native/Python differential tests. Final barrier tightening followed first tests; targeted reruns and larger global benchmark passed. No new capacity/release. Retain candidate for unified qualification; native helper is validation only, not full native transaction execution. Fit-first integration, cross-shard mutation atomicity, metadata exhaustion and power loss remain unqualified. No new max/OOM events in mixed benchmarks. Next explicit release profile, unified correctness/normal-mode comparison and exact placement/capacity qualification.

## Unified qualification and test infrastructure

[Qualification report, implementation, benchmark and infrastructure evidence](unified-qualification/README-unified.md). Generated Golomb-11 lookup tables preserve exact representation; all 32768 run lengths, six matched physical profile tests, six sanitizer repetitions, 18+18 inversion cases, 24 forced codec cases, 28 interruption cuts passed. Two-worker matched 4.832B G11 means 9.153->6.123 s; four-worker optimized G11 mean 5.273 s vs earlier V53 5.648 s. Unified 4.832B G11 12.924->9.758 s, final guarded runner 10.101 s, 259858432 B total file allocation, peak sampled cgroup 948375552 B; 4000 global flips, 8096 API reads per pass, both native full scans and physical inversion, zero new max/OOM events. Exact size-only 170470 groups, native model ceiling 710.498B G11, unified-current 692.643B; hypothetical tier-specific guard 701.896B. No full-scale capacity attempt, current unified 710B deficit 812453888 B tmpfs and 379428864 B cgroup; no guard reduction. Resource telemetry and incremental build, stable environment, source/binary/config fingerprints, per-case atomic checkpoint, corruption rerun, timeout cleanup and cache resume passed; 0.63 s cached smoke suite. Complete raw sizing rows and full placement in standalone archive, repo has exact hashes, summary and range logs. V53 remains official; no new tag. Next bound actual workspace and per-tier allowances before fresh guarded capacity gate; recovery performance target still unmet.

## Capacity and memory optimization

[Implementation, reproduction and evidence](capacity-optimization/README-capacity.md). Tier-aware filesystem floors (1 GiB disk, positively identified tmpfs 512 MiB, independent cgroup 512 MiB unchanged), completed aligned 16 MiB disk cache windows, bounded global inversion progress including replay commit accounting, guarded staged qualification. Actual 17.180B single-disk-shard preflight additional sampled cgroup peak 810,459,136 -> 42,743,808 B (-94.73%) after ineffective small-range eviction was rejected. Actual 67,511,517,184 simultaneous B2b G11 bits in three shards, 50,331,648,000 RAM bits, base 3,159,674,880 B, 4000 flips, 8096 API reads/pass, six full scans, 2012 physical inversion commits in five reopened slices, 113.119 s summed monitored phases, peak sampled cgroup 3,177,103,360 B, peak RSS 133,148,672 B, min tmpfs 745,865,216 B, no new max/OOM events, payload reclaimed. 18 format/profile cases, 15 shared interruption cases, four budgeted reopen/death tests, tier boundary tests passed. Final replay-budget correction after large run; budget-specific tests passed. Exact fresh placement with unchanged 1100 MiB operating envelope plus 64 KiB/shard allocation slop: old unified ceiling 692.329B -> tier-aware 701.581B modeled; 710B unified still short 290,242,560 B tmpfs and 394,088,448 B cgroup. No full-scale attempt or new record. 53 new files and standalone 250-file archive; raw prior exact sizing rows/full placement in archive. Recheck full-run admission; target conservative unified qualification near 700B or further actual savings for 710B. No host durability or full ENOSPC guarantee. V53 remains official.
