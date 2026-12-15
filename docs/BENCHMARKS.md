# Benchmarks and evidence

[Overview](../README.md) · [Architecture](ARCHITECTURE.md) · [Reproduction](USAGE.md) · [Release history](../CHANGELOG.md)

## V55 — 750B Q32 recoverable hybrid capacity (B2b)

| Metric | V55 |
|---|---:|
| Fully verified simultaneous bits | 750,000,275,456 |
| Base disk / RAM allocation | 30,315,155,456 / 2,039,574,528 B |
| All backing / raw equivalent | 32,388,567,040 / 93,750,034,432 B |
| Shards / stages / complete scans | 23 / 183 / 46 |
| Physical inversion commits / slices | 11,177 / 88 |
| Summed monitored stage time | 954.931 s |
| Init / mutation / scan0 / preflight / inversion / scan1 | 168.771 / 3.442 / 118.648 / 93.176 / 454.572 / 113.437 s |
| Peak sampled cgroup / process-tree RSS | 3,173,101,568 / 150,167,552 B |
| Minimum sampled free disk / tmpfs | 1,660,174,336 / 1,062,010,880 B |
| Reserved journals / peak payload | 33,554,432 / 51,820 B |
| Cumulative submitted journal payload | 577,303,855 B |
| Errors / new max/OOM events | 0 / 0 |

[Complete source and evidence](../releases/v55/README.md). Separate full-scale runs are not controlled equal-capacity comparisons. Phase timings exclude inter-stage gaps. Journal payload is not physical SSD writes. Matched Q4/Q32 comparisons at 6.44B and all prior development trials are in the sealed archive. B1 unchanged; B4 pilot only. No general power-loss durability.

## V54 — 715B Q4 recoverable hybrid capacity (B2b)

| Metric | V54 |
|---|---:|
| Fully verified simultaneous bits | 715,003,002,880 |
| Base disk / RAM allocation | 30,293,757,952 / 1,772,748,800 B |
| Total shard allocation / raw equivalent | 32,100,339,712 / 89,375,375,360 B |
| Shards / stages / full scans | 23 / 179 / 46 |
| Physical inversion commits / slices | 21,309 / 84 |
| Summed monitored stage time | 1,199.190 s |
| Init / mutation / scan0 / preflight / inversion / scan1 | 158.841 / 3.486 / 109.259 / 134.844 / 683.580 / 105.990 s |
| Peak sampled cgroup / process-tree RSS | 2,903,498,752 / 118,927,360 B |
| Minimum sampled free disk / tmpfs | 1,660,211,200 / 1,328,848,896 B |
| Reserved journals / peak payload | 33,554,432 / 3,016,374 B |
| Errors / new max/OOM events | 0 / 0 |

[Exact full-run evidence](../releases/v54/README.md). Timings exclude inter-stage gaps and one interrupted read-only preflight retry; no comparison to V53 native-only inversion as an equal protocol. Resource peaks sampled at 50 ms. Payload no longer present after sandbox reset; archived evidence remains. B1 unchanged.

## V53 — 700B paired-run hybrid capacity (B2b)

| Metric | V53 |
|---|---:|
| Fully verified simultaneous bits | 700,004,171,776 |
| Actual disk / RAM backing | 30,795,567,104 / 2,439,245,824 B |
| Total allocated / raw equivalent | 33,234,812,928 / 87,500,521,472 B |
| Shards / stages | 22 / 110 |
| Summed successful stage elapsed | 773.359 s |
| Initialization / mutation / pre-scan / inversion / post-scan | 267.470 / 1.534 / 183.019 / 134.509 / 186.826 s |
| Peak sampled cgroup / process RSS | 3,104,251,904 B / 96,028 KiB |
| Minimum sampled free disk | 1,224,982,528 B |
| Errors / new max/OOM events | 0 / 0 |

[Exact full-scale evidence](../releases/v53/README.md). Fresh single-history build, not V52 migration; summed stages exclude gaps. All 21,362,432 frames use PAIR3. Independent audit confirmed 3,999 distinct replacement addresses for 4,000 requests and exact sampled-read counts. Matched engineering tests are separate from the full-scale timing; do not compare V52 in-place expansion elapsed directly. Historical B1 and disk-only records unchanged.

## Post-V52 screening (not capacity records)

