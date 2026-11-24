# V40 — fixed-footprint physical mutations (experimental)

First zero-relocation milestone in a matched physical mutation probe. Stable main and V34 capacity record (375,004,332,032 bits) unchanged. Not a new capacity record. Sandbox only.

## Measured result

4,096 x 512 KiB logical blocks = 17,179,869,184 simultaneously materialized bits; 3,584 disk blocks, 512 authoritative RAM blocks. Four fresh-file trials in baseline/V40/V40/baseline order. Same V34-compatible extracted codec and exact V34 point mutation logic, same 4,000 point addresses (including endpoints, tier boundary, repeated address). Baseline uses direct-byte writes where possible, otherwise decode/reencode, append growing extents, punch retired whole 4 KiB sectors. It does **not** implement the complete native V34 free-extent reuse or grouped AIO path. V40 uses explicit authoritative replacement words for otherwise unsupported stable-length changes, preserving base allocation.

| Metric | Baseline | V40 |
|---|---:|---:|
| Initial disk allocation | 1,431,404,544 B | 1,431,404,544 B |
| Base allocation growth | 5,070,848 B | 0 B |
| Disk sidecar allocation | 0 | 16,384 B |
| Disk block relocations | 856 | 0 |
| Base file length growth | 343,636,808 B | 0 |
| Base RAM allocator usable-size growth | 312,128 B | 0 |
| Reserved record RAM (including disk record cache) | — | 128,000 B |
| Submitted disk mutation data (base, excluding index) | 346,037,304 B | 2,599 B |
| Submitted disk sidecar header and records per save | 0 | 13,840 B |
| RAM reencode bytes | 56,281,781 | 0 |
| Mean mutation seconds (2 trials) | 1.264655 | 0.5940865 |
| Peak process RSS range (KiB) | 225,656–225,788 | 202,876–203,008 |

99.6769% reduction in additional disk allocation; 2.1287x mean mutation speed (only two counterbalanced pairs, appreciable timing variability). 863 disk and 140 RAM replacement records; each 16 bytes. Actual disk allocation via st_blocks*512; submitted writes are not SSD traffic. RAM usable size is not total cgroup charge. Base encoding density unchanged. Per-tier pool limit 4,000, repeated changes replace existing value; bounded overflow rejects new growth-prone mutation without modifying base. Disk sidecar clean-save/reopen with exact size, sorted/range checks and checksum, not crash-atomic.

Every trial passed two full decoded word scans (pre/post physical inversion), 52,000 direct stored-word checks in each state (48,000 sampled addresses plus 4,000 mutation addresses), and all 4,000 flips consumed. Real index reopened, disk pool reloaded, deliberate corrupt sidecar rejected/restored. Control cases all four modes, 0–3 literal tail, every word in seven blocks, repeated flips, saturation. ASan/UBSan/leak checks passed at 83,886,080 bits. No new OOM. All scratch files removed.

## Source and next gate

[src/v40_pool.h](../../src/v40_pool.h) and [src/v40_mutation.h](../../src/v40_mutation.h) are the tested components. [Native adapter](../../src/v40_native.h), [native benchmark candidate](../../src/v40_hybrid.c) and guarded native format magic in [v24_native.h](../../src/v24_native.h) are integrated at source level only, **not yet compiled or run**. New magic prevents old native reader from interpreting a sidecar-dependent base as ordinary V34. Generic V19 APIs are not sidecar-aware. No transactional recovery claim. Native wrapper uses 512 KiB blocks and checks pool after close/reopen, verifies modified words, physically inverts base and replacements. Do not use native candidate for important data.

Sandbox cannot resolve github.com and full native source dependency tree (18 files) is not mounted. Full native build is blocked on safe source transfer; no external compute or personal devices used. Full exact tested probe, source dependencies, raw logs, reproduction script and SHA256SUMS archived in conversation artifact v40-fixed-footprint.zip. GitHub logs below document the four matched runs. No claim that the standalone test proves the native allocator, production workload or 376B. Initial resource deficit ~25 MB plus reserves remains; mutation savings reduce post-initialization overhead, not initial entropy. Next V41 native build, measured tier budgeting and minimal-memory path, then gated 376B. See [sandbox-first roadmap](https://github.com/Zaat/boolean-storage-engine/blob/docs/roadmap-v40-v45/docs/ROADMAP.md).
