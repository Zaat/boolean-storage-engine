# V48 — capacity-first review and bounded run-token experiment

## Decision and primary capacity status

Executed the approved `docs/V48_DECISION.md` in order. V34 remains the official B1 record: 375,004,332,032 fully verified simultaneous bits (99.735194689% of 376B; 93.751083008% of 400B). Delta 0. Gaps 995,667,968 and 24,995,667,968 bits. No change to V99/1.0 graduation or workload/environment rules.

Stage A **partial / blocked**: restored existing V25 bundle at 191bcaa442b156c3472c07c1f2c187b7534ab4c8, verified seven native dependency blob hashes differ from V34. GitHub connector reads exact V34 source metadata at 3b785f479b46bc2079653681cb47d20b058f21d9, but current sandbox direct GitHub DNS lookup failed. No V34 native build or test. No assumption of V25 compatibility. Current CPU AVX2, not AVX-512. Removed scratch checkout and duplicate bundle after audit. Next obtain exact source archive via supported authorized upload, verify hashes, then portable/native build. `native-recovery.txt` preserves evidence.

Stage B **NO_GO** for 376B: adapted exact V45 planner to scalar SplitMix size counting only (original and adapted source included); output matched historical exact payload 35,803,180,976 bytes for 376,002,576,384 rounded bits. Current sample disk available 32,023,326,720, cgroup max 4,294,967,296, current 512,368,640; available RAM 3,782,598,656. Planner workspace 16 MiB, RAM pool 128000 bytes, disk pool 65536 bytes. Exact modeled tier deficits: 15,795,200 bytes at zero additional reserves; 49,349,632 at 16 MiB each; 82,899,968 at 32 MiB each; 150,008,832 at 64 MiB each. 16 MiB model max 375,482,482,688 (478,150,656 above current official record but unverified; no native integration and transient timing validation). Do not treat this as safe guaranteed capacity. 64 MiB model max 374,425,518,080. No large allocation attempted. See plan376.txt. A fresh snapshot is needed before a future run. No external environment or system changes.

## Stage C — causal hypothesis and implementation

V47 B2b already has modeled backing fit but expensive Zstd initialization, decoding and inversion. Test one bounded candidate, run6: every 6-bit token explicitly stores a Boolean polarity and run length 1..32. Independently decodable 4 KiB microblocks; uint32 token count, packed LSB-first tokens. Select based only on encoded size (bounded trial 47% of raw bytes, padded size smaller than legacy extent), otherwise use V47 raw/legacy/Zstd selection. No generator use in data reads, updates or inversion; frozen B2b corpus and query addresses unchanged. This is a new optional format mode (mode 3; V47 readers reject unknown mode), not a replacement for B1 native storage. Same inherited experimental disk-only harness, native-endian framing, no crash atomicity. Mutations use authoritative bounded full-word replacement pool, not unlimited sustained updates. Inversion physically flips each stored token polarity (and all replacement words) using fixed packed masks. No global orientation/anchor flag; direct physical transformation equals exact encoding of independently complemented input as tested in unit suite. Frame length unchanged, one authoritative representation. Unlike earlier proposed decode/recompress, direct transform is valid because every token carries its own actual value; test proves byte equivalence. No change to legacy baseline default.

## Measured results and acceptance

Four counterbalanced matched pairs, both frozen B2b seeds, 268,435,456 bits per trial, same binary modes 1 (V47) and 2 (run6 candidate), actual storage, complete physical inversion, full pre/post verification, 4,000 flips, 48,000 sampled reads + modified-word checks and 4,096 extra random reads per orientation, close/reopen. Mean total wall time 1.2700 -> 0.6925 s (-45.47%); mean allocated bytes 15,943,680 -> 14,678,016 (-7.94%). All eight passed. Larger matched pair at 4,831,838,208 bits, seed 0, candidate first then control:

| Metric | V47 mode 1 | V48 mode 2 |
|---|---:|---:|
| Total elapsed wall seconds | 22.22 | 10.87 |
| Allocated base + pool bytes | 285847552 | 263081984 |
| Allocated/raw | 47.3273% | 43.5581% |
| Initialization seconds | 10.979972 | 5.476579 |
| Physical inversion seconds | 5.378385 | 0.183764 |
| Both full scans seconds | 4.460587 | 3.871990 |
| Both extra random reads seconds | 0.090261 | 0.092641 |
| Mutation seconds | 0.044232 | 0.037005 |
| Peak RSS KiB | 4608 | 4352 |
| Verification errors | 0 | 0 |

Actual -51.08% elapsed, -7.96% allocated backing; inversion ~29.27x faster. Meets >=25% lower complete elapsed and <=5% storage growth. Random reads slightly slower in this scale pair (~2.64%); do not claim improvement on every metric. One larger pair, not robust large-run timing replication. All eight screening, two large, one smoke and five sanitizer full trials pass (16 full trials; 64,000 flips; 1,795,072 sampled/modified/extra random word checks). Unit tests cover eight data patterns, malformed count/length/run sum, exact byte-identical complemented encoding, double inversion, bounded pool saturation and repeat writes. ASan/UBSan/leak checks passed for profiles B0/B1/B2b/B2c/B3. No new OOM events; backing files removed. Existing scalar_rank unused warning. No tested B1 native improvement, no default promotion there. B3 independent alignment concern and B4 actual data pending.

## How this helps and next decision

B2b secondary maximum verified size unchanged at 4.831838208B (1.20796% of secondary 400B); real improvement in time and allocated bytes at same size. Model at 400B from measured allocated size: 23.66 -> 21.78 GB, whole-wall linear extrapolation 30.66 -> 15.00 min, excluding scaling/resource contention effects. With old illustrative 4-minute budget, would still need about 3.75x throughput; do not claim a 400B run fits time. No record from estimates. V48 candidate retained as optional B2b mode, no universal default. Next compare bounded 2/4-worker pipelined initialization and verification only if measured time bottleneck/actual runtime budget supports it; consider a useful intermediate larger verified secondary record instead of repeated tiny optimizations, with fresh guards. Primary exact source recovery and reassessment remains P0; if same-envelope blocker persists, present authorized zero-cost cloud options separately for user approval. No new release for paperwork alone. Newt untouched.
