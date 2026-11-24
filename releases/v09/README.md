# V9 — archived release

Entropy codec, packed sub-blocks and 370B verification.

Original files are preserved unchanged in `original/`; C/C++ readability copies are in `formatted/`. Python is preserved without reformatting. The historical raw logs are authoritative, not newly executed results.

## Build notes

Historical build commands were not saved in a standalone README. C benchmarks generally use GCC, `-O3 -march=native -pthread`, with `-fopenmp` where needed; Python prototypes are independent experiments. Inspect the original main function for arguments and use only disposable paths. No new runtime validation is claimed for this snapshot.

## Files

- [hybrid_v9.c](original/hybrid_v9.c)
- [v9_370b_results.txt](original/v9_370b_results.txt)
- [v9_cache.h](original/v9_cache.h)
- [v9_codec_smoke.txt](original/v9_codec_smoke.txt)
- [v9_codec_test.c](original/v9_codec_test.c)
- [v9_codec_test_results.txt](original/v9_codec_test_results.txt)
- [v9_packed_results.txt](original/v9_packed_results.txt)
