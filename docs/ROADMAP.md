# Roadmap — final draft, 2026-11-24

[Overview](../README.md) · [Architecture](ARCHITECTURE.md) · [Benchmarks](BENCHMARKS.md) · [Research and decision evidence](CAPACITY_RESEARCH.md)

## Objectives and record integrity

**375,004,332,032 fully verified simultaneous bits** (V34, 93.7511% of 400B). Two separate record tracks:
- A: **376B within the original Linux sandbox resource envelope** (4 GiB cgroup, ~32 GB available disk; actual session preflight governs).
- B: **400B scalability on an authorized zero-cost cloud environment**. Later explore 1T only when useful and resources permit. Never substitute a cloud record for a constrained record.

Same benchmark distribution and physical storage/point mutation/full inversion semantics; no virtual reservations, generator-backed data, lazy inversion, double counting cache, or changing workload to inflate records. Reference generator is initialization/verification only. Maintain the V32 16 KiB fast path and V34 512 KiB capacity baseline until new changes pass. Preserve V34 source and original logs.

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
