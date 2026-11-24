# V8 — archived release

Sub-block caching and grouped I/O; 366B verification; experimental entropy coding.

Original files are preserved unchanged in `original/`; C/C++ readability copies are in `formatted/`. Python is preserved without reformatting. The historical raw logs are authoritative, not newly executed results.

## Build notes

Historical build commands were not saved in a standalone README. C benchmarks generally use GCC, `-O3 -march=native -pthread`, with `-fopenmp` where needed; Python prototypes are independent experiments. Inspect the original main function for arguments and use only disposable paths. No new runtime validation is claimed for this snapshot.

## Files

- [hybrid_v8.c](original/hybrid_v8.c)
- [v8_366b_results.txt](original/v8_366b_results.txt)
- [v8_buffered_sweep.txt](original/v8_buffered_sweep.txt)
- [v8_cache.h](original/v8_cache.h)
- [v8_cache_sweep.txt](original/v8_cache_sweep.txt)
- [v8_entropy.py](original/v8_entropy.py)
- [v8_entropy_results.jsonl](original/v8_entropy_results.jsonl)
- [v8_io_sweep.txt](original/v8_io_sweep.txt)
- [v8_unified_64k.txt](original/v8_unified_64k.txt)
