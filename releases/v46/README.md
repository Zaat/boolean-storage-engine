# V46 — benchmark expansion and codec weakness discovery

## Result and provenance

Research-driven benchmark expansion; no new encoding modes, no change to legacy defaults or 400B graduation criterion. Frozen pre-test specification: `docs/BENCHMARK_SUITE.md` on branch `v46-benchmark-suite`, commit e2b20b2c91cbd65b9bd1604b2a2b260cc95981be. B4 real-world data still pending; B2/B3 are synthetic models, not independently validated application distributions.

Current sandbox CPU exposes AVX2/BMI2 but not AVX-512. Therefore the actual screening uses a portable scalar transcription of the V45 extracted codec format (modes 0/1/2/3), with unchanged V40 point-mutation and replacement-word routines. The original SIMD codec header is preserved for comparison, not compiled or run; no byte-for-byte AVX-512 comparison made here. The baseline harness is disk-only rather than the mixed-tier capacity engine. Timing must not be compared with V34/V45 native or SIMD runs. Original V34 verified capacity record 375,004,332,032 bits unchanged. No 376B attempt.

11 trials (two fixed seeds each except B1 historical seed 0), each with 64 x 512 KiB logical blocks = 268,435,456 simultaneous bits in an actual file. 16-byte per-block extents persisted, actual st_blocks*512 logged. Each trial performs 4,000 point flips including endpoints, duplicate and block boundary; 48,000 sampled word reads plus 4,000 mutation addresses in each of two fully verified states; physical inversion of encoded base and replacement words, clean close/reopen and pool reload. Expected values generated solely for initialization and oracle. All 11 passed, zero base-file growth, zero errors. 44,000 flips, 1,144,000 sampled word checks in screening runs. Three further ASan/UBSan/leak checks (raw, packed and clustered) passed. No OOM. All temporary backing files removed.

## Mean measured payload ratio (percentage of 33,554,432 raw bytes)

| Profile | Existing format | Zstd level 1 | LZ4 default |
|---|---:|---:|---:|
| B0 independent | 100.003% | 100.004% | 100.392% |
| B1 legacy | 76.178% | 81.993% | 85.472% |
| B2a Markov p=1/4 | 100.003% | 84.086% | 100.392% |
| B2b Markov p=1/16 | 99.885% | 43.725% | 68.909% |
| B2c Markov p=1/64 | 65.065% | 20.458% | 33.978% |
| B3 mixed density | 87.229% | 58.533% | 72.851% |

Existing format uses 8-byte padded payload including block headers, excludes index and sidecar; Zstd and LZ4 use independent 512 KiB compressed frames/blocks, excluding index/alignment and mutation metadata; round-trip checked but not persisted or mutated. Reference compression ONLY; LZ4 API returns raw blocks, not framed files. All raw logs include actual disk allocation/index/pool; header refers to LZ4 blocks as frames for compatibility with log. Density approximately balanced on all profiles; actual transitions and uniform-word counts logged. Transition count includes initial bit compared to zero and across independent block resets. 400B model: 50 GB raw, 35.7 GB available backing implies ~71.4% max ratio BEFORE overhead. B2b reference ~21.86 GB, B3 reference ~29.27 GB, showing opportunity not an engine record. B2c existing format ~32.53 GB modeled, already has capacity potential but is the strongest correlated synthetic profile, not a substitute for B1 or general-purpose 400B. No full-scale extrapolation claimed verified. Existing codec beats both generic references on B1; preserve specialized path. Build warnings are formatting of an unbraced loop on a long line and unused AVX512-specific scalar_rank flag; sanitizer passes; see build-warnings.txt. No speed record claimed (one run per seed, no matched repeats).

## Next iteration priority

1. Target B2b and B3, not only the easiest B2c. Start with inexpensive independently addressable microsegment reference: raw vs existing vs LZ4/Zstd; assess 4/16/64 KiB segment size; include real index, checksums, decoded workspace, sidecar and disk allocation. Retain direct fixed-length updates where applicable; for compressed blocks benchmark real recompression or bounded replacement pool. Verify physical inversion, including real data bits and replacement values, not just lazy orientation flags.
2. Research transition-mask representation for Markov profiles (physical first bit plus encoded transition bits, independently decodable microsegments). A complement mathematically changes the anchor, not transition bits; document semantics and do not use this as a shortcut to claim prior physical inversion workload equivalence. Test mutable performance before promotion. Consider sparse/minority positions and run boundaries; keep raw fallback. RRR/entropy encoding only after simpler measurable baselines. 2026 hybrid bitvector paper: https://doi.org/10.4230/LIPIcs.SEA.2026.12 .
3. B4 independent real corpus (https://lemire.me/data/realroaring2014.html), freeze exact source files, universe definitions, provenance and checksums before testing. Avoid padding, duplication or sorting to create easy records. Keep separate labels and original B1 record. No alternate compute or Newt access. No changes to installed packages or sandbox limits. Exa unavailable; ordinary web research used. All results archived here; GitHub branch remains experimental, main unchanged.
