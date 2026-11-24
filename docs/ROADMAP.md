# Roadmap

- V26 complete: optional aligned asynchronous bulk I/O and byte-budgeted buffered waves; no default change.
- V27 complete: packed RAM arena, compaction, stress tests and 38.65B bulk verification.
- V28 complete: automatic startup budgeting, queue selection, 370.33B full physical inversion and readback.
- V29 complete: bounded verifier, experimental AIO and sparse index sync; 372.337B physical inversion and complete readback.
- V30 complete: streaming index, compact ordering, phase-boundary RAM replan and cache advice; 373.100B all-time capacity record with full physical inversion.
- V31: investigate additional lossless compression with unchanged distribution, bulk throughput, and efficient point-update persistence.
- 400B: additional authorized resources or demonstrably improved encoding with unchanged data distribution.
- Improve cold random access, concurrent writes, automatic memory budgeting, extent reuse, and persistence/recovery.
- Keep application research secondary until the storage engine is validated.
