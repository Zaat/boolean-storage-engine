# Roadmap — V55 outcome and historical decisions

[Overview](../README.md) · [Architecture](ARCHITECTURE.md) · [Benchmarks](BENCHMARKS.md) · [Research and decision evidence](CAPACITY_RESEARCH.md)

## Current decision gate — V55 (2026-12-15)

**750,000,275,456 B2b Booleans fully verified** (+4.8947% vs V54), frozen seed 0, 21 disk + 2 authoritative tmpfs shards. Q32 mode 7 uses one explicit physical polarity selector per 32 alternating maximal runs; native sparse journal encoding/decoding, 2,048-frame transactions and four planner workers. 183/183 stages, 46 full shard scans, 4,000 mutation requests, 11,177 recoverable physical inversion commits, 32,388,567,040 B total backing, 3,173,101,568 B peak sampled cgroup, zero verification errors or new max/OOM events. B1 remains 375,004,332,032 (V34); disk-only B2b remains 567,720,017,920 (V51). No general power-loss or full-filesystem forward-progress guarantee.

V55 achieved the approved 750B milestone on 2026-12-05. Next decision: first recover the exact original V34 B1 baseline and quantify the 400B resource gap; independent-word entropy model suggests conventional compression alone cannot bridge it. Expand the provenance-checked B4 pilot to sustained arbitrary-data mutations and mixed extents; assess real filesystem exhaustion and disk-only metadata durability independently of volatile RAM. Profile remaining inversion/planner and verification overhead, and compare density-aware transaction limits (2,048 preferred, 4,096 bounded-qualified but not at full capacity). No automatic 800B or 1T commitment: require exact sizing, fresh resource admission and a meaningful measured gain. Preserve B1 graduation rule and stable native reference. Filesystem prototype remains separate. [V55 evidence](../releases/v55/README.md).

## Historical decision gate — V54 (2026-11-28)

**715,003,002,880 B2b Booleans fully verified** (+2.142677% vs V53). Q4 explicit four-run selectors, optimized G11 lengths, E8 resident index, packed relocations, automatic compaction, shared reserved redo, resumable global preflight and inversion, bounded cache windows and resource-monitored runner. 23 shards; 179/179 stages, 46 scans, 4,000 flips, 21,309 physical inversion commits, 32,100,339,712 bytes backing, 2,903,498,752 bytes peak sampled cgroup; zero errors and new max/OOM events. Original B1 unchanged. No host-power-loss or full-ENOSPC guarantee; recovery performance gate remains unmet.

V54 has completed the 715B goal. The next numbered release requires a new measured feasibility decision; no automatic stretch target. Reassess original B1 capacity and independent real-data B4, remaining recoverable inversion overhead and metadata durability before expanding scope. Preserve the stable native reference and original B1 graduation rule. The optional BSE filesystem idea is a separate research lane: no implementation or mount yet. See [V54 evidence](../releases/v54/README.md).

## Historical roadmap — V53 onward (2026-11-24)

### Completed capacity target: 600B (B2b) — historical feasibility

User-approved target, not a new release. [Measured feasibility review](600B_FEASIBILITY.md): exact incremental backing 1,757,232,208 B before pool, disk-only budget insufficient. RAM-backed shard route is plausible; small mixed-tier protocol and read-only lower-memory full-shard scan passed. Full-scale unchanged V51 is NO_GO. Validate three mutation histories and bounded memory across every phase before allocating; 512 MiB RAM and 1 GiB disk guards. Partial RAM volatility is explicit. Original B1 goal unchanged. No V52 until engineering gates pass.

**Read [the mandatory release progress scorecard](PROGRESS.md) first.** It records exact verified capacity, distances to 376B and 400B, partial attempts, separate benchmark profiles and required release acceptance checks. Append a row and update this roadmap at every release, even when the primary record is unchanged. Preserve the original B1 benchmark and the V99 -> 1.0 rule.

