# V6 — archived release

Packed variable extents and compressed RAM; 360B verification; AIO and extent caching.

Original files are preserved unchanged in `original/`; C/C++ readability copies are in `formatted/`. Python is preserved without reformatting. The historical raw logs are authoritative, not newly executed results.

## Build notes

Historical build commands were not saved in a standalone README. C benchmarks generally use GCC, `-O3 -march=native -pthread`, with `-fopenmp` where needed; Python prototypes are independent experiments. Inspect the original main function for arguments and use only disposable paths. No new runtime validation is claimed for this snapshot.

## Files

- [hybrid_v6.c](original/hybrid_v6.c)
- [hybrid_v6_aio.c](original/hybrid_v6_aio.c)
- [v6_360b_results.txt](original/v6_360b_results.txt)
- [v6_aio_matched_results.txt](original/v6_aio_matched_results.txt)
- [v6_aio_results.txt](original/v6_aio_results.txt)
- [v6_batch_results.txt](original/v6_batch_results.txt)
- [v6_compaction_results.jsonl](original/v6_compaction_results.jsonl)
- [v6_extent_cache.py](original/v6_extent_cache.py)
- [v6_extent_cache_results.jsonl](original/v6_extent_cache_results.jsonl)
