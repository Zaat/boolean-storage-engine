# V53 — 700B paired-run capacity and resumable migration

**700,004,171,776 simultaneously stored and fully verified Booleans** on frozen B2b seed 0. +100,000,595,968 bits (+16.6667%) vs V52; 100.000596% of 700B. The 650B fallback was unnecessary. Original B1 remains V34 375,004,332,032; historical disk-only B2b record V51 567,720,017,920. No graduation change.

| Metric | V53 |
|---|---:|
| Disk logical bits | 648,628,142,080 |
| RAM logical bits | 51,376,029,696 |
| Raw equivalent | 87,500,521,472 B |
| Disk backing | 30,795,567,104 B |
| RAM backing | 2,439,245,824 B |
| Total actual backing | 33,234,812,928 B |
| Allocation / raw | 37.98241698% |
| Shards | 20 disk + 2 RAM |
| Microblocks | 21,362,432; all PAIR3 |
| Completed stages | 110/110 |
| Summed stage elapsed (excludes tool gaps) | 773.359 s |
| Init / mutate / scan0 / invert / scan1 | 267.470 / 1.534 / 183.019 / 134.509 / 186.826 s |
| Peak sampled cgroup / RSS | 3,104,251,904 B / 96,028 KiB |
| Minimum sampled free disk | 1,224,982,528 B |
| New max/OOM/verification errors | 0/0/0 |

Fresh build after the previous sandbox reset, not live migration of V52. All shards coexist before global mutations, with no duplicate cache counted. Exactly 4,000 mutation requests (3,999 distinct replacement words), 48,000 sampled reads plus mutation checks and 4,096 extra random reads per orientation, both complete scans and physical complement of each stored pair selector and replacement word. Independent audit checks all stage records, exact per-shard lengths, header and replacement-pool checksums, expected replacement addresses and read counts. All stages passed without interruption. The tool's continuous streaming session was unavailable, so supervised individual stages were executed in bounded batches. No uncertain writes replayed.

## Engineering included

PAIR3 explicit-polarity Rice3 paired-run coding; retain RUN6 and other fallbacks. Earlier matched 4.83B two-seed candidate tests: 12.77% allocation saving; initial candidate +29.53% elapsed. Final byte-identical optimization reduced matched candidate stage time 20.68% and initialization 53.95%; comparisons from different runs are not a controlled V52 vs final-speed comparison. Hardened decoder/fallback bounds, four-history sanitizer checks, actual bounded redo RUN6 conversion on disposable stores (including fault injections), generator-independent read-only global addressing (15,039 oracle-checked queries), exact sizing and held-RAM 84.889B qualification. Source and full prior evidence: [design](../../research/v53-design/README.md), [integration](../../research/v53-engineering/README.md), [extended](../../research/v53-extended/README.md). Candidate archive includes 11 raw planner CSV segments, omitted from GitHub; segment hashes and totals are retained. See `engineering-candidate.md` for qualifications and limitations. No live migration was performed in the full run.

## Reproduction and guards

Linux GCC, OpenMP, libzstd. Compile `gcc -O3 -march=native -DBLOCK_SHIFT=12 -fopenmp src/staged53.c -lzstd -o /tmp/v53-release`. Begin with small disposable tests from the extended candidate. `run53.py` is a historical fixed-path full-scale supervisor, not a safe generic command. It refuses existing backing paths and prior logs, requires planned lengths/allocations, has a 25 s per-stage timeout, polls cgroup and disk every 50 ms. Actual hard reserves plus extra 128 MiB per tier: disk >=1,207,959,552 B, cgroup <=3,623,878,656 B; 16 MiB planner disk metadata allowance. Guards are sampled, not hard real-time guarantees. `preflight.json` records exact placement; `run-plan.json` records chosen plan. `audit53.py` checks the retained store read-only and writes small evidence/metadata files. No new full-scale run should be launched on an existing store. `checkpoint.json` supports clean global reads, not transaction recovery. RAM is volatile, disk and RAM may both disappear on sandbox reset. Full inversion/mutation is not crash atomic; resumable conversion is RUN6-only and requires exclusive ownership; power-loss durability unproven. No personal devices or additional quotas. Full payload excluded from GitHub/archive. No next capacity target set without a new feasibility decision.