Current official B1 record: 375,004,332,032 bits; 99.7352% of 376B, 93.7511% of 400B. V42 and V43 materialized slightly more but did not complete the full protocol. V46/47 broadened the benchmark and demonstrated real compression improvements on synthetic B2/B3, not a primary record. B4 independent datasets pending. The historical plan below is retained as decision evidence, not a claim that its numbered stages were completed. This active section supersedes its version assignments and conflicting parallel-cloud priorities.

| Priority | Work | Acceptance gate |
|---|---|---|
| P0 | Primary B1 capacity and reliability | Reassess plateau; recover exact native baseline, fresh resource/ISA audit, quantify 376B deficit, compare actual overhead against V34; meaningful measured gain before another full attempt |
| P1 | V48 fast transition/local-density representation | Matched frozen B2/B3 vs V47; full physical verification, materially better compression/runtime trade-off; B1 no regression |
| P1 | Secondary large-capacity validation | Guarded progressive scale once throughput and backing fit; separate profile/seed/environment records, no synthetic benchmark substitution |
| P1 | Independent B4 corpus | Actual data provenance, declared universe, checksums, fixed ordering and full verification; no repetitions or padding to inflate capacity |
| P2 | Native integration and sustained mutations | Preserve fast paths, bounded replacement-pool behavior, exact source, format validation; no crash atomicity claim |
| Deferred | Authorized zero-cost alternative environment for original 400B | Only after sandbox-first blocker documented and separate approval/free-only verification; no paid provisioning or personal devices |

Current next gate: V53 completed 700B. Preserve the exact verified evidence and clean checkpoint; assess persistent global API and interruption recovery, independent real data, original B1 feasibility or further capacity only after a fresh measured decision. No automatic target or artificial version increments. Original B1 graduation unchanged. No Newt testing.


### Mandatory pre-release decision review (V48 onward)

See [V48 decision review](V48_DECISION.md) for the current measured capacity deficit, prioritized gates, expected benefits, stop criteria and lessons. P0 exact native B1 recovery and capacity/time feasibility first; V48 transition/run-codec candidate is conditional secondary work, not a primary capacity claim. Before each new release document a causal hypothesis, quantified expected benefit, current bottleneck, cheaper alternatives, bounded resource/time budget, correctness and promotion criteria. Afterward compare expected and observed, record failures and accept/optional/reject decision, update PROGRESS.md and carry lessons forward. No automatic version bump for paperwork, no arbitrary optimization series. Reassess primary bottleneck each release while stalled. No change to 1.0 graduation or device restrictions.

### V48 execution outcome and next gate

[Actual V48 evidence](../releases/v48/README.md) records Stage A blocked (older V25 checkout differs from exact V34; sandbox GitHub DNS unavailable), Stage B NO_GO at every reserve setting, Stage C accepted as optional secondary mode (51.1% lower matched full wall time, 7.96% lower allocation at 4.83B, zero verification errors). B1 official record unchanged. Prioritize exact V34 recovery and portable native build; obtain exact archive via supported upload, verify source hashes. No near-limit run until integrated measured resource and runtime guards pass. For secondary B2b, estimated 400B wall time ~15 minutes, ~21.78 GB backing, not a record; target useful progressive capacity after bounded parallelism/time-budget evaluation. Keep B1 default, independent real data pending, no personal devices, no external provision without explicit approval. Do not blindly implement more codecs. V48 acceptance rationale and negative findings stay in release evidence.

### V49 outcome and next gate

[V49 summary](../releases/v49/README.md): B2b 50,000,297,984 fully verified bits (12.5001% of secondary 400B), 30.31 s and 2.722 GB actual backing. Four workers reduce matched 4.83B whole wall by 61.2%. Primary B1 unchanged, 376B NO_GO at every reserve level; exact V34 source ZIP still needed. Full V49 local source archive exists, GitHub source transfer pending due Library visibility error. Recover archives before proceeding. Next secondary bottleneck cgroup page cache and streaming beyond cache-resident scale: prove bounded I/O on own files and measure complete-protocol throughput, then consider 100B/200B only with actual safe budget. 400B model 21.77 GB / 242.5 s, not guaranteed. No further codec redesign without evidence, no personal device or unapproved external compute. B4 independent data pending. Mandatory decision review remains.

