# V41 — resource-efficient execution (experimental)

V34 remains the verified simultaneous capacity record: 375,004,332,032 bits. V41 is a standalone mixed-tier probe, not a validated native V40 build. No new capacity record. Sandbox only.

## Native source recovery

Recovered the existing ChatGPT Library V25 Git bundle (main head 191bcaa442b156c3472c07c1f2c187b7534ab4c8). Local make build test smoke passed 160 codec patterns, 320 physical inversion roundtrips, 48,000 reads, 4,000 point mutations and 167,772,160-bit full verification. The complete newer dependency tree still needs restoration; direct sandbox Git access fails DNS. Original Library file left intact; temporary checkout removed. No Newt access.

## Physical mixed-tier benchmark

One trial each in V40, V41 direct, V41 bounded-buffered order. All 17,179,869,184 bits (4096 x 512 KiB blocks, 3584 disk/512 RAM) materialized simultaneously, identical distribution and mutation addresses. Full pre/post verification, 4,000 point flips, 52,000 stored-word checks each state, persistent disk index and pool reopen, physical inversion of base and replacements. No generator reads.

| Metric | V40 original | V41 direct | V41 bounded buffered |
|---|---:|---:|---:|
| Sampled extra cgroup peak, bytes | 1679798272 | 209104896 | 235233280 |
| Peak RSS, KiB | 203132 | 204348 | 204316 |
| Base disk allocation, bytes | 1431404544 | 1431388160 | 1431388160 |
| Disk pool allocation, bytes | 16384 | 16384 | 16384 |
| Mutation seconds | 0.437625 | 2.292865 | 0.896613 |
| Inversion seconds | 0.643422 | 5.525455 | 5.704064 |
| Pre/post full scan seconds | 1.530141/0.936292 | 2.795019/1.754072 | 2.118548/2.063401 |
| Submitted base mutation bytes | 2599 | 10645504 | 2599 |
| Relocations and verification errors | 0 | 0 | 0 |

V41 uses eight-byte extent entries, packed RAM arena, a reusable 2 MiB I/O window, fixed-footprint replacements. Direct uses aligned sector reads and read-modify-write; bounded buffered uses 8 MiB I/O waves and best-effort file-specific cache advice after syncing own dirty writes. Peak delta reductions 87.55% and 86.00% mainly avoid duplicate reclaimable file cache; not permanent backing savings. Actual cgroup peaks may exceed sampled values. Unrestricted buffered V40 faster in this single trial per method; do not claim speed record. Both V41 modes passed ASan/UBSan/leak tests at 83,886,080 bits. Zero new OOM events. Scratch backing files deleted.

## Tier-aware preflight

Native SIMD planner reproduces 376,002,576,384-bit target (89646 blocks), predicts 35,803,180,976 padded payload bytes. Runtime 0.489 s; peak RSS 1408 KiB. Includes 8-byte extent indexes, disk header, 4 KiB rounding, 65536-byte disk pool budget, 128000-byte RAM pool budget, and 16 MiB workspace. Exact prediction for 17.18B: padded payload disk 1431354384 + RAM 204501808; predicted disk with header/index and rounding 1431388160, actual identical.

Measured disk available 32023474176, RAM available 3739619328; target shortfall 58774528 bytes with zero additional tier reserves, 92328960 bytes with 16 MiB per tier, 125879296 bytes with 32 MiB per tier. Modeled maximum 375029497856 bits with 16 MiB per tier, not physically verified. No 376B run started. Measurements are snapshots; actual native overhead may differ. After cleanup: disk available 32028631040, memory.current 550690816, memory.max 4294967296; no OOM events.

Exact tested stream probe, baseline, planner, reproduction script, raw logs, sanitizer outputs and SHA256 manifest in conversation artifact v41-resource-efficient.zip. Next: restore the current native dependency tree using the recovered V25 bundle and GitHub connector, then native build and tests; rerun tier preflight and attempt 376B only if fit with reserves. No external compute or personal-device testing.
