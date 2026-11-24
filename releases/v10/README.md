# V10 — archived release

Indexed LRU and grouped updates; adaptive persistent state-store research.

Original files are preserved unchanged in `original/`; C/C++ readability copies are in `formatted/`. Python is preserved without reformatting. The historical raw logs are authoritative, not newly executed results.

## Build notes

Historical build commands were not saved in a standalone README. C benchmarks generally use GCC, `-O3 -march=native -pthread`, with `-fopenmp` where needed; Python prototypes are independent experiments. Inspect the original main function for arguments and use only disposable paths. No new runtime validation is claimed for this snapshot.

## Files

- [v10_batch.c](original/v10_batch.c)
- [v10_batch_results.txt](original/v10_batch_results.txt)
- [v10_state_results.jsonl](original/v10_state_results.jsonl)
- [v10_state_store.py](original/v10_state_store.py)