Read-only samples from all 13 shards and two frozen-seed ranges (432,013,312 bits aggregate, one microblock at a time) round-tripped through explicit-polarity Rice3 run and pair encodings and independently encoded complements. Live sample padded extent + index ratio: RUN6 43.553553%, single-run 41.213246%, paired 38.085351%. These are sizing/codec tests only, not integrated mutable storage or speed tests. [Source, logs and feasibility](../research/v52-650-700/README.md).

## V52 — 600B hybrid capacity (B2b)

| Metric | V52 |
|---|---:|
| Fully verified simultaneous bits | 600,003,575,808 |
| Allocated disk / RAM | 30,901,538,816 / 1,757,237,248 B |
| Total allocated bytes | 32,658,776,064 |
| Shards / successful stages | 13 / 56 |
| Summed successful stage elapsed | 555.077 s |
| Peak sampled cgroup / process RSS | 2,607,435,776 B / 79,012 KiB |
| Minimum sampled disk free (full-scale) | 1,123,647,488 B |
| Errors / new OOM or max events | 0 / 0 |

[Exact V52 evidence](../releases/v52/README.md). V51 expanded in place, not a fresh initialization. Timings exclude gaps, interrupted read-only attempt, smoke tests, and prior initialization; not a matched speed comparison. RAM-backed storage is volatile and charged to the existing cgroup. B1 unchanged.

## V51 — maximum guarded disk capacity (B2b)

| Metric | V51 |
|---|---:|
| Fully verified simultaneous bits | 567,720,017,920 |
| Actual allocated bytes | 30,901,514,240 |
| Shards / completed stages | 12 / 52 |
| Summed stage time | 343.446 s |
| Peak sampled cgroup / process RSS | 2,406,731,776 B / 78,988 KiB |
| Minimum sampled disk free | 1,125,117,952 B |
| Errors / new OOM | 0 / 0 |

[Exact V51 evidence](../releases/v51/README.md). V50 checkpoint expanded in place, not a fresh initialization; do not compare total stage time directly with V50. Original B1 unchanged. 1 GiB disk guard retained; residual estimated ~0.94B is not a record.

## V50 — previous separate correlated workload record

| Measure | B2b V50 |
|---|---:|
| Physically stored and fully verified | 400,002,383,872 bits |
| Actual backing incl. pools | 21,772,369,920 B |
| Shards / workers per stage | 8 / 4 |
| All stage elapsed times summed | 390.84 s |
| Peak sampled cgroup / peak process RSS | 1,587,732,480 B / 78,780 KiB |
| Errors / new OOM | 0 / 0 |

[Full evidence](../releases/v50/README.md). All eight shards coexisted, all mutations preceded scan0, all scans preceded inversion and all inversion preceded scan1. This is a separate frozen B2b distribution, not the original B1 record. Stage times exclude tool gaps; V49 whole-test timings are not directly comparable. 568.7B disk-only ceiling is an estimate with a 1 GiB reserve, not a record. See [scorecard](PROGRESS.md).

## Original B1 and historical records

| Category | Result | Evidence |
|---|---:|---|
| Original B1 fully verified capacity, including physical inversion | **375,004,332,032 bits** | [V34](../releases/v34/README.md) |
| Historical logical bulk throughput | **20.709 Gbit/s** | [V14](../releases/v14/README.md), 372B run |
| V32 near-capacity attempt | 373,586,657,280 bits materialized; incomplete inversion | [V32 raw log](../releases/v32/original/full32.txt) |

![Recent verified capacity progression](assets/capacity.svg)

### Recent full-inversion capacity

| Release | Booleans | Outcome |
|---|---:|---|
| [V28](../releases/v28/README.md) | 370,331,877,376 | Complete |
| [V29](../releases/v29/README.md) | 372,336,754,688 | Complete |
| [V30](../releases/v30/README.md) | 373,100,118,016 | Complete |
| [V31](../releases/v31/README.md) | 373,561,491,456 | Complete |
| [V32](../releases/v32/README.md) | 373,586,657,280 | Pre-inversion verification only; excluded from record |

| [V34](../releases/v34/README.md) | 374,618,456,064 | Complete, but reported disk availability exhausted |
| [V34](../releases/v34/README.md) | **375,004,332,032** | Complete; positive observed disk availability |

