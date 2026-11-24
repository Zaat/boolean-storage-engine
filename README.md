# Boolean Storage Engine

Experimental Linux x86-64 compressed, mutable Boolean storage. The primary goal is **400,000,000,000 physically backed, individually addressable bits**, with fast point reads/writes and bulk modification under constrained RAM and disk. No lazy inversion or generated-value substitution in physical capacity tests.

## Current milestone

**373,024,620,544 bits** verified in V24, exceeding V15 by 24,117,248 bits. V25 added native physical SIMD bulk inversion; no new capacity record. See [V24 raw log](releases/v24/original/v24_full.txt) and [V25 notes](releases/v25/README.md). The workload is compressible; 400B arbitrary bits require 50 GB before overhead.

## Quick start

Linux x86-64, GCC, pthreads, OpenMP, Linux AIO and CPU support for AVX-512/BMI2 (including VPOPCNTDQ for current code). Use only fresh disposable backing paths. The benchmark is research code, not a production storage service. RAM-exclusive pages are volatile; clean-close persistence is not crash atomicity.

```sh
make build
make test
make smoke
```

The current build uses `src/` (formatted V25 snapshot). Historical artifacts are in `releases/`, including original source and logs; `formatted/` contains whitespace-only C/header views where token checks passed. Use the original per-release notes for exact historical commands. See [architecture](docs/ARCHITECTURE.md), [benchmark methodology](docs/BENCHMARKS.md), [release history](CHANGELOG.md), and [legacy recovery inventory](docs/LEGACY_RECOVERY.md).

## Next milestone

V26: aligned asynchronous bulk I/O, memory-budget management, and 374–375B capacity if resources permit. 400B remains the objective.
