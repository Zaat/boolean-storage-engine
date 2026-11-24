# Roadmap

[Overview](../README.md) · [Architecture](ARCHITECTURE.md) · [Benchmarks](BENCHMARKS.md)

## Primary goal: 400 billion Booleans

**375,004,332,032 fully verified bits** — 93.7511% of target. The 375B intermediate milestone is complete. The 512 KiB geometry is capacity-oriented; the V32 fast path remains default.

The existing codec is near the independent-word entropy estimate for the current workload. Further capacity requires real resource savings, additional authorized physical RAM/disk or demonstrably better lossless encoding. Do not count virtual reservations, duplicate caches or generated data.

| Priority | Next investigation | Success criterion |
|---|---|---|
| P0 · Capacity reliability | Increase verified operating margins after 375B | Repeat capacity with positive disk reserve and comfortable transient RAM headroom |
| P0 · Resource expansion | Assess authorized additional backing capacity | Real, measurable resources without personal-computer dependency |
| P1 · Bulk speed | Improve streaming waves and I/O scheduling | Repeated matched gain, no correctness or memory regression |
| P1 · Adaptive storage | Direct sparse/template mutation and physical encoded inversion | Maintain compression gains while improving measured update/bulk rates |
| P1 · Point updates | Reduce small read/syscall overhead and relocation costs | Better measured update throughput, not just fewer submitted bytes |
| P2 · Design | Clear API, portability and recovery semantics | Explicit guarantees, tests and documented limits |

## Completed milestones

| Version | Delivered |
|---|---|
| V26 | Optional aligned AIO and byte-budgeted buffered waves |
| V27 | Packed RAM arena, compaction and stress tests |
| V28 | Automatic startup budgeting and queue selection; 370.33B verified |
| V29 | Bounded verifier and optional sparse index sync; 372.337B verified |
| V30 | Streaming index, compact ordering and phase replan; 373.100B record |
| V31 | Optional 32 KiB blocks, entropy audit; 373.561B record |
| V32 | Streaming bulk and partial-read point experiments; source and documentation refresh |
| V33 | Experimental adaptive physical store, 7 distributions, both geometries; V31 record unchanged |
| V34 | **375B milestone**; large geometry, reclaimed disk holes and single-slot RAM updates |

Keep application research secondary until the engine is validated. Concurrent writes, continuous migration, extent reuse improvements and crash recovery remain future work.
