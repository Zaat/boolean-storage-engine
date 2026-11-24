# V26 — Aligned asynchronous bulk I/O and byte-budgeted buffered writes

Status: validated experimental release; **V25 bulk scheduler remains default**. V24 capacity record remains 373,024,620,544 physically stored bits. The new paths are optional, not proven full-capacity improvements.

## Implementation

- `v26_bulk.h`: bounded Linux AIO direct reads and physical writes using aligned, non-overlapping windows. SIMD modifies only eligible live extents; straddling and header/EOF edge extents are processed separately with exact buffered writes after the direct queue drains and synchronizes. Unchanged bytes inside a direct window are preserved. All pages are counted exactly once; short I/O is a hard error. Direct windows can write hole bytes and increase submitted traffic. No storage format changes.
- `v26_buffered.h`: persistent OpenMP worker team and fixed reusable buffers; synchronization waves sized by bytes, not number of fragmented extents. Sampled cgroup headroom limits the estimated dirty-byte budget. Coalesced cache-drop advice after each synchronized wave. This is not a hard cap on kernel memory or a continuous controller.
- `v26_hybrid.c`: supports baseline, optional new modes and counterbalanced comparison; disk closes and reopens before complete verification after each inversion. RAM stays volatile. The code is quiescent/single-owner, not crash atomic.
- Newt is the Git workspace; the benchmark ran in the Linux x86-64 sandbox, not on the Mac.

## Results

Each 1,024+64 MiB run stored 9,126,805,504 bits and performed 48,000 sampled reads and 4,000 physical flips (including duplicate and boundary addresses), followed by three complete readbacks. Zero errors in all six trials. All values in logical Gbit/s (rounded from raw logs). Each pair reverses method order; notable order effects remain. Timings use the operation's internal timer; pre-planning and reopen/verification are excluded. Direct I/O pre-sync is outside its timer.

| Trial | Window / queue | Order | V25 SIMD | V26 alternative |
|---|---|---|---:|---:|
| 1 | 4 MiB / 4 | baseline first | 6.645 | 6.609 direct |
| 2 | 4 MiB / 4 | direct first | 8.404 | 3.846 direct |
| 3 | 8 MiB / 8 | baseline first | 5.307 | 7.794 direct |
| 4 | 8 MiB / 8 | direct first | 7.705 | 3.908 direct |
| 5 | 4 MiB | baseline first | 3.650 | 8.796 buffered |
| 6 | 4 MiB | buffered first | 7.513 | 5.110 buffered |

Arithmetic means for the four direct comparisons: baseline 7.015 vs direct 5.539 Gbit/s. For the two buffered comparisons: baseline 5.582 vs buffered 6.953 Gbit/s (+24.6%); aggregate bits/time 4.913 vs 6.463 Gbit/s. This small sample is not sufficient to establish a robust improvement. Direct I/O is slower on average and submits slightly more bytes. Buffered submits exactly the same bytes as baseline, 819,524,184 in both matched trials. Final disk allocation 822,779,904 bytes in all six trials. No capacity test near 373B was run. No new speed or capacity record is claimed.

Raw logs `trial1.txt`–`trial4.txt` are preliminary direct trials before close/reopen after each bulk pass was added; complete readback nevertheless passed in all four. `buffered1.txt`, `buffered2.txt`, `direct_reopen.txt` include the new reopen checks. `final_smoke.txt` is from the final source and includes 320 codec checks and two 167,772,160-bit tests with three complete verifications each. `smoke.txt` and `buffered_smoke.txt` retain early smoke tests. All temporary benchmark backing files removed.

## Build and reproduce

Linux x86-64 with GCC, AVX-512/BMI2 including VPOPCNTDQ, pthreads, OpenMP and Linux AIO. Use fresh disposable backing paths. From this release's `original/`:

```sh
gcc -O3 -march=native -pthread -fopenmp v26_hybrid.c -o v26hybrid
# Baseline scheduler (default)
./v26hybrid 16 4 /tmp/fresh-baseline.bin
# Compare baseline against buffered; reverse order in a second trial
V26_COMPARE=1 V25_CHUNK_MIB=4 ./v26hybrid 1024 64 /tmp/fresh-buffered.bin
V26_COMPARE=1 V26_REVERSE=1 V25_CHUNK_MIB=4 ./v26hybrid 1024 64 /tmp/fresh-buffered-reverse.bin
# Compare against direct aligned AIO
V26_COMPARE=1 V26_DIRECT=1 V26_Q=4 V25_CHUNK_MIB=4 ./v26hybrid 1024 64 /tmp/fresh-direct.bin
```

`V26_BUFFERED=1` or `V26_DIRECT=1` independently selects the experimental path. `V26_COMPARE=1` compares baseline with selected alternative (buffered by default). `V26_REVERSE=1` reverses comparison order. `V25_CHUNK_MIB` is requested window size (default 1 MiB); `V26_Q` is the direct queue depth (default 4, maximum 32). The sampled budget may reduce window size. File persists after execution; remove only your own scratch file. Historical source snapshots stay unchanged.

## Next

Separate cold-start and warm-second effects with repeated matched runs, optimize the buffered path and evaluate at larger-than-RAM scale. Then investigate packed RAM allocation, full-capacity memory budgeting, and actual physical storage limits. Do not switch defaults without consistent gains and correctness. No lazy inversion or data-distribution changes.
