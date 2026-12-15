# Release progress scorecard — V55

Updated 2026-12-15 (V55 completed run on 2026-12-05; publication). This ledger is mandatory for every subsequent release. Keep the scorecard and roadmap in the release branch inherited by the next version; do not silently substitute a different workload or environment. See [roadmap](ROADMAP.md) and [frozen benchmark suite](BENCHMARK_SUITE.md).

## Overall verified capacity — all workloads

**750,000,275,456 simultaneously stored, individually addressable and fully verified Booleans (V55, B2b, hybrid disk/RAM).** This is the engine's highest verified capacity across eligible workloads, not a sum. It exceeds V54 by 34,997,272,576 bits (4.8947%) and the V34 overall record by 374,995,943,424 bits. Capacity is distribution-dependent: no equivalent capacity claim for independent random data or B1.

## Original B1 benchmark and graduation goal

- B1 record: **375,004,332,032** simultaneously stored and fully verified Booleans (V34, original constrained Linux sandbox).
- Intermediate milestone: 376,000,000,000; 99.735194689% complete; remaining 995,667,968.
- Primary graduation goal: 400,000,000,000; 93.751083008% complete; remaining 24,995,667,968.
- Current numbered release V55; 44 version increments until V99. After V99, transition to 1.0 only if the original B1 400B goal is fully verified; otherwise continue experimental development. Record environment independently; alternative workloads cannot automatically qualify.
- B1 record unchanged since V34; overall capacity has increased substantially on B2b. Keep both tracks distinct.

## Release-by-release ledger

The **new overall record** column reports only releases that increased the all-workload high-water mark. A dash means the previous overall record stands, not that the release had no verified results. The release-specific evidence column records actual achieved test sizes where documented, including smaller trials, incomplete attempts (explicitly marked), and engineering improvements. B1 remains at the V34 record throughout this ledger. Only complete simultaneous storage, mutation, physical inversion and verification qualify for an overall capacity record.

| Release | New overall record (bits) | Record workload | Release-specific progress / evidence |
|---|---:|---|---|
| V34 | **375,004,332,032** | B1 hybrid | Full native physical capacity, mutation, inversion and verification |
| V35 | — | — | Standalone SIMD verifier; 2.35x end-to-end read verification in its matched probe |
| V36 | — | — | Partial read probe; 96% less submitted read traffic |
| V37 | — | — | Exact capacity preflight, no full attempt |
| V38 | — | — | Unauthorized personal-device experiment, excluded; excluded from all records |
| V39 | — | — | Exception codec; 99.5% lower modeled live mutation growth, sequential probe |
| V40 | — | — | Zero relocations; 99.68% less incremental disk allocation, 17.18B matched probe |
| V41 | — | — | Bounded I/O, 87.6% lower sampled extra cgroup peak mainly due to cache; 17.18B |
| V42 | — | — | 375050469376 B1 materialized and fully verified pre-inversion; final inversion/readback incomplete; incomplete, not a record |
| V43 | — | — | 375054663680 B1 materialized; guard stopped during first scan; ~2.8x observed initialization speed; incomplete, not a record |
| V44 | — | — | ~99.2% less decoded verification scratch; speed variable; capacity gate not fit |
| V45 | — | — | 1.56x matched scan throughput, 2.17 MB disk cleanup; budget still short |
| V46 | — | — | Frozen benchmark expansion; 11 trials pass at 268435456 bits each |
| V47 | — | — | Adaptive microblocks; B2b 55.55% less allocated backing vs matched baseline at 64 KiB; B1 small blocks regress; two secondary scale trials at 4831838208 |
| V48 | — | — | Native recovery blocked; exact 376B preflight NO_GO; B2b optional run6 reduces matched 4.83B wall time 51.1%, backing 7.96%, all verification passed |
| V49 | — | — | Primary planner NO_GO; 4 workers 2.58x faster at 4.83B; fully verified B2b 50000297984 bits in 30.31 s; B2b record, below overall B1 record |
| V50 | **400,002,383,872** | B2b disk | B1 planner NO_GO; B2b 400002383872 bits physically stored, 40/40 stages, full inversion and scans, zero errors |
| V51 | **567,720,017,920** | B2b disk | B2b 567720017920 bits, 52/52 stages, 30.902 GB actual backing, zero errors |
| V52 | **600,003,575,808** | B2b hybrid | B2b hybrid 600003575808 bits, 56/56 recorded stages, 32.659 GB backing, zero errors |
| V53 | **700,004,171,776** | B2b hybrid | B2b hybrid 700004171776, 110/110 stages, 33.235 GB backing, zero errors; 650B and 700B milestones |
| V54 | **715,003,002,880** | B2b hybrid | Q4; 179/179 stages, 46 full scans, 21,309 physical inversion commits, 32.100 GB actual backing; zero errors |
| V55 | **750,000,275,456** | B2b hybrid | Q32; 183/183 stages, 46 full scans, 11,177 physical inversion commits, 32.389 GB actual backing; zero errors |

