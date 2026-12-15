# Code guide

[Overview](../README.md) · [Architecture](ARCHITECTURE.md) · [Contributing](../CONTRIBUTING.md)

## V53 paired-run source map

[staged53.c](../releases/v53/src/staged53.c) integrates [pair3.h](../releases/v53/src/pair3.h), fallback bounds and physical mutation/inversion. [plan53.c](../releases/v53/src/plan53.c) calculates exact selected lengths; [read53.c](../releases/v53/src/read53.c) and [read_global.py](../releases/v53/read_global.py) serve stored global bit reads; [migrate53.py](../releases/v53/migrate53.py) implements exclusive RUN6 redo conversion. [run53.py](../releases/v53/run53.py) is the historical fixed-path full-scale supervisor; [audit53.py](../releases/v53/audit53.py) reconciles stage and backing evidence. The [extended research](../research/v53-extended/README.md) contains matched tests, sanitizer and qualification results. Start small; never invoke the full runner on existing data.

## V52 hybrid source map

[staged52.c](../releases/v52/src/staged52.c) supports two prior mutation histories, current requests, read-only verification, bounded cache advice and same-format RAM/disk files. [run52.py](../releases/v52/run52.py) is the original fixed-path guarded supervisor; [audit52.py](../releases/v52/audit52.py) independently checks replacement addresses and reconciles logs. Neither is a generic safe command. [tests/](../releases/v52/tests/) contains disposable regression and sanitizer evidence. [checkpoint.json](../releases/v52/checkpoint.json) is metadata only.

## V51 expansion source map

[staged51.c](../releases/v51/src/staged51.c) extends the V50 harness with prior-checkpoint mutation history in the verification oracle and initialization orientation for appended shards. Same physical format and point lookup. [run51.py](../releases/v51/run51.py) is the historical guarded full-scale supervisor, not a default command. [checkpoint.json](../releases/v51/checkpoint.json) records geometry and clean verified state, no SQLite dependency or transaction guarantees.

## Experimental V50 source map

| Module | Responsibility |
|---|---|
| [staged50.c](../releases/v50/src/staged50.c) | Stage operations and global query partition, grouped I/O, bounded cache |
| [run6.h](../releases/v50/src/run6.h) | Explicit-polarity run tokens |
| [frozen_corpus.h](../releases/v50/src/frozen_corpus.h) | Frozen initialization and verification corpus |
| [v40_pool.h](../releases/v50/src/v40_pool.h) | Authoritative full-word replacements |
| [step.py](../releases/v50/step.py) | Historical full-scale stage supervisor; not a safe default command |
| [catalog.py](../releases/v50/catalog.py) | Optional metadata catalog/read utility, not an engine dependency |

Exact experimental source is retained without reformatting; historical logs and warnings are preserved. See [V50 evidence](../releases/v50/README.md).

## Read the stable native engine in this order

| Module | Responsibility |
|---|---|
| [`v34_hybrid.c`](../src/v34_hybrid.c), [`v34_tight.h`](../src/v34_tight.h) | Capacity-oriented geometry, single-slot RAM updates and serial direct sector inversion |
| [`v33_codec.h`](../src/v33_codec.h), [`v33_store.h`](../src/v33_store.h), [`v33_test.c`](../src/v33_test.c) | Experimental adaptive codec, physical store and correctness/benchmark harness |
| [`v32_hybrid.c`](../src/v32_hybrid.c) | High-speed benchmark entry point, physical tier setup, mutation and readback orchestration |
| [`v24_native.h`](../src/v24_native.h) | Packed extents, index, cache and allocator invariants |
| [`hybrid_v18.c`](../src/hybrid_v18.c), [`v18_point.h`](../src/v18_point.h) | Base codec and compressed point access |
| [`v27_ram.h`](../src/v27_ram.h) | RAM arena initialization and compaction |
| [`v28_budget.h`](../src/v28_budget.h), [`v30_init.h`](../src/v30_init.h) | Resource planning and streaming initialization |
| [`v25_bulk.h`](../src/v25_bulk.h), [`v32_bulk.h`](../src/v32_bulk.h) | Default and experimental bulk schedulers |
| [`v29_write.h`](../src/v29_write.h), [`v32_write.h`](../src/v32_write.h) | Optional direct/sparse and partial-read mutation paths |
| [`v32_write_test.c`](../src/v32_write_test.c) | Locator correctness and repeated update/reopen tests |

The versioned headers and include-based composition preserve experimental lineage. A clean public API and decomposition into independent translation units are planned engineering work, not part of the formatting change.

## Style and comments

- Use the repository's **ClangFormat** configuration: four spaces, 100-column target, readable control flow, no include reordering or automatic splitting of log strings.
- Explain *why*, especially extent ownership, synchronization order, bounds, on-disk compatibility, fallback paths and safety guards. Avoid narrating obvious assignments.
- Document input units, output meaning, ownership and failure behavior when non-obvious. Mark measured bytes as logical, submitted or physical device traffic.
- Avoid mixing broad formatting changes with behavior changes. Compare source tokens, preprocess active configurations, compile and rerun runtime tests. Assertions may report different source lines or expression whitespace after formatting.
- Preserve exact `releases/*/original/` evidence; do not retroactively format historical source/logs. Formatting applies to maintained code and explicitly labeled presentation copies only.

## Documentation standard

Lead with the verified result and decision. Use a short overview, descriptive headings, compact tables and meaningful diagrams. Keep methods, raw logs, assumptions, negative findings, reproduction commands and caveats reachable from the summary. Use bold/italics sparingly, avoid decorative badges and avoid unsupported performance claims. Update a capacity visualization only after the full verification gate passes.

## V55 experimental snapshot

[releases/v55/engine](../releases/v55/engine/) mirrors the exact source from the 750B run; inherited `54` names remain deliberate. Q32 codec and format geometry are in `src/golomb11.h` and `src/staged54.c`, native redo in `patch55.py`, `patch55_decode.py`, `span55.c`, `replay55.c`; `full_run55.py` and `placement_wide55.py` provide guarded staged qualification and placement. Reconstruct the sealed archive for complete raw evidence, binaries, sizing and earlier checkpoint history. The stable root build remains unchanged.