### V50 outcome — next decision gate

B2b secondary 400B milestone verified: 400,002,383,872 simultaneously stored bits, 21.772 GB backing, all 40 stages passed. Original B1 375.004B unchanged; exact 376B planner remains NO_GO. Prioritize exact native recovery and primary backing feasibility. Next evaluate persistent native manifest and journal (SQLite optional only), global API and cross-shard operation/inversion recovery, bounded-cache performance beyond 400B. Estimated ~568.7B disk-only ceiling is not a record; remeasure guards before expanding. Preserve the verified checkpoint until a deliberate retention decision. Independent B4 remains pending. No personal-device or unapproved external compute. No automatic full-size tests, no synthetic substitution for graduation.

### V51 outcome — next decision gate

B2b 567,720,017,920 fully verified (+41.93%), 30.902 GB allocated, 52/52 stages, minimum disk free 1.125 GB. This is the guarded disk-only ceiling for the measured session; ~0.94B estimated residual beyond 1 GiB reserve is not a reason to repeat a near-limit run. Original B1 record unchanged; no new B1 run while retained store occupies disk. Prioritize exact native V34 recovery and feasibility when safe. For secondary development, evaluate a simple persistent global API, native manifest and interruption handling; if pursuing more capacity, quantify a bounded RAM tier or improved codec and measure actual benefit first. No personal devices, no unapproved external compute, no generator-derived storage, no changed graduation. Independent B4 pending. [V51 evidence](../releases/v51/README.md).

### V52 outcome — 600B milestone achieved

600,003,575,808 B2b bits fully verified in a guarded hybrid configuration, with all 56 recorded stages passing, zero errors or OOM/max events. V51 remains the historical disk-only record. Original B1 record and graduation criteria unchanged. The 600B feasibility plan succeeded without codec change: two-worker bounded I/O, three histories, disposable tests and held-RAM preflight. One read-only tool timeout retried; no uncertain write replay. Preserve exact evidence and clean checkpoint; acknowledge RAM volatility and lack of crash-atomic recovery. Do not allocate more or create another release solely to increase version count. Next candidate requires a fresh feasibility decision: persistent global API/manifest and interruption recovery, or further capacity only with measured guard margin. Native V34 recovery and B4 independent data remain pending. No personal devices or unapproved resources. [V52 evidence](../releases/v52/README.md).

### Post-V52 650B / 700B research gate

Read-only live checkpoint and frozen-seed samples confirm candidate codec sizing, not sustained performance or full capacity. 650B is the next recommended target; 700B only after exact size and safe migration gates. Require a hardened decoder, counterbalanced complete-protocol tests, corruption/sanitizer/fault-injection tests, four mutation histories, measured operating overhead and clean reopening. No destructive rewrite of current checkpoint without approved safe plan; no claim of rollback or crash atomicity without evidence. [Decision and reproducible probe](../research/v52-650-700/README.md). V52 remains current.

### V53 design selection — pre-release only

[Design and recovery probe](../research/v53-design/README.md). Prioritize paired Rice3 with existing fallbacks; same geometry, new format magic, hardened bounded decoder, physical inversion of every pair polarity. 650B acceptance target, 700B conditional stretch, no new release yet. Forward compact packed extents under a bounded same-tier redo journal; validate actual engine migration, replay/corruption/error injection and exact per-tier budgets before a separately reviewed live migration. Prototype passed 22 disposable synthetic cases (10 interruption points per tier); not engine fault testing. Initial scratch <=32 MiB disk, 1 GiB disk and 512 MiB memory hard reserves. 700B target extra 128 MiB per tier beyond hard reserves; no guarantee. Preserve V52 until conversion gate, no destructive rebuild by default, no database dependency or daemon. B1 recovery and B4 pending. No Newt or unapproved compute.

### V53 outcome — 700B achieved