Historical records are carried forward, not claimed to be rerun at every release. Earlier speed claims refer to documented matched probes, not universal engine speed. See [release history](../CHANGELOG.md) and the [release archives](../releases/). V45 full archive transfer was blocked; README and local archive exist. V47 source is verified in GitHub.

## Workload-specific records

Fully verified maximum observed test scale in the frozen suite, not extrapolated capacity. Separate records per profile, seed and environment. B2/B3 are synthetic correlated/mixed workloads, not independent real data. B1 and B2b are also listed above; the rows here distinguish profile-specific results.

| Profile | Largest complete trial to date | % of 400B (illustrative secondary scale milestone) | Status |
|---|---:|---:|---|
| B1 original workload | 375004332032 | 93.7511 | V34, original constrained sandbox; graduation goal remains 400B |
| B0 independent random | 268435456 | 0.0671 | Screening |
| B2a weak correlation | 268435456 | 0.0671 | Screening |
| B2b moderate correlation | 750000275456 | 187.5001 | V55 seed 0, 21 disk + 2 RAM shards, full protocol; V51 disk-only 567720017920 |
| B2c strong correlation | 268435456 | 0.0671 | Screening |
| B3 mixed density | 4831838208 | 1.2080 | V47, seed 0, 4 KiB adaptive |
| B4 actual independent datasets | Bounded pilot, 3,114,148 unpadded bytes across four fixtures | N/A | V55: executable bytes, text, compressed text, independent random fixture separately identified; mutation, relocation, double inversion and readback passed; no aggregate capacity record |

V47 estimates (not records): B2b 23.66 GB and B3 26.23 GB allocated at 400B, extrapolated from seed-0 larger trials; no full-scale time/peak verification. V47 B1 geometry at 512 KiB remains more efficient than smaller tested geometries. Do not label synthetic profiles as actual real-world data.

## Mandatory release report (copy and fill every version)

1. **Overall capacity and original B1 benchmark:** release/version; prior overall record, new overall record (or unchanged), exact delta and record-setting profile/seed/environment; largest completed simultaneous trial for this release (not a carried-forward record); prior official B1 record, new fully verified B1 record (or unchanged); exact delta; percentages and remaining bits to 376B and 400B; current environment label and actual resource preflight if measured. If not measured, say not measured; do not recycle old snapshots as current. Separate constrained record from authorized alternative environment.
2. **Attempt status:** not attempted / budget blocked / incomplete / fully verified. Record maximum physically materialized and exact completed validation stages separately. No official record from a partial scan, sequential blocks, projections, or generator-backed values.
3. **Workload-specific tracks:** actual verified sizes per profile and seed, allocation including all metadata/reserves, estimated 400B backing clearly labeled, and change versus same baseline. Include real-data status.
4. **Engineering progress:** matched end-to-end time and phase timings, random reads/mutations, physical inversion, bytes allocated/submitted, peak RSS/cgroup, correctness, regressions and limits. Distinguish direct gains from indirect prerequisites; report when a change is optional/rejected. No misleading composite percentage for overall project.
5. **Roadmap alignment:** identify primary bottleneck addressed, exit criterion met or not, remaining blockers, next highest-value task; explicitly explain secondary work's connection to the project goal. If three successive releases leave B1 capacity unchanged, explicitly reassess the primary bottleneck before another optimization series (already triggered as of V47). Do not keep adding versions without useful evidence.
6. **Preservation:** commit exact source, tests, logs, hashes and updated scorecard/roadmap in the active release branch; stable main remains unchanged until review. Link archive/commit and disclose incomplete transfer or integration. Report cleanup, OOM/ENOSPC and device/environment restrictions.

