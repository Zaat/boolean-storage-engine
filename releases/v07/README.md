# V7 — archived release

Configurable AIO and cache; 365B verification and 20 Gbit/s logical modification.

Original files are preserved unchanged in `original/`; C/C++ readability copies are in `formatted/`. Python is preserved without reformatting. The historical raw logs are authoritative, not newly executed results.

## Build notes

Historical build commands were not saved in a standalone README. C benchmarks generally use GCC, `-O3 -march=native -pthread`, with `-fopenmp` where needed; Python prototypes are independent experiments. Inspect the original main function for arguments and use only disposable paths. No new runtime validation is claimed for this snapshot.

## Files

- [hybrid_v7.c](original/hybrid_v7.c)
- [v7_365b_results.txt](original/v7_365b_results.txt)
- [v7_cache.h](original/v7_cache.h)
- [v7_cache_compaction_results.txt](original/v7_cache_compaction_results.txt)
- [v7_cache_results.txt](original/v7_cache_results.txt)
- [v7_queue_results.txt](original/v7_queue_results.txt)
