# V35 SIMD verifier — experimental branch, not a release

Based on V34 main commit 3b785f479b46bc2079653681cb47d20b058f21d9. The capacity record remains 375,004,332,032 bits. No change to storage format, mutation, inversion, or normal read paths. The new SIMD code is exclusively a verification oracle. It still compares every decoded word and counts mismatches; sorted point flips (including duplicates) use scalar handling. The existing scalar verifier is available with V35_SCALAR_VERIFY=1.

## Isolated kernel evidence

Linux x86-64, AMD EPYC 9V74, GCC -O3 -march=native. Materialized 128 MiB decoded-word buffer, 4,000 flips, high absolute word addresses, before and after physical buffer inversion. Six counterbalanced comparisons per state (12 per method). Scalar mean 62.62575 ms; SIMD mean 7.42942 ms; ratio 8.4294x. All checks passed, including injected corruption, endpoints, duplicates and short tails. Separate -O1 address/undefined-behavior sanitizer execution passed.

These are CPU-kernel timings only, not disk or full-engine speed measurements. Integrated source has not yet been compiled or executed in this session.

## Reproduce

From repository root on compatible Linux x86-64:
```sh
gcc -O3 -march=native -Wall -Wextra src/v35_verify_test.c -o /tmp/v35verify
/tmp/v35verify
gcc -O1 -g -march=native -fsanitize=address,undefined src/v35_verify_test.c -o /tmp/v35san
/tmp/v35san
gcc -O3 -march=native -pthread -fopenmp -DBLOCK_SHIFT=19 src/v35_hybrid.c -o /tmp/v35hybrid
```

Next: run matched fresh scratch stores with V35_SCALAR_VERIFY=1 and without, same geometry, data, tier split, I/O options and resource budgets. Confirm two complete scans, all flips consumed, zero errors, disk reopen and unchanged physical backing. Report full scan time, resource headroom and bulk timings. Do not promote to main or claim a new capacity record until integrated validation passes.
