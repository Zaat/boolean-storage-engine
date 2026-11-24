# V47 — adaptive microblock storage experiment

## Result and scope

All 44 initial matched screening runs (11 frozen V46 profile/seed pairs x 4 geometries) passed at 268,435,456 simultaneously stored Booleans. Two 512 KiB adaptive controls, two larger 4,831,838,208-bit scale runs and four sanitizer runs at 33,554,432 bits also passed. Total 52 full trials, 208,000 flips, 5,833,984 sampled and modified-word checks (112,192 per trial), zero verification errors and zero new OOM events. Each run stores actual data, reloads the extent index and mandatory full-word replacement pool, physically inverts the stored data and verifies every decoded word before and after inversion. All scratch data removed. B1 official record is still V34 375,004,332,032; no 376B/400B run, no change to 1.0 graduation rule. B4 real-world data pending. Newt untouched; no alternate environments, installs or changes to system services.

## Implementation

The experimental disk-only harness uses the V46 frozen corpus generator unchanged (512 KiB generation boundaries remain fixed regardless of storage geometry). Legacy scalar format supports 4/16/64/512 KiB by compile-time shift. New adaptive mode selects the smallest allocated extent among legacy packed, raw and Zstd level 1, including eight-byte padding. For Zstd, compress actual data and its complement during initialization, reserve the larger padded length, persist only the actual orientation. No duplicate data or generator-based readback, no lazy inversion. During inversion decode, complement every word, recompress, update actual frame length, write into the pre-reserved extent; abort if it does not fit. Legacy modes and raw directly physically complement encoded bytes. Native-endian benchmark header and 16-byte extent index, file size/offset/order/mode bounds checked on reopen. Both base allocation and sidecar physical st_blocks*512 measured. Raw and legacy stable-length point updates write encoded bytes directly; otherwise full-word authoritative V40 replacement pool, max 4,000 records, with clean sync/reload and physical replacement-word inversion. Compressed Zstd frames rely entirely on the bounded pool for updates. No crash atomicity, no production-grade legacy header validation, no compaction/pool flushing for sustained updates. All geometries fixed per run; variable-size block selection not implemented. The prior native V34 tree is not replaced or integrated. CPU portable scalar codec, libzstd already installed.

## Matched screening results

Percent of uncompressed bytes, measured allocated base including persisted index and pool, means over frozen seeds (B1 one seed). 512 KiB column is original codec in the same harness (no adaptive Zstd). Small-corpus pool allocation included and may overstate proportional overhead at large scale.

| Profile | 512 KiB legacy | 4 KiB adaptive | 16 KiB adaptive | 64 KiB adaptive |
|---|---:|---:|---:|---:|
| B0 independent | 100.024% | 100.415% | 100.122% | 100.049% |
| B1 legacy | 76.233% | 77.197% | 76.465% | 76.294% |
| B2a Markov p=1/4 | 100.024% | 86.853% | 84.863% | 84.412% |
| B2b Markov p=1/16 | 99.908% | 47.516% | 45.538% | 44.409% |
| B2c Markov p=1/64 | 65.143% | 23.663% | 21.918% | 21.051% |
| B3 mixed density | 87.274% | 52.734% | 57.263% | 58.691% |

B2b at 64 KiB uses 55.55% less allocated backing than original. B3 at 4 KiB uses 39.58% less. B1 capacity regresses at all smaller geometries; preserve 512 KiB legacy format for capacity. B0 microblocks add index overhead; raw fallback avoids codec header expansion. Do not select a universal default. 512 KiB adaptive controls on B2b and B3 seed 0 isolate the new codec versus geometry: 14,745,600 and 19,488,768 bytes respectively including pool; 4 KiB B2b gives modestly worse compression but much lower random read cost; B3 4 KiB beats 512 adaptive compression as well. B3's predetermined 4 KiB density regions are aligned with 4 KiB storage segments, an important synthetic benchmark bias; test misaligned or independently sourced regions in a separately frozen suite, not by changing B3. Full results in summary.csv and means.csv.

## Speed and read amplification

4,096 additional independent random word queries in each state (no decoded-block cache, filesystem cache allowed); query oracle prepared outside measured time, reads use stored bytes only. Report application-submitted bytes, not physical disk traffic. In B2b, baseline/4/16/64 KiB mean submitted bytes per query 523,685/1,915/7,398/28,908; mean query times 31.61/10.39/31.74/86.41 microseconds respectively. B3 corresponding means 457,100/2,127/9,279/38,143 B and 26.31/8.58/30.85/96.04 us. 4 KiB uses 99.63% fewer submitted read bytes on B2b compared to the full-block read baseline in this harness. Not a comparison with native V36 partial-read optimization or device IOPS. 4 KiB Zstd decoding bounded by microblock size, but old codec uses direct word lookup from the full extent. 4 KiB B2b inversion mean 0.299 s versus 0.0105 s baseline, a substantial regression. Initialization mean 0.542 versus 0.118 s. 64 KiB gives smaller storage but slower random access; compression/inversion CPU cost remains significant. One run per seed/geometry, fixed order, exploratory timings not a statistically robust speed record. No new default promotion for the legacy workload.

## Larger scale, 4 KiB adaptive, seed 0

| Metric | B2b | B3 |
|---|---:|---:|
| Logical bits | 4,831,838,208 | 4,831,838,208 |
| Base allocation | 285,782,016 B | 316,817,408 B |
| Sidecar allocation | 65,536 B | 53,248 B |
| Total allocation | 285,847,552 B | 316,870,656 B |
| Allocated ratio | 47.3273% | 52.4638% |
| Initialization | 10.481231 s | 8.005770 s |
| Physical inversion | 5.431032 s | 4.699783 s |
| Both full scans | 4.316664 s | 3.781307 s |
| Peak RSS | 4608 KiB | 4608 KiB |

Both complete passes, zero errors/relocations/base-file allocation growth. Model at 400B: 23.66 GB B2b and 26.23 GB B3, before additional large-run overhead; physical file at 400B has not been attempted. Estimated serial runtime extrapolates to tens of minutes, not the prior full-capacity time budget. These are distinct synthetic workloads, not equivalent to B1 or independent real data. No altered record or graduation criterion. No new OOM. Sanitizer tests cover raw, packed, Zstd and mixed modes (ASan, UBSan, leak checks). Existing unused scalar_rank compile warning only. Source and reproduction scripts included.

## Next gate

Keep legacy B1 untouched. Prioritize inexpensive fast transition coding for B2b/B2c (physically recompress inverted words for equivalent workload, do not claim anchor-only inversion as same), then parallel initialization/inversion with bounded I/O, grouped reads and compact microblock index. Preserve 4 KiB adaptive as practical correlated/mixed baseline and 64 KiB as density-oriented option. For B4 get real independent dataset with manifest, source universe and hashes; assess arbitrary region alignment. Assess capacity planning and time budget before progressive larger synthetic tests. Don't promote solely on compression ratio: compare actual total time, write traffic, memory, pool saturation and full verification. Original goal 400B legacy and V99 -> 1.0 graduation remains unchanged unless user separately revises it.

## Project-goal tracking

See the mandatory [release progress scorecard](../../docs/PROGRESS.md) and [active roadmap](../../docs/ROADMAP.md). Official B1 record remains 375,004,332,032 (99.7352% of 376B; 93.7511% of 400B), unchanged by V47. Secondary capacity records and projections are kept separate. Future releases must update both documents in their inherited branch.
