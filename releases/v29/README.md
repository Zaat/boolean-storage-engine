# V29 — Bounded verifier and sparse index synchronization

V29 adds an explicit verification window setting and two experimental point-update paths. The physical distribution, disk format, V28 automatic budget estimator and V25 bulk scheduler are unchanged. No lazy inversion or generator substitution.

## Changes and limitations

- `V29_VERIFY_KIB` selects a power-of-two verification window between 16 and 4096 KiB, default 4096. Each of four verifier workers allocates its own window; smaller windows reduce process RSS but can slow large scans. The complete verifier still decodes every word, compares against the independently calculated reference plus every applied flip, and checks that all flips were consumed.
- `V29_AIO_WRITE=1` submits a bounded batch of aligned direct reads before mutation; payload writes are exact buffered ranges with final synchronization. This is not continuous asynchronous writing. The AIO path was slower than the buffered baseline and is opt-in.
- `V29_SPARSE_SYNC=1` collects unique sorted changed index entries, merges nearby metadata writes within a small region, and synchronizes once. Requires a quiescent disk-only store with an empty cache. High fragmentation triggers full legacy synchronization and compaction. Reopen reconstructs and validates the full extent layout. No format change, concurrent readers/writers or crash-atomic guarantee. Sparse sync remains opt-in pending repeated larger measurements; physical payload writes are unchanged.
- New code follows the repository's existing style; clang-format was unavailable. All tests ran in the Linux benchmark environment, not Newt.

## Results

- 9.13B matched AIO experiment (two trials per path): buffered mean 13,026.60 disk flips/s; AIO mean 2,353.35/s. All four full readbacks passed. OS caching differs; not a controlled device-only comparison.
- 9.13B matched verifier (two trials per window, same buffered writer): mean peak process RSS 73.83 MiB (4 MiB) vs 64.83 MiB (1 MiB), mean full scan 1.0393 vs 1.0505 seconds. All passed. Peak RSS is process-wide, not just the verifier.
- 34,896,609,280-bit sparse-index comparison: two baseline and two sparse trials, mean disk flips/s 9006.30 vs 8010.55; sparse index writes 8968 bytes vs 2097152 full-index bytes (99.57% less metadata submitted). Payload write bytes identical. All complete scans passed. Index bytes submitted are not measured SSD traffic. No sustained speed record claimed.
- Four repeated 134,217,728-bit transactions (4,096 total flips, boundary and duplicate parity checks), alternating buffered/direct reads, with sparse sync and a fragmentation-triggered full-sync fallback; all four clean reopens and complete scans passed. Two additional smoke tests (167,772,160 bits) with both bulk paths passed.
- 320 codec round trips, 5,120 arena checks, and 498 budget/boundary/queue cases: zero errors.

## Near-capacity verification

Automatic plan used 39,891 MiB logical disk and 4,495 MiB logical RAM, with explicit 64 MiB RAM and 32 MiB disk reserves (tighter than defaults). **372,336,754,688 physically stored bits**, 48,000 sampled reads, 4,000 physical flips, 39.638847 s full post-update scan, 31.112656 s physical inversion (11.967 logical Gbit/s, 31,922,318,480 disk payload bytes submitted), and 33.725079 s full post-inversion scan after disk reopen. Both complete scans: zero errors and 4,000 flips consumed. Peak process RSS 3,580,116 KiB; actual disk allocation 31,945,424,896 bytes, RAM payload 3,597,272,960 bytes, combined index 22,725,632 bytes. No additional OOM events. Exit 0, backing file removed. V24's all-time 373,024,620,544-bit record remains unchanged; this is a new native full-inversion capacity milestone (+2,004,877,312 bits over V28). Different allocation and window conditions, not a matched V28 speed comparison.

The full run used the preliminary V29 build with 1 MiB default windows and the unchanged legacy writer; the final code makes 1 MiB opt-in and adds sparse synchronization. Setting the explicit window reproduces the full-run code path. Earlier AIO trials predate sparse sync and final option dispatch; the final combined AIO/sparse smoke and repeated transactions verify the packaged code.

## Reproduce

Linux x86-64, GCC, AVX-512/BMI2/VPOPCNTDQ, OpenMP, Linux AIO. Fresh disposable paths only. Do not run near-capacity tests on shared or production storage.

```sh
gcc -O3 -march=native -pthread -fopenmp v29_hybrid.c -o /tmp/v29hybrid
gcc -O3 -march=native -pthread -fopenmp v29_write_test.c -o /tmp/v29write_test
/tmp/v29write_test /tmp/fresh-test.bin
V29_SPARSE_SYNC=1 V26_COMPARE=1 /tmp/v29hybrid 16 4 /tmp/fresh-smoke.bin
V29_SPARSE_SYNC=1 V29_AIO_WRITE=1 V26_COMPARE=1 V26_DIRECT=1 /tmp/v29hybrid 16 4 /tmp/fresh-direct.bin
# Only in a disposable constrained benchmark environment:
MALLOC_ARENA_MAX=2 V28_RAM_RESERVE_MIB=64 V28_DISK_RESERVE_MIB=32 V25_CHUNK_MIB=1 V29_VERIFY_KIB=1024 /tmp/v29hybrid auto auto /tmp/fresh-full.bin
```

The archived `run_full.sh` and `run_tests.sh` are raw session scripts, with sandbox-specific paths and the preliminary binary path; use the commands above for portable reproduction and remove only task-owned scratch files afterward. Original logs and source SHA-256 retained. GitHub CI status and tag publication are tracked separately.