## V34 capacity milestone

512 KiB geometry, 40,060 logical MiB on disk and 4,644 in RAM. 48,000 sampled reads, 4,000 point updates, full inversion at 7.738 Gbit/s and two complete scans (92.26 s and 101.05 s), zero errors. The larger geometry trades random-access throughput for capacity. See [full benchmark log](../releases/v34/original/full512.txt) and [failed-attempt evidence](../releases/v34/README.md).

## Adaptive storage experiments — V33

The 32 KiB adaptive prototype stores 1.074B logical bits per trial split equally between disk and RAM. All three scans per trial pass, including after point flips and physical inversion. Combined disk allocation and packed RAM payload/index after inversion: unchanged 76.251% of raw (baseline 76.303%), sparse 1.531%, long runs 0.226%, periodic 1.615%, near-periodic 10.216%. These are distribution-specific, not a new capacity record or high-speed scheduler comparison. See [V33 results](../releases/v33/README.md) and [raw codec research](../research/compression/README.md).

## Matched fast-path comparisons — V32

Four counterbalanced bulk trials at 36.51B bits (two per geometry, two inversion methods per trial). All 12 readbacks passed.

| Logical bulk rate | Previous buffered | Streaming | Change |
|---|---:|---:|---:|
| 16 KiB | 7.166 Gbit/s | 7.832 Gbit/s | +9.30% |
| 32 KiB | 6.711 Gbit/s | 7.458 Gbit/s | +11.12% |

Four separate 32 KiB point-update comparisons at the same size:

| Metric | Whole-block writer | Partial-read writer |
|---|---:|---:|
| Mean disk updates/s | 9,480 | 3,924 |
| Submitted read bytes | 93,048,643 | 28,064,625 |
| Submitted payload writes | 25,018,931 | 25,018,931 |

Both paths remain opt-in. Read the [V32 release notes](../releases/v32/README.md) for limitations, raw logs and commands. These figures are not measured physical SSD traffic or absolute speed records.

## How to interpret a result

| Metric | Meaning |
|---|---|
| Logical capacity | Individually addressable, physically backed bits; RAM/disk cache is not counted twice |
| Logical throughput | Logical bits inverted per second, not raw device bandwidth |
| Submitted I/O | Bytes requested from the OS; not SSD/NAND writes or physical reads |
| Cold/direct vs buffered | Separate access modes; cached and batched results are labeled |
| Peak RSS and cgroup | Process memory and total charged memory are different measures |

A new full-inversion record requires initialization, physical point modifications, complete readback, physical inversion and a second complete readback with zero errors. Clean reopen checks disk persistence, not volatile RAM recovery or crash safety. Earlier record protocols may differ; historical comparisons are not controlled matched experiments.

<details>
<summary><strong>Reproducibility and reporting protocol</strong></summary>

- Preserve exact source, build flags, raw logs, seed/distribution, worker counts and environment limits.
- Record logical capacity, actual allocation, RSS/cgroup peak, I/O bytes, timing and every error/timeout.
- Compare matched repeated trials with counterbalanced order where possible. Report arithmetic means and time-weighted rates when relevant; do not promote a peak trial to sustained throughput.
- Keep both successful and failed experiments. Do not rerun huge allocations on shared or production storage.
- V25's incomplete larger SIMD run, V27's failed offset-width experiment, V28's timeout, V30's first headroom-guard abort, and V32's headroom-guard abort remain archived. Historical snapshots are not claimed to have been rerun by packaging.

</details>

## Earlier experimental evidence

| Release | Key evidence |
|---|---|
| [V24](../releases/v24/README.md) | Previous compact-index record; [raw log](../releases/v24/original/v24_full.txt) |
| [V26](../releases/v26/README.md) | Aligned AIO and buffered waves; reopen tests, counterbalanced rates |
| [V27](../releases/v27/README.md) | Four allocator trials, out-of-core comparison, stress tests |
| [V28](../releases/v28/README.md) | Automatic plan and full inversion, timeout retained |
| [V29](../releases/v29/README.md) | Matched AIO, verifier and sparse-index comparisons; regressions retained |
| [V30](../releases/v30/README.md) | Matched initializer time/memory and exact image hashes |
| [V31](../releases/v31/README.md) | Entropy audit, geometry and mapped I/O comparisons |
