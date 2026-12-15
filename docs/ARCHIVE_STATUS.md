# Archive status

- 21 numbered release snapshots (V5–V25), plus V10-R research.
- 236 original-file entries, including dependencies repeated across snapshots.
- 94 C/C++ source/header copies passed the conservative lexical whitespace check; 0 retained original formatting because the check failed.
- Historical Python files are unchanged. Clang-format is not installed in the reconstruction environment; repository includes configuration for future standard formatting.
- Tags are reconstructed snapshots, not fabricated historical commits.
- Older-chat sources are inventoried separately; raw download denied in this session.

## Packaging validation

The formatted V25 source compiled locally and passed the 320 codec round trips plus a fresh 167,772,160-bit hybrid smoke run (48,000 sampled reads, 4,000 flips, three full readback passes). See `V25_PACKAGING_SMOKE.txt`. Other archival versions were not rerun.

## V26 addition

V26 is the first new GitHub-managed development release. Its original source dependencies and raw logs are archived separately under `releases/v26/original/`. Previous counts above describe the historical V25 reconstruction. New source follows the existing project style; no automatic clang-format was available in the benchmark environment.

## V27 addition

V27 adds 27 checksummed original source/log entries. Source and documentation published together. No clang-format binary available; new code uses the repository style.

## V28 addition

V28 adds 25 checksummed original source/log entries, budget tests and near-capacity runtime evidence.

## V29 addition

V29 adds 45 checksummed original source/log/script entries; full-inversion and repeated sparse-sync evidence.

## V30 addition

V30 adds 48 checksummed original source/log/script entries, byte-equivalent initialization tests, and the new all-time physical-inversion capacity record.

## V31 addition

63 checksummed original source/log/script artifacts, entropy audit, cross-format tests and new full-inversion capacity record.

## V32 addition

The `original/` snapshot retains exact benchmark source and raw logs, including the interrupted near-capacity run. Maintained `src/` is Clang-formatted using the installed clangd 17.0.0 formatter, with semantic comments and token-equivalence checks. Historical originals and tags were not changed. Full regression suite passed after formatting. Both prior bucket and hybrid family text-recovery archives are on GitHub; see [legacy recovery](LEGACY_RECOVERY.md).

## V33 addition

Adaptive physical store and test harness, final source dependencies, early and final raw benchmark logs, mixed-mode/format checks, sanitizer and full regression evidence. Prior compression probes are archived separately in `research/compression/`.

## V34 addition

70 checksummed source, script and log artifacts. 375,004,332,032-bit physical capacity verified before and after complete inversion; guarded attempts, intermediate 128 KiB run, final regression and original successful source retained. Maintained source formatted using clangd with token equivalence; capacity graphic rendered and inspected at 900 and 450 pixels.

## V35–V50 experimental lineage

See [changelog](../CHANGELOG.md) and [progress](PROGRESS.md) for branch-specific history. V49 (47 files) and V50 (118 files) exact source/evidence are published together in the V50 branch. All 165 Git blob hashes verified against local files at commit 80de67b879c134aaa8d7d80e9ff158ab49145e7e. Both release checksum manifests are included; V50 fresh small two-shard reproduction passed. The historical V49 transfer failure is resolved in this branch. V50 verified B2b 400,002,383,872 bits; huge payload is intentionally excluded. Older tags and manifests remain historical; V45 full binary transfer remains unresolved.

## V51 addition

120 exact source and evidence files including 119 checksummed entries, 52 stage logs and 52 supervisor records. All Git blob hashes verified at 5fef0d52327e9102bda82981212f49c7a0b1fc21. Full 567.720B B2b physical validation passed. V51 archive excludes 30.90 GB payload; sandbox retention not guaranteed. Stable main unchanged.

## V52 addition

141 exact source and evidence files, including 140 checksummed entries, 56 stage logs and 56 supervisor records. Git blob hashes verified at 6949786f867d6a57862e02d39fe5db0794cf91a5. Complete 600.004B B2b hybrid validation passed. One interrupted read-only check safely repeated; partial log retained. Payload excluded; RAM-backed portion volatile and sandbox retention not guaranteed. Stable main unchanged.

### V52 commemorative follow-up

600B milestone graphic and six checksummed/readback-verified research files in `research/v52-650-700/`. Separate from the immutable V52 release evidence, no new numbered release. No payload uploads or changes.

### V53 pre-release design research

Four exact research files (design, disposable redo prototype, logs and checksums) under `research/v53-design/`, no new numbered release. V52 source/evidence unchanged; live payload excluded and unmodified. Recovery prototype does not establish full engine migration or power-loss durability.

### V53 integrated engineering pre-release

53 exact source/log/checksum files in `research/v53-engineering/`, not a numbered release. V52 original evidence preserved; original backing absent in current sandbox following reset. No payload included.

### V53 extended engineering candidate

103 exact source/evidence files in `research/v53-extended/`; full downloadable/Library archive contains 114 files, including 11 large per-group planner CSVs omitted from GitHub. Segment hashes and summaries, exact placement and all qualification logs included remotely. No numbered release or live payload; V52 record preserved.

## V53 addition

255 exact release files (254 checksummed entries), including 110 stage logs, 110 supervisor records, source, audit and checkpoint metadata. Git hashes verified at e9d54b4c4c68eb97377f2a32209cf23968a45a6f. Full 700.004B verification passed; earlier design/integration/extended research archives remain separately preserved. The 11 large per-group sizing CSVs remain in the complete extended candidate archive/Library, with segment hashes in GitHub. No payload upload. Stable main and historical tags unchanged.

## V55 addition

The complete 2026-12-05 sealed 750B archive is preserved byte-for-byte in ten binary parts, with a checked restore utility and independent original archive manifest (837 files, including 665 raw full-run evidence files and 183 receipts). Readable source mirrors and result summaries are in releases/v55. All 133 Git tree entries (132 root manifest entries plus the manifest) matched local blob hashes. Fresh build and bounded physical smoke passed. Full payload excluded; original V54 and B1 evidence remain unchanged.