## Next decision gate

- Primary B1 lane: preserve and restore the fastest verified V34 native reference; refresh resource preflight in the current sandbox, account for CPU/ISA changes (V46/47 AVX2 rather than historical AVX-512), quantify remaining deficit and find actual storage savings or legitimately available backing. Do not retry near-capacity runs without meaningful measured resource or end-to-end time improvement and guards.
- Secondary lane V48: fast specialized transition/local-density codec against frozen V46 data and V47 reference. Keep existing 512 KiB B1 path if not improved. Require physical inversion, arbitrary point updates, full verification and matched whole-protocol time. Prioritize a measurable compression/speed tradeoff that reduces projected full-scale runtime and/or storage; don't redesign solely for a new version.
- B4: independent datasets with declared universes, provenance, checksums, no padding/repetition. No claim of real-world representativeness until evaluated.
- Plan a guarded larger secondary capacity attempt when measured throughput and footprint permit; report separately from B1. Revisit authorized zero-cost alternate environments only after the sandbox-first path is genuinely blocked and separately approved; no Newt or other personal-device workloads.

No benchmark or implementation changes in this scorecard update.

## V48 decision outcome

Primary capacity unchanged; exact source recovery incomplete. Fresh exact planner: 376B short by 49,349,632 bytes with 16 MiB per-tier reserve, 150,008,832 with 64 MiB each. Do not run a predictably failed capacity test. B2b optional run6 passes predeclared promotion target, 22.22 -> 10.87 s matched full wall time and 285,847,552 -> 263,081,984 allocated bytes at 4.83B; 400B projection 21.78 GB and ~15 min, not a verified record. Next P0 exact V34 archive recovery/build and resource audit; ask separately before alternate compute; P1 bounded throughput work or useful intermediate secondary scale when actual run budget permits. B4 remains pending. See [V48 evidence](../releases/v48/README.md). No personal device access.

## V49 decision outcome

Primary capacity unchanged; exact planner NO_GO for 376B, deficit 2,487,296 B at zero additional reserves, 36,033,536 B at 16 MiB per tier, 136,692,736 B at 64 MiB per tier. V34 native source transfer still blocked. B2b 50,000,297,984 fully verified bits, delta +45,168,459,776, 12.5001% of secondary 400B; 30.31 s whole wall, 2,721,632,256 B allocated, 28,500 KiB RSS, 3,416,821,760 B sampled peak cgroup including file cache, zero errors and no new OOM, cleanup true. Four-worker matched 4.83B trials 61.2% lower elapsed, no allocation growth. Model 400B ~21.77 GB and 242.5 s, not verified; cache-resident scaling may be optimistic. Next P0 recover exact V34 archive, hash validation/build; P1 prove bounded-cache streaming before larger secondary run. B4 pending. Full V49 archive created locally; Library reference visibility prevented complete GitHub source transfer. GitHub release notes and roadmap only; do not claim full source published. See [V49 summary](../releases/v49/README.md).

## V50 outcome

Secondary B2b increased by 350,002,085,888 bits (8× V49). 21,772,369,920 B allocated; 390.84 s summed stage time, peak sampled cgroup 1,587,732,480 B, zero verification errors/new OOM. Primary B1 unchanged: exact rounded 376B deficit 14,582,784 B at zero reserves, 48,133,120 B at 16 MiB/tier. Exact V34 source recovery remains unresolved. B2b estimated ceiling ~568.7B with 1 GiB disk reserve, not verified. Next evaluate native manifest and interruption handling, end-to-end global API and maximum capacity only after fresh preflight; preserve clean checkpoint. B4 still pending. No change to V99 graduation rule or personal-device limits. [V50](../releases/v50/README.md).

### Publication reconciliation

V49 and V50 full archives now published in the V50 branch; 165 exact Git hashes verified. Previous V49 transfer warning is historical. V50 fresh two-shard smoke passed. The original native V34 reference remains on main. Earlier experimental branches and tags are preserved; V45 binary archive transfer remains an outstanding historical limitation. No payload dataset uploaded.

## V51 outcome

