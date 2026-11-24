# V22 — bounded parallel writes and 38 GiB native persistent capacity

Uses V19 packed format and V21 parallel streaming initialization/read-only native AIO. V22 adds grouped write pipeline: sort by logical page; load and mutate pages in parallel; allocate replacement extents with a single owner; write exact, nonoverlapping byte ranges in parallel; synchronize before closing. Default uses buffered pread/pwrite and final sync; V22_DIRECT=1 uses O_DIRECT reads and synchronization after each batch. This is concurrent blocking I/O, not a continuous kernel AIO write queue. No concurrent external access, no crash-atomic transactions. Reopen verification uses unchanged V21 independent scanner. The data generator is only used for initial loading and independent validation. The codec supports raw fallback, but capacity is measured using the unchanged compressible workload.

## Actual test results
- v22_matched.txt: two V21-style single-owner and two V22 direct-read/parallel-write trials, each 1 GiB logical, 4,000 flips and entire reopened file verification. The direct mode had per-batch sync.
- v22_buffered.txt: four V22 buffered trials, 4/16/32/16 workers, 128-page bounded batches, each with full verification. All eight trials returned zero errors. Single-owner mean 2110.97 flips/s; buffered 16-worker mean 15016.245 flips/s. Comparisons have timing variability; cached and direct-read tests are not equivalent I/O modes.
- v22_large_results.txt / v22_verify_results.txt: 38 GiB logical, 326,417,514,496 bits, initial disk allocation 31,178,715,136 bytes, 24.533333 s init, 96,000 verified sample reads, 4,000 flips (including duplicate and boundary cases), 2967.41 flips/s including final sync; independent complete reopened verification 19.090377 s, zero errors. Final st_blocks=60,901,600 sectors of 512 bytes. Test file removed after successful verification. 128-depth coalesced queued reads mean 50,483.035/s across two trials.

## Reproduce
Linux, GCC, OpenMP, AVX-512/BMI2 and Linux direct I/O/AIO support. Choose a new disposable backing file; sufficient physical storage is required. These benchmark commands modify the file. Read before write, write exactly once, then verify. Verifier never deletes input. For smaller tests use 1024 instead of 38912 throughout.
```
gcc -O3 -march=native -pthread -fopenmp v22_engine.c -o v22_engine
gcc -O3 -march=native -pthread -fopenmp v21_verify.c -o v22_verify
./v22_engine init 38912 /path/to/new-file 4
./v22_engine read 38912 /path/to/new-file 0
./v22_engine qwrite 38912 /path/to/new-file 128 16
./v22_verify 38912 /path/to/new-file 4
```
For baseline use `write` instead of `qwrite`; for direct read variant prefix qwrite command with `V22_DIRECT=1`. Full run uses about 31.2 GB disk; allow extra headroom. Prior 373B hybrid record remains unchanged. Exclusive RAM tier, continuous asynchronous writes and crash recovery are not integrated in this iteration.
