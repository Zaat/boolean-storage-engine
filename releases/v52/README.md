# V52 — 600B hybrid capacity milestone

**600,003,575,808 simultaneously physically stored, fully verified Booleans** on frozen B2b seed 0. +32,283,557,888 bits (+5.6865%) over V51; 100.000596% of 600B. The original B1 record remains V34 375,004,332,032 (93.7511% of 400B); no B1 capacity attempt while the retained store occupies disk. V51 remains the 567,720,017,920 disk-only record. B4 independent real-data validation pending.

| Metric | V52 |
|---|---:|
| Total allocated authoritative backing | 32,658,776,064 B |
| Disk-backed allocation (12 shards) | 30,901,538,816 B |
| RAM-backed tmpfs allocation (1 shard) | 1,757,237,248 B |
| Uncompressed equivalent | 75,000,446,976 B |
| Completed supervised stages | 56/56 |
| Summed successful stage elapsed | 555.077 s |
| Init appended / preflight / mutate / scan0 / invert / scan1 | 25.312 / 38.107 / 1.519 / 193.856 / 74.649 / 221.634 s |
| Peak sampled total cgroup | 2,607,435,776 B |
| Peak process RSS | 79,012 KiB |
| Minimum sampled free disk (full-scale stages) | 1,123,647,488 B |
| Memory.max / OOM increments / verification errors | 0 / 0 / 0 |

The V51 checkpoint is extended in place with one 7,697-group tmpfs shard. All 12 disk files plus new RAM file and pools coexist in one global address space. No duplicate cache is counted; tmpfs is charged to the same cgroup. Frozen RUN6 representation unchanged. Source extends V51 to two previous histories plus current 4,000 global mutation requests; actual inversion of all stored tokens and replacements, not a flag. Both complete scans, 48,000 sampled word reads, 12,000 history requests and 4,096 extra random reads per orientation, clean reopen of each stage, zero mismatches. Independent Python audit confirmed 10,609 distinct replacement-word addresses across the three histories. 56 recorded stages include init (1), read-only preflight (3), mutate (13), scan0 (13), invert (13), scan1 (13). One read-only scan interrupted by tool timeout and retried after checking no remaining child; not counted as a successful stage. Timings exclude gaps, incomplete read attempt, pre-release smoke tests, and prior checkpoint initialization. Not a fresh-build speed comparison.

Feasibility gates: mixed-tier three-history tests across process invocations; four sanitizer profiles (before adding the small read-only unmutated preflight flag), header rejection, pool saturation, and held-RAM disposable disk full protocol. Peak sampled memory below 3,758,096,384 B guard; minimum disk in scratch protocol 1,094,811,648 B, above 1 GiB. No new OOM/max events. Earlier 4-worker V51 peak is not a matched baseline for these 2-worker stages. Cache advice and staged guards reduce memory pressure but do not guarantee hard real-time bounds. No additional codec, quota, devices, background daemon or generator-backed data.

## Reproduce safely

Linux GCC, OpenMP, libzstd development headers. Build in a disposable directory: `gcc -O3 -march=native -DBLOCK_SHIFT=12 -fopenmp src/staged52.c -lzstd -o /tmp/v52-staged`. Small three-history smoke: `python tests/smoke.py /tmp/v52-staged 3`. Sanitizer build: `gcc -O1 -g -DBLOCK_SHIFT=12 -fopenmp -fsanitize=address,undefined -fno-omit-frame-pointer -no-pie src/staged52.c -lzstd -o /tmp/v52-san`; test profiles 0,1,3,5 separately. `tests/held-ram.py`, `run52.py` and `audit52.py` are historical fixed-path scripts for the original sandbox and checkpoint, not safe generic commands. `audit52.py` finalizes the clean checkpoint once only; do not run on unrelated stores. Keep exact source and logs. See `decision.md`, `result.json`, `checkpoint.json`, `tests/` and `stages/`.

The clean expanded checkpoint remains in the sandbox. V51 manifest is historical; V52 manifest is current. RAM is volatile even though its file interface survives process exits; sandbox reset can destroy both tiers. No crash-atomic inversion or arbitrary interrupted-write replay. Full payload is excluded from archive and GitHub. No new B1 record, no graduation change, no automatic capacity target beyond 600B. Next release should be selected by a new feasibility review, not an arbitrary version increment.