B2b +167,717,634,048 bits (+41.93%); 567,720,017,920 fully verified, 141.9300% of secondary 400B. Actual allocation 30,901,514,240 B, 343.446 s summed stages excluding V50 initialization, peak sampled cgroup 2,406,731,776 B; minimum free disk 1,125,117,952 B. No errors/OOM. Residual estimate above 1 GiB reserve ~0.94B; not useful to chase. Original B1 remains 375,004,332,032 (99.7352% of 376B, 93.7511% of 400B); no new B1 allocation while retained checkpoint occupies disk. Native recovery and independent B4 pending. Next decision: persistent API and interruption handling, or a measured capacity improvement through a new RAM tier/codec only if justified; no double counting cache or unapproved device/compute. [Evidence](../releases/v51/README.md). Full archive 120 files verified.

## Next target — 600B B2b

V51 verified 567,720,017,920 / 600,000,000,000 = 94.620003%; remaining 32,279,982,080. [Feasibility gate](600B_FEASIBILITY.md): exact size-only test and small mixed-tier protocol passed, full attempt conditional on all-phase memory and correctness gates. No new version or record. Keep disk-only and hybrid records labeled separately and original B1 graduation unchanged.

## V52 outcome — 600B achieved

600,003,575,808 B2b bits / 600,000,000,000 = 100.000596%; exceeded goal by 3,575,808 bits. Delta +32,283,557,888 bits (+5.6865%). Disk-only historical record V51 567,720,017,920. Actual disk/RAM allocated 30,901,538,816 / 1,757,237,248 B. Total 32,658,776,064 B. 56/56 recorded stages, both full scans, actual inversion, 4,000 new flips, three mutation histories (12,000 requests), independent 10,609 replacement-address audit, zero errors/OOM/max increments. Peak sampled cgroup 2,607,435,776 B; min disk 1,123,647,488 B full-scale. 555.077 s summed successful stages, excludes gaps and read-only timeout retry overhead. V51 checkpoint extended in place; volatile RAM tier and no crash atomicity. No original B1 attempt or graduation change. Full 141-file Git archive verified. No further capacity target set without feasibility decision. [Evidence](../releases/v52/README.md).

## V52 commemoration and next feasibility gate

600B B2b achieved; 650B candidate 92.308242432% complete (49,996,424,192 remaining); 700B stretch 85.714796544% (99,996,424,192 remaining). Both are proposals, not new verified records. Current RUN6 modeled ceiling 622.053B. Sampled Rice3 single-run / paired-run padded extent+index ratios 41.213246% / 38.085351% on live values; projected 650B single 33.486 GB, 700B paired 33.325 GB, combined guarded budget 33.859 GB based on V52 operational charge. Migration, actual per-tier budgets and integrated protocol unresolved. [Evidence](../research/v52-650-700/README.md). No release number increment; V52 checkpoint unmodified; B1 unchanged.

### V53 design gate (no release)

[Design and recovery prototype](../research/v53-design/README.md): 650B rounded 650003873792, 700B rounded 700004171776; projected paired backing 30.945/33.325 GB; 2.914/0.534 GB modeled combined margin before integration. 22 small synthetic redo compaction cases passed, including 10 process-interruption points per tier. Not a real codec migration or a durability guarantee. V52 retained allocation verified by stat, no payload writes. Next actual paired codec and migration fault injection, exact per-tier plan, separately reviewed live conversion gate. No new numbered release or B1 change.

### V53 integrated engineering evidence — pre-release

53 archived files. 4.831838208B matched B2b trials: mean backing 263,067,648 -> 229,474,304 B (-12.7698%); elapsed 8.1302 -> 10.5307 s (+29.53%). 30 conversion cases, nine fault cases, four-history mixed-tier and sanitizer passes; actual 4.83B migration reclaimed 33,603,584 B. Previous 600B files absent after sandbox reset, historical verified record unchanged. 650B projected 30.871 GB, 700B 33.245 GB. Next exact fresh sizing and safe tier placement, not live migration. No new release or capacity record.

### V53 extended candidate (no release)

