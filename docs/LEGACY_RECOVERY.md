# Older-chat archive recovery

The earlier chat contains multiple numbering families. Do not conflate them with V5–V25 in this repository. The source files and logs below were located in the user's Library. Direct raw-byte materialization returned “This Project file does not have an authorized raw-byte materialization path.” Text retrieval was successful for `bucket_heap.cpp` and `hybrid_heap_v4_tight.c`; the remaining entries have been located, not copied or validated. No historical contents are fabricated. Import exact files when available; compare byte sizes and SHA-256; retain original filenames and logs. Do not tag an unrecovered release as complete.

## Bucket heap family (V1–V9)

| Version | Source files located | Logs located |
|---|---|---|
| 1 | `bucket_heap.cpp` | `bucket_heap_results.txt`, `bucket_heap_billion_results.txt` |
| 2 | `bucket_heap_v2.cpp` | `bucket_heap_v2_100m.txt`, `bucket_heap_v2_1b.txt`, `bucket_heap_v2_200m_comparison.txt` |
| 3 | `bucket_heap_v3.cpp`, `bucket_heap_v3_large_batch.cpp`, `bucket_heap_v3_tight.cpp` | `bucket_heap_v3_200m.txt`, `bucket_heap_v3_large_batch.txt`, `bucket_heap_v3_tight.txt` |
| 4 | `bucket_heap_v4.cpp` | `bucket_heap_v4_results.txt` |
| 5 | `bucket_heap_v5.cpp` | `bucket_heap_v5_results.txt` |
| 6 | `bucket_heap_v6.cpp` | `bucket_heap_v6_results.txt` |
| 7 | `bucket_heap_v7.cpp` | `bucket_heap_v7_results.txt` |
| 8 | `bucket_heap_v8.cpp`, `bucket_heap_v8_retry.cpp` | `bucket_heap_v8_results.txt`, `bucket_heap_v8_retry_results.txt` |
| 9 | `bucket_heap_v9.cpp` | `bucket_heap_v9_800m.txt`, `bucket_heap_v9_1b.txt` |

## Original hybrid family

| Version | Source files located | Logs located |
|---|---|---|
| 1 | `hybrid_heap.c` | `hybrid_heap_pilot.txt`, `hybrid_heap_full.txt`, `hybrid_heap_concurrency.txt` |
| 2 | `hybrid_heap_v2.c` | `hybrid_v2_pilot.txt`, `hybrid_v2_full.txt` |
| 3 | Source not located as a separate file | `hybrid_v3_300b.txt` |
| 4 | `hybrid_heap_v4_tight.c`, `hybrid_heap_v4_batch.c` | `hybrid_v4_300b.txt`, `hybrid_v4_batch_results.txt` |
| 5 | `hybrid_heap_v5.c`, `adaptive_heap_v5.cpp` | `hybrid_v5_340b.txt`, `adaptive_v5_results.txt` |
| 6 | `hybrid_heap_v6.c` | `hybrid_v6_pilot.txt` |
| 7 | `hybrid_heap_v7.c` | `hybrid_v7_355b.txt` |

## Earlier precursor experiments

`random_heap.cpp`, `simd_heap.cpp`, `heap_bandwidth.cpp`, `packed_bit_benchmark.cpp`, `heap128.cpp`, `heap128_packed12.cpp`, `ten_quintillion_heap.cpp`, `quintillion_heap.cpp`, `quadrillion_heap.cpp`, `trillion_heap.cpp`, `heap_entropy_test.py`, `full_heap_update.cpp`, `heap_boundary.c`, `heap_overhead.c`, `storage_heap.c`, `mapped_heap_max.c` and corresponding benchmark logs were also located. Some represent implicit or virtual address spaces; do not count those as physically stored Boolean capacity. Recover and classify them based on their actual source and raw logs.

## Import workflow

1. Obtain original files from the older chat or Library (or explicitly authorize the connected repository destination for text recovery).
2. Place under `legacy/bucket/v01/` etc. and `legacy/hybrid/v01/` etc.; do not overwrite `releases/v05` onward.
3. Preserve original bytes; add a README, SHA256SUMS, build instructions and benchmark interpretation per version.
4. Add separate annotated tags such as `legacy-bucket-v08`, without backdating Git commit history. Verify the build and record missing files, rather than guessing.

## V30-era text recovery

The complete located bucket family (V01–V09) is now archived under [`legacy/bucket/`](../legacy/bucket/). All 28 recovered source/log files match the reported original UTF-8 byte lengths after restoring a final LF where needed. Original raw bytes and source checksums remain unavailable, so this is a **text-recovered archive**, not a verified byte-exact restoration. No fresh compilation or benchmark is claimed. The separate original hybrid family remains pending. Keep historical capacity claims separate from native physical storage records.

## V31-era original hybrid text recovery

Recovered all 20 located source/log artifacts across original hybrid V01–V07 under [`legacy/hybrid/`](../legacy/hybrid/). Each recovered byte length matches the recorded size; original raw checksums unavailable. V03 has a log only, with standalone source still missing. No new builds or benchmarks claimed. Earlier precursor experiments remain separately inventoried above.
