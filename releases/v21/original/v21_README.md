# V21 — parallel streaming and native queued reads

V19/V20 packed persistent format, unchanged codec and deterministic benchmark distribution. V21 uses four OpenMP workers to compress bounded batches before packing sequentially. Read-only native Linux AIO uses aligned buffers and batches of 32/64/128 requests; the coalescing mode sorts by physical sector range and merges overlapping/adjacent ranges up to 64 KiB. Results retain input order. Reads are quiescent, not concurrent with writes. AIO writes and automatic exclusive RAM/disk balancing are NOT integrated; writes use the existing V19 grouped single-owner backend. Buffered synchronization is clean-close persistence, not crash atomic.

Results: two matched 1 GiB initialization trials per worker count; two read trials per workload/configuration, 12,000 reads each, direct I/O. 32 GiB logical persistent test (274,877,906,944 bits) initialized in 23.198813 s with 26,255,810,560 bytes physically allocated including index. 192,000 read checks and 4,000 random flips including duplicate pair and first/last bit. Reopened and independently verified every logical word, 0 errors, in 17.013801 s with four parallel windowed verifier workers. Verifier peak RSS 99,232 KiB, not whole-run peak. All test data deleted after successful verification. Historical hybrid 373B record unchanged. No claims of 400B or 25 Gbit/s full-scale physical modification.

## Reproduce
Linux, GCC, OpenMP, AVX-512/BMI2 CPU, Linux native AIO and direct-I/O support. Use a new disposable file, with sufficient free space. Commands are staged; the verifier never deletes its input. `read` checks the original data, so it must run before `write`, and `write` must run exactly once for the verification sequence.
```
gcc -O3 -march=native -pthread -fopenmp v21_engine.c -o v21_engine
gcc -O3 -march=native -pthread -fopenmp v21_verify.c -o v21_verify
./v21_engine init 32768 /path/to/new-file 4
./v21_engine read 32768 /path/to/new-file 0
./v21_engine read 32768 /path/to/new-file 1
./v21_engine write 32768 /path/to/new-file
./v21_verify 32768 /path/to/new-file 4
```
Scale down to 1024 MiB if desired. For matched initialization timing use separate fresh files with workers 1 and 4. Timing varies with device and session. `v21_matched.txt` contains smaller run; `v21_large_results.txt` and `v21_verify_results.txt` contain 32 GiB run. The workload generator is used only to populate and independently check explicitly stored data. Capacity figures are for this compressible distribution, not arbitrary incompressible bits.
