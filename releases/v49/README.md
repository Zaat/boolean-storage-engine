# V49 — bounded parallel scaling and 50B secondary record

## Decision and goal alignment

Pre-test rationale and promotion criteria in decision.md. Primary B1 official capacity unchanged: 375,004,332,032 bits, 99.735194689% of 376B (gap 995,667,968), 93.751083008% of 400B (gap 24,995,667,968). V49 is not a native V34 integration. Current sandbox direct GitHub DNS still fails (native-access.txt); exact V34 archive is required through a supported upload. Do not substitute V25 or a reconstructed source. No external compute or personal devices accessed.

Fresh exact scalar planner for rounded 376,002,576,384 B1 bits: payload 35,803,180,976 bytes. Disk available 32,027,975,680 B; memory.max 4,294,967,296 B; memory.current 503,848,960 B. With 16 MiB workspace, disk and RAM pool budgets included, deficit 2,487,296 B at zero additional reserves; 36,033,536 B at 16 MiB reserve per tier; 69,583,872 B at 32 MiB; 136,692,736 B at 64 MiB. All NO_GO. Modeled maximum at 16 MiB reserves per tier 375,620,894,720 bits, not a verified safe capacity; no near-limit attempt. Snapshot varies, planner not a native peak validation. Preserve primary record and exact graduation rule.

## Implementation and causal hypothesis

Same V48 run6/legacy/raw/Zstd format, frozen generator and 4 KiB microblocks; no new codec. Per-worker thread-local scratch and codec contexts, group at existing 512 KiB generation boundaries. OpenMP ordered commit assigns offsets and writes contiguous encoded extents; parallel scans operate on disjoint groups, read-only shared index and replacement pool, lower-bound search for assigned mutations and sampled reads, exact reductions. Grouped read includes padding. Init and verification parallelized; inversion, mutations, random point queries and oracle generation remain serial. No extra authoritative copy, no generator used for reads/mutations/inversion. Physical inversion flips every stored run's explicit value; existing index/pool reload and full verification retained. No crash atomicity or sustained mutation guarantee beyond existing bounded pool. No B1 native default change.

## Matched evaluation

Two frozen seeds, 4,831,838,208 bits per run, one reversed-order set per seed; original V48 binary and new 1/2/4 worker modes, same full protocol. Counterbalance is two sets, not repeated many times per seed; timings exploratory. All eight matched trials passed. 

| Workers | Seed 0 wall s | Seed 0xD1B54A32D192ED03 wall s | Mean s | Maximum process RSS KiB |
|---|---:|---:|---:|---:|
| V48 original | 10.72 | 10.73 | 10.725 | 4352 |
| V49 1 | 11.16 | 10.54 | 10.85 | 4736 |
| V49 2 | 6.54 | 6.16 | 6.35 | 5548 |
| V49 4 | 4.24 | 4.08 | 4.16 | 6952 |

Four workers 2.578x faster, 61.21% less elapsed, no allocation change vs matched baseline (seed 0 total 263,081,984 B; seed 1 total 263,053,312 B). Extra peak RSS 2,600 KiB comparing maxima, below 32 MiB limit. Single worker grouping by itself slightly slower. Promotion targets >=25% lower wall, <=1% allocation growth, zero mismatches met. Five sanitizer full trials (raw/legacy/B2b/B2c/B3, 4 workers) and one smoke pass. No thread-sanitizer claim; explicit per-thread ownership and read-only pool reviewed.

## New fully verified B2b record

50,000,297,984 bits (11921 frozen 512 KiB generation blocks; 1,525,888 stored 4 KiB extents), seed 0, 4 workers, all RUN6. Previous B2b verified 4,831,838,208, delta 45,168,459,776 bits, 10.3481x; 12.500074496% of separate secondary 400B target. B3 remains 4.83B, B4 independent real data not tested. No substitution for B1 or graduation. 

- 2,721,566,720 B allocated base, 65,536 B pool, total 2,721,632,256 B; 43.5459% of raw. No base growth. Entire dataset present simultaneously. 4,000 flips, 52,000 sampled/modified-word checks and 4,096 extra random reads per orientation, both full scans, reopen and pool reload, physical inversion. Zero errors. 14.089919 s init, 0.037072 s mutate, 5.327768/5.450186 s scans, 1.521064 s inversion, total 30.31 s wall vs 43.05 s predicted from small run. RSS 28,500 KiB (27.83 MiB). 120 s hard guard, 128 MiB cgroup guard, 1 GiB disk guard. Supervisor exit 0, no new oom or memory.max events, cleanup true. Peak sampled cgroup usage 3,416,821,760 B, includes file cache; minimum disk available 29,305,696,256 B. Final disk recovered apart from small evidence files. No authoritative capacity counted from page cache. Monitor raw file has NUL holes and incomplete time-series (observed while tool exported live snapshots); preserve raw locally, provide only intact lines in text archive; supervisor's independent running peak and exit summary retained. Do not claim complete continuous monitoring trace.
- All 15 full trials (8 matched + 5 sanitizer + 1 smoke + 1 record) completed; 60,000 flips, 1,682,880 sampled/modified/extra random word checks. No new OOM events. Cleanup verified. 

## Next gate: prioritize actual bottlenecks

B1 primary: retrieve exact V34 source ZIP from GitHub through supported upload, verify blob hashes, build portable fallback and validate native small scale. Reassess legitimate resource savings, no near-limit run before actual tier-specific margins and whole-protocol time verified. If same-envelope barrier persists, ask separately before any zero-cost alternate compute. No system service changes, quota circumvention or personal-device use.

B2b: linear model from 50B: 21.77 GB backing and 242.48 s (~4.04 min) wall at 400B; not a capacity or runtime guarantee. Large run exceeds cache-resident regime, so 50B scaling may be optimistic. Actual cgroup usage 3.42 GB despite ~28 MiB RSS; measure bounded page-cache behavior (e.g. chunked sync and fadvise on own files or existing direct I/O path), preserve true physical writes and full validation, verify throughput at useful larger size only after resource/time guards. Do not simply multiply worker count or optimize further compression (backing modeled sufficient). Aim to remove cache/streaming bottleneck and then consider an intermediate 100B/200B trial. No 400B run attempted. No arbitrary version bump. V49 accepts four-worker option for B2b and leaves one-worker and V48 fallback available.