700,004,171,776 fully verified B2b bits, 110/110 stages, 33.235 GB actual backing, 3.104 GB peak sampled memory, 1.225 GB minimum disk free. 650B fallback unnecessary. Fresh initialization rather than migration of lost V52 data. PAIR3, optimized codec, exact planner, read-only global API and bounded disposable RUN6 conversion included. Retain 1 GiB disk and 512 MiB RAM hard reserves plus 128 MiB each used in V53. No further capacity target until quantified feasibility; preserve distinction between historical disk-only, hybrid and B1. Native V34 recovery and B4 remain pending. No unapproved compute or personal devices. [V53 release](../releases/v53/README.md).

## Release numbering and 1.0 graduation

Continue experimental releases V42 through V99 as needed, with each release documenting actual improvements and verification. After V99, the next release is **1.0** only if the primary 400,000,000,000 simultaneous physically stored Boolean goal has been achieved and fully verified under the established correctness protocol (addressable and mutable data, complete pre/post physical inversion scans, zero errors). Record the execution environment; do not confuse cloud scalability with a constrained sandbox record. If the goal is not met by V99, continue pre-1.0 development rather than declaring 1.0 prematurely. This is a graduation rule, not a requirement to artificially create versions or postpone a capacity achievement. No change to the sandbox-first priority or personal-device restrictions.

## Objectives and record integrity

**375,004,332,032 fully verified simultaneous bits** (V34, 93.7511% of 400B). Two separate record tracks:
- A: **376B within the original Linux sandbox resource envelope** (4 GiB cgroup, ~32 GB available disk; actual session preflight governs).
- B: **400B scalability on an authorized zero-cost cloud environment**. Later explore 1T only when useful and resources permit. Never substitute a cloud record for a constrained record.

Same benchmark distribution and physical storage/point mutation/full inversion semantics; no virtual reservations, generator-backed data, lazy inversion, double counting cache, or changing workload to inflate records. Reference generator is initialization/verification only. Maintain the V32 16 KiB fast path and V34 512 KiB capacity baseline until new changes pass. Preserve V34 source and original logs.

## Execution priority — sandbox first (2026-11-24 refinement)

This priority overlay supersedes any suggestion below that cloud exploration should run concurrently now. The full roadmap remains a backlog, not a mandatory sequence of separate rewrites. First maximize the original sandbox record with unchanged workload and physical correctness.

1. **V40: smallest native capacity patch.** Start from the exact V34 successful engine and run its existing smoke/regression baseline. Reuse V39 evidence; implement direct stable-length mutations where safe and an authoritative full-word replacement pool only for growth-prone changes. Prefer a simple bounded global pool with sorted word indices over new segmented formats, B-trees, per-block slack or compaction designs. Preserve physical inversion of both base and replacements; support repeated writes and boundary words, persistent disk index reopen, pool capacity guard, and explicit ENOSPC fallback. Verify exact native source, not another duplicate standalone prototype. Keep original format/fast path selectable and version any new persistence semantics. Measure actual allocated bytes, transient peak, runtime and zero mismatches. Existing V35/V36/V39 archives are mounted and contain source and logs; recover these rather than recreating tests. Native source is on GitHub; exact sandbox transfer/build still needs verification.
2. **V41: lightweight preflight and memory reduction, only where measured.** Use a small native C or shell harness rather than retaining an extra Python process for capacity runs. Measure disk and RAM tiers separately, current and peak cgroup consumption, actual allocated bytes, and working buffers. Reuse/trim only engine-owned scratch allocations, minimize queue depth during tight phases, and calculate exact partition with V37 size predictor. Do not shut down sandbox infrastructure, bypass reserved blocks or quotas, change cgroup limits, or delete unrelated files. Consider a supported fresh session with the same resource envelope if its ambient baseline is naturally lower; no new external environment needed for this check. Do not assume this recovers memory.
3. **V42: gated native capacity run (pull V43 validation forward).** Use a small regression and one representative mixed-tier run first; skip redundant 100B/300B benchmarks if native path equivalence and resource scaling are already established. Repeat the 375B record only if needed for regression or a meaningful intermediate milestone. Attempt 376B as soon as the exact budget and measured peak plus explicitly stated positive reserves fit. If there is a deficit, report the number and best safely feasible target rather than start a predictably failed run. Full 48k reads, 4k changes, pre/post verification and physical inversion; no reduced correctness requirements. Archive exact source, logs, checksums, peak allocation, environment and cleanup. No capacity record from sequential processing alone.
4. **After 376B:** finish V35 SIMD and V36 grouped partial-read integration as useful, run matched speed comparisons, then consider split streams/adaptive formats, alternate environments, free Codespaces, Codex Cloud and 400B scaling. Preserve V44/V45 and creative lanes below as deferred work, not discarded. If repeated safe same-envelope audits prove a physical blocker, report it and ask before exploring alternatives rather than spin on unproductive codec revisions.

