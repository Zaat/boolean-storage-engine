# V50 — persistent staged 400B capacity milestone

**400,002,383,872 simultaneously physically stored Booleans**, frozen B2b moderate-correlation profile (seed 0). 40/40 stages passed, 4,000 actual point flips, 48,000 sampled reads plus 4,096 additional random reads per orientation, both full scans and physical inversion, zero errors and no new OOM. B1 original record remains V34 375,004,332,032 (93.7511% of primary 400B); B2b 100.000596% of its separate milestone. No graduation change.

| Metric | V50 |
|---|---:|
| Physical backing (base + pools) | 21,772,369,920 B |
| Ratio vs raw bits | 43.54448% |
| Shards | 8 × 50,000,297,984 bits |
| Sum of supervised stage elapsed times | 390.84 s |
| Init / mutate / scan0 / invert / scan1 | 202.24 / 2.03 / 80.87 / 27.78 / 77.92 s |
| Peak sampled cgroup | 1,587,732,480 B |
| Peak process RSS | 78,780 KiB |
| Free disk after catalog | 10,255,241,216 B |

Stage times exclude gaps between tool invocations. The first monolithic 50B run lost its supervisor and was stopped/cleaned; it is not a new record. Sharding makes clean-close reopening possible, not additional physical resources. All shards materialized before any mutation, all mutated before scan0, all scanned before inversion, all inverted before scan1. Global generator boundaries and query addresses unchanged. Four workers per stage, 32 MiB cache advice window on owned files; physical data read from backing, not generator. Fast RUN6 selection uses a lower bound on the legacy encoded size. No claim of crash-atomic writes, automatic interrupted inversion recovery, concurrent writes or whole-store simultaneous scanning. The optional Python SQLite catalog contains metadata only, with 58 independent global-address read checks passing; it is not required by the C engine. Native binary manifest and operation journal are future design candidates. Current clean inverted backing remains in the sandbox; retention across sandbox resets is not guaranteed. The giant payload is deliberately not in the source archive or GitHub.

Primary exact planner: rounded 376,002,576,384 bits NO_GO at all tested reserve levels; deficit 14,582,784 B at zero additional reserves, 48,133,120 B at 16 MiB/tier. Exact native V34 checkout recovery still open. Secondary estimated disk-only ceiling ~568.7B with 1 GiB reserve (not a verified record; remeasure before any expansion). B4 independent data pending. No Newt or external compute access.

## Evidence and reproduction

`result.json`, `decision.md`, `stages/` (40 supervisor JSON records and 40 raw logs), `plan376.txt`, monolithic interrupted run evidence, five small sanitizer and five two-shard smoke logs, `catalog-status.txt`, `catalog-reads.txt`, exact `src/`, `step.py`, `guard.py`, and SHA-256 checksums. The two misleading-indentation warnings in `build-warnings.txt` are retained. The source archive also includes an optional catalog metadata snapshot, not the payload.

Build with Linux GCC, OpenMP and libzstd development headers, e.g. `gcc -O3 -march=native -DBLOCK_SHIFT=12 -fopenmp src/staged50.c -lzstd -o staged50`. This is a reproduction command, not a recovered exact compiler command log. Start only with a fresh disposable directory and a small two-shard smoke test; see `reproduce-small.sh`. `step.py` is the original fixed-path, full-scale supervisor, retained as evidence, **not a safe default invocation**. Do not run it against an existing checkpoint. No automatic full-size run on clone or build. Preserve previous verified store until explicit decision about its retention/cleanup.
