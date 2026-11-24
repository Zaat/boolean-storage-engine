# V20 — archived release

Native disk streaming and out-of-core readback; 68.72B verified.

Original files are preserved unchanged in `original/`; C/C++ readability copies are in `formatted/`. Python is preserved without reformatting. The historical raw logs are authoritative, not newly executed results.

## Original release notes

[Original notes](original/v20_README.md)

# V20: native packed out-of-core benchmark

V19 native format and compression retained. New streaming initialization writes packed extents directly in 4 MiB batches, including the persistent 16-byte/page index. No procedural substitution: every block is physically encoded. Deterministic original values are used only to construct input and check output. New read-only worker pool uses O_DIRECT, one 24 KiB aligned scratch allocation per worker, and preserves result order. The pool is valid only while writes and migration are quiescent; not a concurrent read/write API. This benchmark runs on a single local allocation, not distributed helpers.

Measured on 8 GiB logical / 68,719,476,736 bits, 6,563,885,056 bytes disk allocation at initialization. Two trials each for 1, 8, 32, 64 readers, 6,000 lookups each, all verified. Native V19 buffered grouped update path: 4,000 flips including a duplicate pair and boundary addresses, synchronized. 1,815.67 flips/s, 2,946 direct encoded mutations, 1,054 fallback modifications. The original end-to-end command was interrupted by the execution timeout during its slower per-page verification; the backing file survived. A separate windowed verifier reopened that exact synchronized file and verified every word against original plus all 4,000 flips in 11.576817 s, zero errors; it deleted the backing file only after success. Peak RSS of verifier only 25,344 KiB (not the overall benchmark's peak). No claim of new maximum capacity or full-scale throughput record. Clean-sync persistence only, not crash atomic. Runtime automatic tier migration and adaptive I/O scheduling still pending.

## Reproduce
Requires Linux, GCC, x86-64 AVX-512/BMI2 supported by original codec. Run with enough free disk (~6.2 GiB for the example); path must not exist. Use separate stages to avoid tool timeouts.
```
gcc -O3 -march=native -pthread v20_large.c -o v20_large
gcc -O3 -march=native -pthread v20_verify.c -o v20_verify
V20_SPLIT=1 ./v20_large 8192 /path/to/new/benchmark-file
./v20_verify 8192 /path/to/new/benchmark-file
```
The verifier is specifically for the synthetic workload and update sequence in this benchmark; it is not a general file-checking utility. The input is deleted only after a successful verification; use a disposable file exclusively. `v20_large_results.txt` is the original partial log, `v20_verify_results.txt` records successful completion of the separate verifier. `v20_smoke.txt` contains the initial smaller interrupted read-only test, not a complete benchmark. OS page cache and filesystem device behavior vary.

## Files

- [hybrid_v18.c](original/hybrid_v18.c)
- [v18_point.h](original/v18_point.h)
- [v19_native.c](original/v19_native.c)
- [v20_README.md](original/v20_README.md)
- [v20_large.c](original/v20_large.c)
- [v20_large_results.txt](original/v20_large_results.txt)
- [v20_smoke.txt](original/v20_smoke.txt)
- [v20_verify.c](original/v20_verify.c)
- [v20_verify_results.txt](original/v20_verify_results.txt)