Fresh read-only audit: disk available 32,029,736,960 bytes; memory.max 4,294,967,296; memory.current 545,824,768; combined 35,778,879,488; rounded 376B payload+index 35,803,898,144; deficit 25,018,656 bytes before all reserves. Baseline RAM ceiling at this disk budget: 520,806,112 bytes at zero overhead; 487,251,680 for 32 MiB combined additional allowance; 453,697,248 for 64 MiB; 386,588,384 for 128 MiB. These combined budgets are illustrative lower bounds, not substitutes for per-tier peak/reserve checks. Project files ~112 KiB, total writable filesystem used ~5.7 MB, file cache ~0.27 MB, slab_reclaimable ~22 MB; not sufficient guaranteed recovery. Reserved filesystem blocks excluded. Original V34 environment logged baseline 557,846,528 and successful RAM init cgroup 4,280,537,088 (~14.4 MB headroom), final verify 4,269,674,496 (~25.3 MB headroom). Do not assume those tight margins are safe for a new run. See [research](CAPACITY_RESEARCH.md) for evidence and references.

No implementation, cleanup, alternate compute provisioning, or personal-device access was performed in this planning revision.

## Revised sequence and acceptance gates

| Stage | Work | Exit criterion |
|---|---|---|
| V40 | Fixed-footprint mutations: keep stable-length native writes, store explicit full replacement words for otherwise growing blocks in a bounded shared pool. Start simple global pool, compare V34 and V39; grouped/segmented allocator only if needed. | Matched actual allocation/write measurements; zero mismatches after repeat, boundary, dense and saturation tests, physical inversion/restoration and reopen. Pool limit and fallback defined; no silent loss. Prefer <=1 MiB incremental backing for standard 4k mutations (target, not guarantee). |
| V41 | Minimal-memory execution and exact two-tier resource planner. Reuse phase buffers, stream verification, account for actual cgroup baseline, transient allocations, filesystem alignment, reserves and index. | Measured positive disk/RAM margins; no new OOM/ENOSPC; <=16 MiB engine workspace target excluding authoritative payload, persistent index, bounded pool and ambient cgroup charges. Document exceptions and compare performance. |
| V42 | Integrate proven V35/V36/V39/V40/V41 changes into native engine as warranted. Portable scalar fallback for CPUs lacking AVX512; separate runtime-dispatched SIMD. Native source and tests in repo, not only conversation archives. | Build, smoke, sanitizer, reference differential tests, persistent disk index reopen, corruption rejection, format compatibility/explicit versioning. Preserve baseline and compare matched workload. Do not claim crash atomicity. |
| V43 | Progressive physical capacity validation: 100B, 300B, 375B, then 376B only when guarded actual budget permits. Skip redundant expensive trials if equivalent evidence exists; do not repeat failed full-size runs without a measured change. | Entire dataset materialized at once, 48k sampled reads, 4k actual mutations, full before/after verification and physical inversion, no errors or OOM/ENOSPC; retain exact code/logs/env and cleanup. If budget fails, record blocker and best safe result. |
| V44 | Restore speed: V35 SIMD verification, V36 two-phase grouped partial reads vs native grouped AIO, small transient rank indexes; finer independent segments only if justified. | Repeated counterbalanced end-to-end wins without capacity/correctness regression. Report throughput, latency, submitted I/O, peak allocation and separate inversion/verification metrics. |
| V45 | Authorized free-cloud scalability run to 400B using integrated engine. Can proceed independently after V42 if free-compute gate and preflight pass; no need to wait for sandbox 376B if physically blocked. | Same physical correctness protocol and separate environment-labelled record; complete cleanup and verified no paid usage. |

