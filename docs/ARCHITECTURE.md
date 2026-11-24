# Architecture

[Overview](../README.md) · [Code guide](CODE_GUIDE.md) · [Usage](USAGE.md) · [Benchmarks](BENCHMARKS.md)

The engine maps a 64-bit logical bit address into a **physically backed, independently encoded block**. Disk and RAM are exclusive storage tiers in one logical address space. A disk cache is never counted again as physical capacity.

## Data path

```mermaid
flowchart TD
    A[Logical bit address] --> B[Block ID and bit offset]
    B --> C{Storage tier}
    C -->|Disk| D[8-byte extent entry]
    C -->|RAM| E[8-byte arena offset]
    D --> F[Read encoded extent]
    E --> G[Access encoded arena page]
    F --> H[Lossless codec]
    G --> H
    H --> I[Point read or mutation]
    I --> J{Representation changes?}
    J -->|No| K[Modify encoded bytes]
    J -->|Yes| L[Decode and re-encode]
    L --> M[Allocate or reuse extent]
    K --> N[Physical data updated]
    M --> N
```

| Layer | Design | Invariant |
|---|---|---|
| Geometry | 16 KiB default; optional 32 KiB | Distinct disk magic rejects cross-format opens |
| Codec | Lossless independent blocks; raw fallback | Incompressible data remain representable |
| Index | Compact 8-byte extent entries | Live physical extents never overlap |
| RAM arena | Packed offsets, reusable holes, in-place compaction | RAM-only data are authoritative and volatile |
| Disk | Packed extents; clean sync and reopen | No crash-atomic guarantee |

## Bulk physical mutation

The default V25 scheduler orders live extents, coalesces adjacent regions, applies SIMD inversion directly to encoded values and synchronizes. Exclusive access is required. No lazy inversion flag or generated-value representation is used.

| Optional path | Release | Mechanism |
|---|---|---|
| Aligned direct AIO | V26 | Disjoint windows, drain before buffered edge writes |
| Buffered waves | V26 | Persistent workers with byte-budgeted sync |
| Mapped inversion | V31 | Bounded mappings, sync before unmap |
| Streaming waves | V32 | Fixed 256-entry group table, adaptive headroom, clean cache advice |

The V32 scheduler still needs a physical-order index when extents are not sorted. The 8 KiB group table does not make *all* bulk workspace constant. A guard aborts when a safe wave cannot be formed; see [V32 evidence](../releases/v32/README.md).

## Initialization and resource policy

- **V27:** removes per-page pointers from the default RAM-only path; holes are reused and compaction releases unused committed pages. Virtual reservations are not stored data.
- **V28:** samples encoded size and available resources to select initial disk/RAM sizes, with reserves and phase-boundary queue selection. This is not a hard guarantee or continuous migration.
- **V29:** bounded verifier windows, optional aligned direct-AIO point reads and sparse clean-close index synchronization. Reopen validates extent layout.
- **V30:** streams the disk index in bounded batches, supports compact 32-bit page ordering and recalculates RAM capacity after opening disk storage. Cache advice and allocator trimming reduce temporary pressure at phase boundaries.
- **V31/V32:** preserve the existing codec with two separate native formats. V32 adds a partial-read point writer for stable single-bit mutations; representation changes and grouped flips use complete blocks.

## Experimental adaptive format — V33

The [adaptive prototype](../releases/v33/README.md) reuses the packed allocator and RAM arena with a distinct format magic for each geometry. It compares aligned costs for legacy/raw, compact mode-3, sparse positions, transition runs and stored periodic templates with exact exceptions. Bounded lag correlation screens for repetition; no decoder requires an FFT or input generator. Full-block re-encoding handles point mutations and physical inversion. The optimized V32 paths are not yet format-aware and remain separate. See the [compression research](../research/compression/README.md) for FFT, deduplication and raw-codec comparisons.

## Limits and guarantees

The current design assumes a **single owner** and exclusive mutation phases. A persistent index and clean synchronization do not provide a write-ahead log or crash recovery. RAM-only pages are lost on process exit. Continuous resource adjustment, transparent hot/cold migration, portable ISA support and crash-atomic writes remain future work. Experimental historical formats are not guaranteed compatible; consult each release's documentation.