Exact sizing of rounded 650/700B: padded extents + index 30,860,676,576 / 33,234,598,672 bytes; conservative full backing 30,862,094,336 / 33,236,086,784 bytes. Held-RAM qualification: 84,888,518,656 bits simultaneously stored and fully verified in 3 noncontiguous proposed 700B ranges, 15/15 stages, 4,030,386,176 B actual backing, 2,437,259,264 B RAM tier, 3,101,425,664 B sampled peak cgroup; no errors/OOM, cleaned up. No new all-time record. 650B goal 92.3082%, 700B stretch 85.7148%; both prospective. Matched 4.83B stage sum reduced 20.68%, byte-identical backing. 15,039 global stored-value queries passed. [Evidence](../research/v53-extended/README.md). Exact source, concise evidence and raw CSV digests in GitHub; complete raw per-group rows in separate archive. V52 current, original B1 unchanged.

## V53 outcome — 700B achieved

700,004,171,776 B2b bits (100.000596% of 700B, exceeds target by 4,171,776 bits); +100,000,595,968 (+16.6667%) vs V52. Actual backing 33,234,812,928 B (37.982417% of raw), disk 30,795,567,104 B and RAM 2,439,245,824 B. 110/110 stages, 4,000 flips, 3,999 distinct replacement words, 48k sampled + 4,096 random reads per orientation, both full scans and physical inversion. 773.359 s summed stage time, 3,104,251,904 B peak sampled cgroup, 1,224,982,528 B minimum free disk. No new max/OOM or errors. Exact source and 255 release files verified; no live migration of lost V52 checkpoint. Prior matched 12.77% allocation saving and byte-identical optimization retained, independent read and tested RUN6 migration features included. Current checkpoint retained at run completion; volatile RAM and sandbox reset risks. Original B1 unchanged, B4 independent corpus pending. No further target without feasibility review. [Release](../releases/v53/README.md).

## V55 outcome — 750B achieved

**750,000,275,456 B2b Booleans fully verified** (+4.8947% vs V54), frozen seed 0, 21 disk + 2 authoritative tmpfs shards. Q32 mode 7 uses one explicit physical polarity selector per 32 alternating maximal runs; native sparse journal encoding/decoding, 2,048-frame transactions and four planner workers. 183/183 stages, 46 full shard scans, 4,000 mutation requests, 11,177 recoverable physical inversion commits, 32,388,567,040 B total backing, 3,173,101,568 B peak sampled cgroup, zero verification errors or new max/OOM events. B1 remains 375,004,332,032 (V34); disk-only B2b remains 567,720,017,920 (V51). No general power-loss or full-filesystem forward-progress guarantee. Total raw equivalent 93,750,034,432 B, 34.5478% backing/raw. Monitored phase sum 954.931 s, physical inversion 454.572 s, submitted journal payload 577,303,855 B, peak individual journal 51,820 B. Fresh release packaging smoke passed 33,554,432 bits. The original B1 model estimates 38.09 GB for 400B against a 34.11 GB optimistic guarded budget; no new B1 record. The initial B4 pilot and simulated ENOSPC tests passed; broader B4, actual filesystem exhaustion and power-loss durability remain open. [Source and complete evidence](../releases/v55/README.md). Next numbered release needs a measured feasibility decision, not an automatic capacity escalation.

## V54 outcome — 715B achieved

**715,003,002,880 B2b Booleans fully verified** (+2.142677% vs V53). Q4 explicit four-run selectors, optimized G11 lengths, E8 resident index, packed relocations, automatic compaction, shared reserved redo, resumable global preflight and inversion, bounded cache windows and resource-monitored runner. 23 shards; 179/179 stages, 46 scans, 4,000 flips, 21,309 physical inversion commits, 32,100,339,712 bytes backing, 2,903,498,752 bytes peak sampled cgroup; zero errors and new max/OOM events. Original B1 unchanged. No host-power-loss or full-ENOSPC guarantee; recovery performance gate remains unmet. Full monitored phase time 1,199.190 s (not directly comparable with the non-recoverable V53 protocol). Original 715B run retained its payload at final verification, but the sandbox subsequently reset; no live payload remains. The 183 release files and 3 graphics were recovered and verified against their original Git blob hashes, 182 release manifest checks passed, and all 719 raw evidence files and 179 stage receipts were restored and checked. [Release](../releases/v54/README.md). B1 remains blocked; independent B4 datasets remain pending. Do not attempt a new capacity record until measured feasibility and a new resource budget justify it.
