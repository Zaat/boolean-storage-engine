# V51 — guarded maximum disk capacity

**567,720,017,920 simultaneously physically stored Booleans, fully verified** on the frozen B2b profile, seed 0. New record: +167,717,634,048 bits (+41.9292%) over V50. Original B1 remains V34 375,004,332,032, 93.7511% of the original 400B goal; no change to graduation. B4 independent data still pending.

| Metric | V51 |
|---|---:|
| Physical backing incl. pools | 30,901,514,240 B |
| Uncompressed equivalent | 70,965,002,240 B |
| Allocated ratio | 43.544724% |
| Shards | 12 (8 existing, 4 appended) |
| Completed stages | 52/52 |
| Summed supervised elapsed | 343.446 s |
| Init appended / mutate / scan0 / invert / scan1 | 79.463 / 2.953 / 110.859 / 37.884 / 112.287 s |
| Peak sampled cgroup | 2,406,731,776 B |
| Peak RSS | 78,988 KiB |
| Minimum sampled free disk | 1,125,117,952 B |
| New OOM or memory.max events | 0 |
| Verification errors | 0 |

The exact V50 clean inverted checkpoint was still present. The V51 extension uses the same storage format, RUN6 explicit-polarity tokens, and frozen generator boundaries. Four fresh shards were initialized in the actual complemented orientation (not a flag); the prior eight were reopened without regeneration. All 12 coexisted before any of 4,000 new global flips. Verification includes the prior 4,000 requests and new 4,000 requests, 48,000 global sampled word reads and 4,096 additional random reads per orientation. All pre-inversion scans passed before any physical inversion; all inversions passed before post-inversion scans. All final checks passed. In-place operations update the existing checkpoint; V50's previous state is no longer a separate store. The raw evidence is preserved independently. No additional storage tier, personal device, or remote compute. No new codec or B1 run; with this checkpoint occupying disk, a fresh B1 capacity allocation is not appropriate.

Target derived from fresh free disk, measured V50 allocation, 1 GiB hard disk reserve, 32 MiB planning contingency and 0.2% estimated allocation uncertainty. Residual modeled capacity above 1 GiB reserve is ~0.94B, not a verified record or a useful justification for another near-limit run. Approximately 2.15 GB of cgroup memory remained at the final sampled time, but a new authoritative RAM tier would require separate engineering and validation; do not add page cache as capacity. V51 measured total stage elapsed excludes gaps and V50 initialization; do not interpret as a full fresh-build speed comparison. No claim of crash-atomic writes, automatic interrupted-inversion recovery, production daemon, or retention beyond sandbox lifetime. The V50 SQLite catalog is stale historical metadata; use `checkpoint.json` for the new shard geometry and verification state. The manifest is not a transaction manager or native engine reader. Payload remains in the sandbox (not in GitHub or the archive).

## Reproduction and evidence

`decision.md`, `result.json`, `checkpoint.json`, `stages/` (52 JSON records + 52 raw logs), `mutations.txt`, `smoke.txt`, `src/`, and `run51.py` (fixed historical full-scale supervisor, not a safe default). Build `gcc -O3 -march=native -DBLOCK_SHIFT=12 -fopenmp src/staged51.c -lzstd -o staged51`. The same-format V50 executable is needed for a small old-checkpoint creation; see V50 release source and small reproduction. V51 regression created two small V50 shards, appended two V51 shards and passed both full scans, all flips and physical inversion. No separate sanitizer run for V51; earlier versions' sanitizer results do not constitute a V51 sanitizer pass. Exact logs and source checksummed. No automatic full-size run. Next: native manifest/API, sustained mutable operations and interruption handling, or measured further compression if justified; retain disk checkpoint and original B1 goal. The ~1.125 GB free disk is intentional safety margin, not a new capacity challenge.