### Parallel workstream: free compute and reproducibility

- Existing ChatGPT sandbox default. Codex Cloud read-only environment preflight on existing subscription is permitted as a candidate; do not assume it has higher limits. OpenAI Pro offers higher usage, but no published guarantee of larger execution sandbox RAM/disk. Do not recommend an upgrade solely for capacity. See research.
- GitHub standard Actions: candidate for small compile/test/sanitizer jobs; use free included allowance only, no automatic workflow changes or launch until remaining quota and zero-paid-use controls confirmed.
- GitHub Codespaces: preferred candidate for 400B cloud test; nominal 4-core/16 GB/64 GB machine, 120 included core-hours and 15 GB-month on personal GitHub Free. Confirm actual machine, quota, hard paid-use stop, secure cloud terminal access and explicit session bounds. First preflight, then small run, then full run only if safe. Delete created codespace after saving source/logs; do not retain giant data/artifacts. No paid provisioning, public repo conversion, prebuilds, or subscription changes.
- No Newt or other personal computer for tests or development workloads. Newt only as exceptional necessary non-test fallback after prior explicit approval including purpose, resources, duration and cleanup. Access credentials do not imply permission. No system service shutdown, host config or quota changes, unrelated deletion, or automated personal-device maintenance.

### Capacity gates and evidence

Recent snapshot: ~35.778 GB combined available backing before overhead; rounded 376B requires ~35.804 GB payload+index; 400B ~38.089 GB. Even zero workspace cannot guarantee 376B in current snapshot. Optimize incremental growth and transient peaks, not pretend compression can overcome a physical shortfall. Initial large-run planning preference: at least 64 MiB disk and 64 MiB RAM headroom, plus separately budgeted workspace and mutation growth; adjust only on measured evidence with reason and explicit guard thresholds. These are sandbox project-run reserves, not personal computer policies. Exact predictor plus real allocation checks throughout; abort safely if unavailable. No global cleanup. Disk index reopen is not persistence of volatile RAM. No claim of crash recovery without fault tests.

Every release: source, build flags, format version, tests, command line, raw logs, SHA256, environment, measured physical allocation, cgroup counters, actual mutation/read count, full verification and cleanup results. Explicitly label standalone probe vs integrated run vs model estimate. Keep main stable until review; branch each experiment and update decision log. Recover exact source/logs from V35–V39 archives when available; do not reconstruct and call them original. V38 excluded from records and future execution.

## Creative research lanes (bounded, not mandatory versions)

- C1: Evaluate a short-lived larger Codespace within included quota. If 400B succeeds, consider a separate all-RAM throughput test and eventually 1T on an available 128 GB machine; no paid use, no assumption of eligibility. Do not delay V40 for cloud provisioning.
- C2: Try separate tightly packed tag/sign/literal extents with shared growth, only if V40 leaves material relocation or lookup cost. Test compact approximate offsets and independent subsegments; no per-block blanket padding.
- C3: Small held-out entropy audit, independently supplied data and raw bitset control. No generator exploitation. Stop if savings are too small to affect capacity. Publish the arbitrary-data ceiling separately from distribution-dependent compressed capacity.
- C4: Consider Oracle Always Free only if existing cloud options fail and free-only access is proven. Remote object tier is a distinct experimental distributed architecture, not a constrained sandbox record; defer unless zero paid exposure and operational value can be established. No account creation, provisioning, or billing changes implied.

