# V32 — Bounded streaming bulk scheduler and partial-read point updates

[Project overview](../../README.md) · [Benchmarks](../../docs/BENCHMARKS.md) · [Configuration](../../docs/USAGE.md) · [Raw evidence](original/)

| Result | Status |
|---|---|
| Streaming bulk rate | +9.30% / +11.12% mean in matched 16 / 32 KiB trials |
| Partial-read traffic | −69.84%; slower updates locally |
| Capacity record | Unchanged: V31 fully verified 373,561,491,456 bits |
| Near-capacity V32 attempt | Aborted at memory-headroom guard after successful pre-inversion scan |
| Runtime and format regression | Passed on compatible Linux hardware |

**Decision:** retain the existing defaults. No new absolute capacity or bulk speed record is claimed.

Two opt-in paths retain V31's 16 KiB and 32 KiB physical formats, lossless codec and unchanged benchmark workload. No lazy inversion, generated-value representation, or disk format changes. The previous buffered bulk and whole-block point-write paths remain default.

## Streaming bulk scheduler

`V32_STREAM=1` uses a persistent worker team and a 256-entry, 8 KiB group table, instead of building a full-store list of I/O groups. Groups cover adjacent live physical extents only; no holes or index bytes are written. The physical-order index (when needed) is still O(number of blocks). Synchronization waves are bounded by `V32_WAVE_MIB` (default 64 MiB, maximum 256 MiB), current cgroup headroom and a 32 MiB reserve. Each wave is synchronized before dropping its clean cache; final RAM inversion is physical. No crash-atomic guarantee.

Four counterbalanced matched trials each used 36,507,222,016 logical bits and 2 MiB groups. Every trial performed two inversions and three full readbacks. All 12 readbacks passed with zero errors. Arithmetic mean logical Gbit/s:

| Geometry | V25 buffered | V32 streaming | Change |
|---|---:|---:|---:|
| 16 KiB | 7.1655 | 7.8320 | +9.30% |
| 32 KiB | 6.7110 | 7.4575 | +11.12% |

All matched disk payload write byte counts agree within geometry. Small sample and cache/order variation; no absolute bulk speed record. Trial 2 was slower with streaming. Retain it as an optional path.

## Partial-read writer

`V32_PREFIX_WRITE=1` locates stable single-bit mutations from the header and tag prefix, reads the target byte if outside that prefix, then writes the changed byte. Multi-flip groups or representation changes read and re-encode the full page. Existing allocation and clean-close synchronization rules are retained. Tested across all four encoding modes; 3,840 locator cases per geometry and four repeated write/reopen transactions per geometry (8,192 flips total), all passed.

Four matched 32 KiB runs, 36,507,222,016 logical bits each, 3,767 disk flips per run. Both methods wrote identical 25,018,931 payload bytes and passed complete verification. Whole-page baseline: mean 9,480.47 disk flips/s, 93,048,643 submitted read bytes; partial-read writer: mean 3,924.27 flips/s, 28,064,625 submitted read bytes (-69.84%). 2,714 single-flip prefix hits per trial. Submitted byte counts are not physical SSD I/O. More small reads reduced speed, so the prefix writer remains opt-in.

## Resource ceiling

4 GiB cgroup memory limit, four CPU cores, no configured swap. At start of isolated full run, writable filesystem free space 32,008,200,192 bytes, memory charged 494,501,888 bytes. `/tmp` and `/mnt/data` share the overlay; `/dev/shm` is memory-backed, not extra independent physical capacity. No resource limit changes or new external services. With V31's estimated 48.748 bits/64-bit word entropy under the independent-word model, 400B bits require approximately 35.47 GiB ideal payload alone (and more in practice, including indexes and operational reserves). More authorized physical resources or demonstrably better encoding are needed for the remaining gap.

## Near-capacity attempt — incomplete

The 32 KiB build materialized **373,586,657,280 bits**, passed 48,000 sampled reads, 4,000 physical flips and a complete 32.532340-second pre-inversion scan with zero errors. The streaming bulk scheduler subsequently stopped at its memory-headroom guard (exit 2); no full post-inversion scan was completed. No additional OOM events/kills occurred. The temporary backing file was removed by the run script. **V31's 373,561,491,456-bit fully inverted record remains the record.** Do not use this interrupted attempt as a completed capacity claim.

See [full attempt](original/full32.txt), [environment](original/environment.txt) and [exit status](original/full_status.txt). All matched bulk trials and point-write trials completed successfully. Defaults and on-disk format remain unchanged.

## Source readability and documentation

The maintained `src/` tree was reformatted using the Clang formatter embedded in clangd 17.0.0. Comments explain scheduling, ownership, allocator invariants, verification and safety limits. Historical source and original benchmark artifacts are preserved separately. All 33 maintained C/header files passed token equivalence, ignoring comments and line splices. All 18 selected preprocessed configurations matched apart from assertion diagnostic spelling and line numbers. `make -j2 build && make test smoke` passed after formatting (exit 0), including both formats, five smoke runs and the repeated prefix-write regressions.

Evidence: [token equivalence](original/style_equivalence.txt), [formatter idempotence](original/format_final.txt), [full regression log](original/formatted_regression.txt), [verification script](original/check_format_equivalence.py).

## Reproduce a small run

```sh
make build test smoke
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
V32_STREAM=1 V32_PREFIX_WRITE=1 ./build/v32hybrid32 16 4 "$work/store.bin"
```

The recorded near-capacity configuration is in [run_full.sh](original/run_full.sh); do not run it on shared or production storage. Archived scripts retain their original benchmark-environment paths. The SHA-256 manifest covers the original source/log/script snapshot, not the maintained formatted views.
