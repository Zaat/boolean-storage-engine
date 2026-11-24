# V16 — archived release

Initial automatic I/O budgeting and sharded helper prototype.

Original files are preserved unchanged in `original/`; C/C++ readability copies are in `formatted/`. Python is preserved without reformatting. The historical raw logs are authoritative, not newly executed results.

## Original release notes

[Original notes](original/v16_README.md)

# V16 resource-aware queue and sharded storage prototype

V15 remains the largest verified local benchmark (373,000,503,296 bits). V16 does not establish a new capacity record. All tests used the authorized local sandbox only; no cgroup settings or system services were changed.

## C engine
Build `gcc -O3 -march=native -pthread -DBLOCK_SHIFT=16 -DTESTREADS=6000 -DTESTWRITES=1000 hybrid_v16.c -o v16` (AVX-512/BMI2 Linux).

```sh
export V9_ENTROPY=1 V9_AIO=1 V9_Q=4 V11_POINT=1 V11_FAST=1 V12_WRITERS=4 V12_MAX_READERS=16 V12_FULL_POST=1 V13_CACHE=3 V14_BATCH=1 V15_RECLAIM=1 MALLOC_ARENA_MAX=2 V16_AUTO_Q=1
V16_BUFFER_CAP_MIB=32 ./v16 8589934592 128 4 128 ./scratch
V16_BUFFER_CAP_MIB=128 ./v16 8589934592 128 4 128 ./scratch
```
Queue selection is phase-boundary only, using cgroup current, hard limit, requested queue cap, actual maximum compressed extent size, worker count and 64 MiB reserve (configurable `V16_RESERVE_MIB`). Optional `V16_BUFFER_CAP_MIB` clamps budget for reproducible testing. It refuses before AIO setup if even one buffer per worker cannot fit. No guarantee against external memory changes, no live migration. C code remains an ephemeral benchmark, not a persistent concurrent read/write service. Retains V15 verification and codec; no data generated on reads in lieu of physical storage. `v16_q16_refusal.txt` tests the refusal (exit 9 intentional). Results are single runs with varying underlying I/O performance.

## Helper prototype
`python v16_shards.py test --helpers 2` (also 1 or 4). Each helper has its own real preallocated raw-bit file, binary framed stdio transport, bounds-checked batch lookup and flip, raw byte range read/write and sync. Controller routes global indices, preserves read ordering, and parallelizes across helpers. Reopen checks compare all bytes to an independent reference. Tests use 16 MiB total cached dataset, arbitrary pseudorandom bytes, not the C compression workload. The test directory is released after execution. The helper accepts an explicit command argv; authorized remote transport (e.g. SSH to a machine with script installed) would require provisioned resources and configuration. No remote connection was tested. Local subprocesses share the same cgroup, so no additional capacity was obtained. No cross-shard transactions, recovery protocol, concurrent callers on one stream, encrypted transport built into the script, or compressed C backend integration. Do not expose the protocol on an unauthenticated socket. The prototype's throughput is batched and cache-resident, not a full-scale random I/O result. C and Python parts are separate.

Next: connect compressed C storage through the same shard API, implement resource discovery and fail-safe persistent metadata, and test a 370B local + 30B remote raw allocation (3.75 GB raw remote payload; at least 4 GiB additional authorized space recommended). For 400B arbitrary uncompressed bits the total payload is 50 GB. Keep local, remote, compressed and raw metrics distinct.

## Files

- [hybrid_v16.c](original/hybrid_v16.c)
- [v15_budget.py](original/v15_budget.py)
- [v15_point.h](original/v15_point.h)
- [v16_README.md](original/v16_README.md)
- [v16_budget_400b.txt](original/v16_budget_400b.txt)
- [v16_q128.txt](original/v16_q128.txt)
- [v16_q16_refusal.txt](original/v16_q16_refusal.txt)
- [v16_q32.txt](original/v16_q32.txt)
- [v16_shards.py](original/v16_shards.py)
- [v16_shards_results.json](original/v16_shards_results.json)
- [v16_shards_sweep.jsonl](original/v16_shards_sweep.jsonl)
- [v9_cache.h](original/v9_cache.h)
