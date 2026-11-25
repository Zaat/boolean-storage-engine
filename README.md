# Boolean Storage Engine

**A compact, mutable Boolean store for constrained RAM and disk.**

The research goal is to physically store, individually address and rapidly modify **400 billion Booleans**. The engine combines lossless encoding, packed physical extents, a volatile RAM arena and SIMD processing and grouped I/O. It never substitutes generated values or lazy inversion for physically stored data.

[Architecture](docs/ARCHITECTURE.md) · [Benchmarks](docs/BENCHMARKS.md) · [Quick start](#quick-start) · [Release notes](CHANGELOG.md) · [Roadmap](docs/ROADMAP.md)

![V52 milestone: 600 billion physically stored, fully verified B2b Booleans](docs/assets/v52-milestone.svg)

![Separate verified B1 and B2b capacity progress, V52](docs/assets/capacity.svg)

## Current status — V52

| Record track | Fully verified capacity | Goal progress |
|---|---:|---:|
| Original B1 (V34 native hybrid) | 375,004,332,032 | 93.7511% of 400B |
| Correlated B2b disk-only (V51) | 567,720,017,920 | Historical disk-only record |
| Correlated B2b hybrid (V52) | **600,003,575,808** | **100.000596% of 600B** |

V52 extends the V51 checkpoint by 32,283,557,888 bits (+5.6865%) using one authoritative RAM-backed tmpfs shard alongside twelve disk shards. 32,658,776,064 actual allocated bytes, 56/56 recorded stages successful, 4,000 new mutations and all 12,000 cumulative requests checked, 48,000 sampled reads plus 4,096 extra per orientation, both complete scans and full physical inversion. Zero verification errors or new OOM/max events. Peak sampled cgroup 2.607 GB. The B1 graduation requirement remains unchanged. [V52 evidence](releases/v52/README.md) · [Progress](docs/PROGRESS.md) · [Roadmap](docs/ROADMAP.md).

The verified hybrid checkpoint was retained at V52 completion, but its files are absent after a subsequent sandbox reset; the verified record remains. The RAM-backed portion was volatile. V51 is not a separate live copy. Neither tier is guaranteed to survive a sandbox reset. No full payload uploaded.

## Beyond 600B — feasibility, not records

650B is the recommended next gated B2b target, 700B a stretch. The unchanged RUN6 format has a modeled guarded ceiling ~622B. Bounded read-only screening found 5.37% (per-run Rice3) and 12.56% (paired-run Rice3) net padded extent/index savings on samples of live data, independently decoded and physically inverted. The estimated 700B paired footprint is 33.32 GB versus a 33.86 GB combined guarded budget, before additional integration/migration costs. No new capacity attempt or release; V52 checkpoint was unmodified at screening time. [Feasibility, source and raw results](research/v52-650-700/README.md).

**V53 design review:** [Paired-run compression and bounded resumable conversion](research/v53-design/README.md). Disposable redo-compaction recovery model passed 22 cases on disk and RAM. Actual codec integration and disposable migration gates have now passed. [V53 engineering evidence](research/v53-engineering/README.md): 12.77% storage reduction, 29.53% matched elapsed increase at 4.83B, 30 migration cases, nine additional fault cases. The previous 600B payload is absent after sandbox reset; its verified record and exact archive remain. Fresh capacity initialization requires new exact per-tier planning.

**V53 extended candidate:** [exact 700B sizing, held-RAM qualification and generator-independent global reads](research/v53-extended/README.md). Byte-identical optimization cuts matched 4.83B stage time by 20.7% and initialization by 54.0%. Exact rounded 700.004B plan requires 33.236 GB with conservative shard allowances; 84.889B representative subset passed all 15 stages while holding the entire proposed RAM tier. Fresh 700B attempt recommended if resource gates pass, with 650B fallback. No new full-capacity record or numbered release.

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
| [Results and records](docs/BENCHMARKS.md) | [V52 release evidence and methodology](releases/v52/README.md) |
| [400B roadmap](docs/ROADMAP.md) | [Archive status](docs/ARCHIVE_STATUS.md) · [Legacy recovery](docs/LEGACY_RECOVERY.md) |

[Contributing](CONTRIBUTING.md) · [Security](SECURITY.md) · [MIT license](LICENSE)
