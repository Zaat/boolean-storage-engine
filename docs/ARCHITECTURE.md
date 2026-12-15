# Architecture

[Overview](../README.md) · [Code guide](CODE_GUIDE.md) · [Usage](USAGE.md) · [Benchmarks](BENCHMARKS.md)

The engine maps a 64-bit logical bit address into a **physically backed, independently encoded block**. Disk and RAM are exclusive storage tiers in one logical address space. A disk cache is never counted again as physical capacity.

## V54 — Q4 recoverable hybrid

Q4 (mode 6, distinct format magic) stores an explicit physical polarity selector for each four alternating maximal runs and Golomb-11 run lengths. The E8 index remains compact in memory; old formats are supported. Global routing uses an exclusive cooperative owner, packed relocatable extents and a bounded full-word replacement pool, automatic compaction, persistent preflight and inversion barriers, checksummed redo and per-filesystem shared reservations. Each selector and authoritative replacement value is physically complemented. Bounded cache windows prevent disk cache from crowding out RAM payload. Forward recovery is not a host-power-loss guarantee or cross-shard atomic mutation. Full 715B Q4 hybrid qualification passed. [Release and code](../releases/v54/README.md).

## V53 — paired-run adaptive hybrid

PAIR3 encodes explicit polarity for each adjacent run pair and Rice3 lengths, physically flipping stored selectors during inversion. Same logical 4 KiB microblocks and frozen 512 KiB corpus boundaries; new format magic; legacy/raw/Zstd/RUN6 fallbacks. Exact planner uses proven selector bounds, and read-only global queries route by manifest without corpus inputs. Bounded redo conversion can compact RUN6 shards forward under exclusive ownership; actual migration tested on disposable disk/RAM stores, not on the fresh full-scale V53 store. Neither ordinary mutation nor full inversion is crash atomic. The fresh 700B build uses 20 disk + 2 tmpfs shards and clean stage reopens. See [V53](../releases/v53/README.md).

## V52 — bounded hybrid capacity

Same RUN6 representation and shard files; one authoritative tmpfs shard joins twelve disk shards. Both tiers coexist in one global address space. Two workers, 16 MiB cache-advice windows, disabled readahead, read-only verification opens and guarded stage subprocesses. Three history sets are used to construct the verification oracle; no generator-derived storage or duplicated cache counted. All base tokens and replacement values physically inverted. JSON checkpoint records each tier, geometry and orientation; not crash-atomic recovery. RAM survives individual stage processes but is lost on sandbox reset. [V52 evidence](../releases/v52/README.md).

## V51 — persistent capacity expansion

Same V50 disk format and RUN6 tokens, twelve address ranges (eight original and four appended). The new shards were physically initialized to the same orientation as the previous checkpoint. Global mutation requests route by range; verification accounts for two histories. Inversion modifies all payload and replacement words. The expanded checkpoint has a small JSON metadata manifest (not a transaction manager or required codec dependency). V50's SQLite metadata is stale. No extra RAM tier or crash-atomic recovery. See [V51 evidence](../releases/v51/README.md).

## V50 experimental persistent staged store

```mermaid
flowchart TD
 A[Global bit address] --> B[Shard range lookup]
 B --> C[Independent persisted shard index]
 C --> D[Encoded 4 KiB microblock]
 C --> E[Authoritative replacement-word pool]
 D --> F[Read actual stored value]
 E --> F
 G[Stage supervisor] --> H[Init all / mutate all / scan all]
 H --> I[Physically invert all / scan all]
 I --> J[Clean checkpoint]
```

V50 preserves V48 RUN6 and V49 grouped worker processing; bounded sync and cache advice on owned files prevent the whole dataset from occupying cache. All eight shard files and pools coexist, with deterministic global address ranges and unchanged frozen generator boundaries. Generation is for initialization and verification only. Reopen between stages validates stored indexes and pools. The optional SQLite catalog is metadata only and not used by the C engine. A compact native manifest and interruption journal are proposed, not implemented. Clean checkpoints do not imply crash atomicity or durable retention beyond the sandbox. See [V50](../releases/v50/README.md).

## Stable native data path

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

## V34 capacity geometry

The optional 64, 128 and 512 KiB builds use a distinct format magic per geometry and trade offset width for length width inside the same eight-byte extent entry. A 512 KiB raw extent fits the 20-bit length field. The direct inversion path serializes aligned sector read-modify-write groups to preserve boundary bytes and avoid dirty-cache windows. `V34_PUNCH=1` returns fully retired aligned filesystem sectors; it never punches shared boundary sectors and the inversion skips free gaps. The RAM tier uses direct stable-length flips, a one-slot fallback cache and bounded compaction at 512 KiB geometry. These options are experimental; see [V34 evidence](../releases/v34/README.md).

## V55 — Q32 and native sparse redo

Q32 mode 7 uses a distinct magic and the final compact-index mode value, Golomb-11 run lengths and explicit polarity per 32 alternating maximal runs. Every physical selector is complemented; padding and canonical selectors are validated. Native sparse-journal encoding and decoding preserve the V54 journal format, hashes and recovery ordering. Wider transaction limits require newer code for recovery; 2,048 frames/four workers used in full qualification. New Q32 relocated Zstandard extents fall back to another codec when the complement cannot fit their allocated size. Old readers reject Q32 magic; older compact modes remain readable. The B4 pilot and simulated metadata ENOSPC tests do not establish general power-loss durability. [V55 source and evidence](../releases/v55/README.md).
