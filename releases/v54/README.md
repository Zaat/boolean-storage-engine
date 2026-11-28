# V54 — 715 billion verified Booleans

**715,003,002,880** B2b bits (frozen seed 0), simultaneously materialized, individually addressable, mutated, physically inverted and fully verified. Fresh Q4 hybrid run, 21 disk + 2 authoritative tmpfs shards. 2026-11-27. This is the new overall record, not a new B1 record.

![V54 milestone](../../docs/assets/v54-milestone.svg)

## Full qualification

| Metric | Actual result |
|---|---:|
| Bits / raw byte equivalent | 715,003,002,880 / 89,375,375,360 B |
| Base disk / RAM allocation | 30,293,757,952 / 1,772,748,800 B |
| All shard files (incl. reserve) | 32,100,339,712 B |
| Physical backing vs raw | 35.916313% (64.083687% reduction) |
| Increment vs V53 | +14,998,831,104 bits (+2.142677%) |
| Backing saved vs V53 | 1,134,473,216 B (3.413509%) |
| Successful stages | 179/179 |
| Full shard scans | 46/46 (both orientations) |
| Flips / distinct replacement words | 4,000 / 3,999 |
| Native sampled reads per orientation | 48,000 + 4,096 additional random |
| Global API values per audited pass | 8,096 |
| Physical inversion commits / slices | 21,309 / 84 |
| Shared reserved journals / peak payload | 33,554,432 / 3,016,374 B |
| Cumulative journal payload | 64,139,367,273 B (submitted, not simultaneous allocation) |
| Successful monitored stage time | 1,199.190 s |
| Sampled cgroup peak / process-tree RSS | 2,903,498,752 / 118,927,360 B |
| Minimum sampled free disk / tmpfs | 1,660,211,200 / 1,328,848,896 B |
| Verification errors / new max or OOM events | 0 / 0 |

Timings exclude inter-stage gaps, small smoke runs and the interrupted read-only preflight described below. Resource peaks are sampled at 50 ms; not continuous guarantees. All shards remained present at final audit; the payload is retained in this session, not included in Git or guaranteed to survive a sandbox reset. The tmpfs tier is volatile.

## Engineering changes

Q4 mode 6 uses one explicit stored polarity selector for four alternating maximal runs and the optimized Golomb-11 length stream. New format magic; legacy formats remain supported, older readers reject Q4. E8 compact indexes, packed directory and replacement pool, bounded redo, shared journal reservation, cache-advice windows, native replay validation, and staged global preflight/inversion. Each selector and each authoritative replacement value is physically inverted; no lazy global flag, generator-backed read or virtual capacity. Standard 4,000 flips left no relocated frames in the full run; separate profile/fault tests cover relocation and corruption rejection. Recoverable inversion is forward-only and cooperative, not cross-shard atomic mutation, guaranteed power-loss durability, or progress on a fully exhausted filesystem. The original native-performance target remains unqualified. See [Q4 qualification](README-q4.md), [capacity engineering](README-capacity.md), [unified qualification](README-unified.md), [performance](README-performance.md). Historical research READMEs describe their earlier stage and are not current record statements.

## Evidence and reproduction

`evidence/result.json` is the exact final result; `evidence/plan.json` records the exact source and binary fingerprints and live placement. `evidence/receipts.jsonl` contains all successful stage receipts. The reversible gzip/base64 text chunks preserve all 719 raw run files byte-for-byte, including stage logs, results, interruptions and driver logs. Restore with `python restore_evidence.py NEW_DIRECTORY` and verify each digest. `evidence/phase-timings.json` records the stage breakdown. The original live plan is also restored exactly. Raw sizing CSV digests are in `q4-evidence/raw-sizing-SHA256SUMS`; the downloadable standalone archive includes the raw rows, which are not stored as expanded CSV in GitHub. Regenerate with `size_q4.py` in bounded ranges (0,12000,...,168000), then compare the digests.

Linux disposable sandbox only; do not run on production or personal machines. `sha256sum -c SHA256SUMS`; `make -j2 all`; see Q4 research instructions for the sanitizer, recovery and native comparison suite. Refresh placement with `python placement_full54.py > NEW-PLAN.json` after sizing. Use a fresh `v54-q4-smoke-*` name and `python full_run54.py NAME setup NEW-PLAN.json` first, then bounded `next` calls and `status`. Full target name `v54-q4-715-*` requires fresh measured admission and exclusive ownership; this is not a generic user-facing large-allocation command. The archived plan is evidence, not a reusable allocation permit.

One outer tool timeout occurred after preflight shard 04's read-only validation and before the monitored receipt. With all locks held, identities rechecked and no physical redo/barriers present, only the read-only cursor was rewound and the interrupted log/marker preserved, then validation was rerun successfully. No physical data rollback or unlogged inversion was involved. All 179 final receipts and their exact log hashes were checked.

Original B1 record remains 375,004,332,032 bits (V34); 400B B1 is still the graduation goal. Workload-specific compression is not arbitrary-data capacity. The 715B endpoint is a qualified record, not a demonstrated maximum.
