# V5 — archived release

Packed masks and signs; 340B verification; worker and cache experiments.

Original files are preserved unchanged in `original/`; C/C++ readability copies are in `formatted/`. Python is preserved without reformatting. The historical raw logs are authoritative, not newly executed results.

## Build notes

Historical build commands were not saved in a standalone README. C benchmarks generally use GCC, `-O3 -march=native -pthread`, with `-fopenmp` where needed; Python prototypes are independent experiments. Inspect the original main function for arguments and use only disposable paths. No new runtime validation is claimed for this snapshot.

## Files

- [hybrid_v5.c](original/hybrid_v5.c)
- [v5_340b_results.txt](original/v5_340b_results.txt)
- [v5_adaptive_cache.py](original/v5_adaptive_cache.py)
- [v5_cache_results.jsonl](original/v5_cache_results.jsonl)
- [v5_fast_worker_results.txt](original/v5_fast_worker_results.txt)
- [v5_worker_results.txt](original/v5_worker_results.txt)
