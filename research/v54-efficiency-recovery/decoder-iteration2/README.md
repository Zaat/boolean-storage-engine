# V54 decoder optimization iteration 2 — research only

Baseline: exact tagged V53 source (254 SHA-256 entries checked). Previous candidate: integrated V54 from research/v54-efficiency-recovery/v54-next/integrated. Changed only golomb11.h: decode prefix/remainder together on bounded fast path, validate every explicit selector byte for canonical alternating runs before decoding, process run pairs with one output fill per pair. No new format, no lazy inversion, no changed corpus. Old decoder retained as golomb11_reference.h. Candidate is opt-in; V53 remains official.

## Results
Eight full sequential trials of 1,610,612,736 simultaneous B2b bits per trial, 384 groups, two workers, frozen seeds 0 and 15111065706836454659, order base/old/new/e8 then e8/new/old/base. Guarded 1 GiB disk and 512 MiB RAM reserve, 25s per stage. All 40 completed stages pass, no new max/OOM events. First batch was stopped by outer execution timeout after six trials; incomplete seventh trial excluded; last two rerun separately, with tool gap. No strong statistical speed claim; timings include supervisor polling and process launch. All backing allocations identical across seeds for each mode.

| Mode | Mean seconds | Actual allocated bytes |
|---|---:|---:|
| V53 PAIR3 E16 | 5.062039 | 76537856 |
| V54 PAIR3 E8 | 4.982537 | 76144640 |
| Previous V54 G11 E8 | 6.277350 | 75448320 |
| Optimized V54 G11 E8 | 6.005275 | 75448320 |

E8 saves 0.514% at this scale; 1.57% lower elapsed in this run but prior 4.83B results variable. G11 E8 saves 1.423%; optimized variant 4.33% lower elapsed than old G11, still +18.63% vs V53, fails <=5% regression gate. Peak RSS <=95,520 KiB, max sampled cgroup 663,453,696 bytes across all trials. No new capacity claim. 60 ASan/UBSan small stages and six invalid format tests passed. 30 paired phase checks across six frozen profiles (4 groups, seed 0) compare SHA-256 of base and pool after each stage; all match exactly. This is not exhaustive malformed codec validation. No integrated recovery or API changes; pursue E8 timing replication and engine redo integration next. No full-scale attempt or release.

## Reproduce
Use Linux GCC, OpenMP, libzstd. Copy all headers from releases/v53/src/ plus staged54.c from prior integrated candidate into a disposable directory; copy golomb11.h and golomb11_reference.h from this checkpoint. Build base from releases/v53/src/staged53.c; build old and new from staged54.c with reference and optimized headers respectively. Use -O3 -march=native -DBLOCK_SHIFT=12 -fopenmp -lzstd, and sanitizer flags -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer -no-pie. Place binaries base, old, new, san alongside bench54.py, guard54.py, compare.py, exact.py. Run guard54.py ./san ./base (use absolute paths), exact.py, compare.py in separate disposable copy; historical logs not overwritten. Compare script's eight-trial batch may exceed tool timeout; run independent trial batches if needed. No external compute or personal devices used.