See the fourth research pass in [CAPACITY_RESEARCH.md](CAPACITY_RESEARCH.md) for calculations and primary references. Pro subscription is a separate workflow-value decision; not a demonstrated way to increase sandbox backing.

## Completed milestones

| Version | Delivered |
|---|---|
| V26 | Optional aligned AIO and byte-budgeted buffered waves |
| V27 | Packed RAM arena, compaction and stress tests |
| V28 | Automatic startup budgeting and queue selection; 370.33B verified |
| V29 | Bounded verifier and optional sparse index sync; 372.337B verified |
| V30 | Streaming index, compact ordering and phase replan; 373.100B record |
| V31 | Optional 32 KiB blocks, entropy audit; 373.561B record |
| V32 | Streaming bulk and partial-read point experiments; source and documentation refresh |
| V33 | Experimental adaptive physical store, 7 distributions, both geometries; V31 record unchanged |
| V34 | **375B milestone**; large geometry, reclaimed disk holes and single-slot RAM updates |

Keep application research secondary until the engine is validated. Concurrent writes, continuous migration, extent reuse improvements and crash recovery remain future work.


The V40–V45 sequence supersedes the prior priority list while preserving historical milestones. Further refinements require evidence, not arbitrary version increments.

### V50 documentation and archive gate

Complete V49/V50 source and evidence transfer verified (165 files), dual-track capacity visualization, README, changelog, usage, architecture and release ledger updated. Fresh small two-shard reproduction passed. Native V34 checkout recovery, original 376B/400B feasibility and historical V45 binary archive remain outstanding. Future releases must update all these documents, not just the release README.

### V53 engineering gate outcome — no numbered release

[Integrated codec and actual migration evidence](../research/v53-engineering/README.md): paired-run mode passed >=11.5% saving and <=1.5x elapsed gates (12.77%, 1.295x at 4.83B across two seeds). Four-history sanitizer smoke, other profile fallback trials, 30 disposable disk/RAM conversion cases (28 interruption points tested across tiers), nine additional fault cases, mixed-tier history conversion and actual 4.83B migration passed. RUN6-only migrator, not general or power-loss safe; exclusive owner, no concurrent engine use. 6.386 MB peak sampled scratch; 33.604 MB reclaimed in 9.337 s. Sandbox reset removed prior live V52 files; do not claim live migration or restoration of actual values. Next exact full-range sizing and per-tier budget for a **fresh** B2b run; review before allocating. 650B acceptance, 700B stretch only if 128 MiB extra per-tier margin beyond 1 GiB disk /512 MiB cgroup reserves. Projected 30.871 / 33.245 GB, not records. V52 remains current; original B1 and graduation unchanged. No personal devices.

### V53 extended engineering gate — pre-release

[Verified extended candidate](../research/v53-extended/README.md): byte-identical format, 20.68% faster complete matched stage sum at 4.83B, 53.95% faster initialization, fallback bounds, 15,039 independently checked global read-only queries without generator input, four-history sanitizer regression and eight targeted final migration cases. Exact full-range plan for 650003873792 / 700004171776 bits; all 21362432 700B extents satisfy fast-choice proof. Conservative backing allowance 30.862 / 33.236 GB. 700B model uses 20 disk + 2 RAM shards, 30,798,704,640 / 2,437,382,144 bytes; 1 GiB disk and 512 MiB RAM hard reserves, extra 128 MiB each, 16 MiB metadata and 1100 MiB operating allowance. Actual 84,888,518,656-bit noncontiguous subset held entire planned RAM tier: all 15 stages passed, 3,101,425,664 B peak sampled cgroup, no new max/OOM, exact base lengths, cleanup complete. Recommend fresh 700B full attempt after rechecking placement/resources/paths, 650B acceptance fallback. Full 4,000 global flips and both scans/inversion required after all shards coexist. No replay of uncertain writes, no claim of migration of missing V52 payload, no Newt, no new release until full record gate. Original B1 graduation unchanged; B4 pending.
