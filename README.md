# Boolean Storage Engine

**A compact, mutable Boolean store for constrained RAM and disk.**

The engine has physically stored and fully verified **700 billion Booleans** on the correlated B2b workload. The original research and 1.0 graduation goal remains **400 billion Booleans on B1**. The engine combines lossless encoding, packed physical extents, a volatile RAM arena and SIMD processing and grouped I/O. It never substitutes generated values or lazy inversion for physically stored data.

[Architecture](docs/ARCHITECTURE.md) · [Benchmarks](docs/BENCHMARKS.md) · [Quick start](#quick-start) · [Release notes](CHANGELOG.md) · [Roadmap](docs/ROADMAP.md)

![V53 milestone: 700 billion fully verified B2b Booleans](docs/assets/v53-milestone.svg)

![Separate verified B1 and B2b capacity progress, V53](docs/assets/capacity.svg)

## Current status — V53

| Record track | Fully verified capacity | Goal progress |
|---|---:|---:|
| **Overall record — B2b hybrid (V53)** | **700,004,171,776** | **700B milestone achieved** |
| Original B1 (V34 native hybrid) | 375,004,332,032 | 93.7511% of original 400B |
| Correlated B2b disk-only (V51) | 567,720,017,920 | Historical disk-only record |

[Release-by-release capacity ledger](docs/PROGRESS.md#release-by-release-ledger) distinguishes new overall records from workload-specific milestones and incomplete trials.

V53 surpasses V52 by 100,000,595,968 bits (+16.6667%) with adaptive explicit-polarity PAIR3 compression, a fresh hybrid build, exact per-tier planning and bounded operations. All 22 shards coexist (20 disk + 2 RAM), 33,234,812,928 actual allocated bytes, 110/110 stages, 4,000 flips, 48,000 sampled reads plus 4,096 additional reads per orientation, both complete scans and full physical inversion. Zero errors or new max/OOM events. Peak sampled cgroup 3.104 GB; minimum free disk 1.225 GB. The V52 payload disappeared after a sandbox reset; this is a fresh build, not live migration. [V53 release evidence](releases/v53/README.md) · [Progress](docs/PROGRESS.md) · [Roadmap](docs/ROADMAP.md).

V53 also adds generator-independent global reads, bounded resumable RUN6-only migration tested on disposable stores, stronger format checks and a byte-identical optimized encoder. All 255 full-release files hash-verified; the prior candidate source and evidence remain in research. The live V53 checkpoint was retained at completion, with a volatile RAM tier; neither tier is guaranteed to survive a sandbox reset. No full payload uploaded. No original B1 graduation change.

## Stable native engine (V34)

| Metric | Verified result | Evidence |
|---|---:|---|
| **Original B1 capacity with physical inversion** | **375,004,332,032 bits** | [V34 full run](releases/v34/original/full512.txt) |
| Goal completion | 93.7511% | 400B target |
| Historical bulk speed record | 20.709 logical Gbit/s | [V14](releases/v14/README.md) |
| Stable native reference | V34 | [Capacity milestone](releases/v34/README.md) |

**375B milestone achieved.** V34’s optional 512 KiB geometry, sector-preserving direct inversion, retired disk-extent hole punching and a single-slot RAM update cache passed full physical inversion and both complete scans. Peak RSS 3.466 GiB, 7.738 logical Gbit/s inversion, zero errors or new OOM events. The run is deliberately near the resource limit, not a recommended production configuration. [Read the results](releases/v34/README.md).

V33 adds an **experimental adaptive storage path** for sparse, run-heavy and repetitive blocks. On 1.074B-bit matched trials, periodic data required 1.615% of raw space after updates and full inversion; the unchanged workload saved only 0.068% relative to the old codec. The V32 fast path remains default.

V32 reduces scheduling workspace and improves mean bulk inversion throughput by **9–11%** in four matched comparisons. Its partial-read writer reduces submitted read bytes by **69.84%**, but is slower on the tested local storage. Both are opt-in. A near-capacity V32 attempt stopped at its memory-headroom guard before completing inversion; V31 was the prior record.

> **Research status:** These results use a specific compressible workload, not arbitrary random data. 400B incompressible bits require 50 GB before overhead. RAM-only extents are volatile; clean disk synchronization is not crash atomicity. The engine is a single-owner experimental benchmark, not a production database.

## How the stable native engine works

```mermaid
flowchart LR
    A[Logical bit address] --> B[Compact block index]
    B --> C[Disk-backed extents]
    B --> D[Authoritative RAM arena]
    C --> E[Lossless block codec]
    D --> E
    E --> F[Read / physical update]
```

- **Packed representation:** independently encoded blocks with raw fallback, 8-byte extent entries and 16/32 KiB block geometries.
- **Physical mutation:** change encoded bits directly where possible; otherwise decode, modify and re-encode. SIMD inversion rewrites the data, not a flag.
- **Resource awareness:** automatic initial tier sizing, reclaimable RAM holes, bounded workspaces and explicit memory guards.

Read the [architecture guide](docs/ARCHITECTURE.md) for the ownership, layout and I/O details.

## Quick start — stable native engine

**Requirements:** Linux x86-64, GCC, pthreads, OpenMP, Linux AIO and AVX-512/BMI2 with VPOPCNTDQ. Use fresh disposable backing files only.

```sh
make build
make test
make smoke
```

Run a small 16 KiB-format experiment in a temporary directory:

```sh
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
./build/v32hybrid 16 4 "$work/store.bin"
```

The arguments are logical disk MiB, logical RAM MiB and backing path. See [configuration and reproducibility](docs/USAGE.md) for the 32 KiB build, optional paths and automatic resource planning.

<details>
<summary><strong>Repository map and evidence</strong></summary>

| Path | Purpose |
|---|---|
| [`src/`](src/) | Maintained, formatted native research code and tests |
| [`releases/`](releases/) | Numbered snapshots, source, raw benchmark logs and SHA-256 manifests |
| [`legacy/`](legacy/) | Earlier bucket/hybrid families; recovered text with provenance |
| [`docs/`](docs/) | Design, methodology, limits, roadmap and release procedures |
| [`CHANGELOG.md`](CHANGELOG.md) | Chronological development history |

Historical source and raw measurements remain unchanged. The [`original/`](releases/v33/original/) snapshot is the reproducibility reference; historical `formatted/` views are separate. GitHub Actions builds the engine and runs tests when the runner's CPU supports the required ISA. A compile-only run is not runtime verification.

</details>

## Explore the project

| Start here | For deeper reading |
|---|---|
| [Design and data flow](docs/ARCHITECTURE.md) | [Code navigation and conventions](docs/CODE_GUIDE.md) |
| [Results and records](docs/BENCHMARKS.md) | [V53 release evidence and methodology](releases/v53/README.md) |
| [400B roadmap](docs/ROADMAP.md) | [Archive status](docs/ARCHIVE_STATUS.md) · [Legacy recovery](docs/LEGACY_RECOVERY.md) |

[Contributing](CONTRIBUTING.md) · [Security](SECURITY.md) · [MIT license](LICENSE)
