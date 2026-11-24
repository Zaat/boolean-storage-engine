# V42 — integrated capacity path (experimental)

**Partial capacity milestone:** 375,050,469,376 simultaneously stored Booleans, 46,137,344 above V34. All 4,000 point changes, complete pre-inversion verification, and 52,000 direct stored-word checks passed with zero errors. The run was stopped during inversion because the four-minute time budget could not accommodate the remaining inversion and final scan. Exit status 143; **not a completed capacity record**. V34 (375,004,332,032 bits) remains the official fully verified record. The 376B target remains open.

## Actual large-run measurements

- 80,139 disk blocks and 9,280 RAM blocks, logical block size 512 KiB.
- Initialization 83.974194 s; disk allocation 32,006,684,672 bytes; RAM payload 3,706,460,016 bytes; compact index 715,352 bytes.
- 4,000 point flips in 5.189719 s; 2,962 direct, 1,038 replacement-pool updates; zero relocations and zero base allocation growth. Sidecar 16,384 allocated bytes.
- Full first verification 37.175928 s, zero errors, 4,000 flips consumed; 52,000 subsequent stored-word checks in 16.574150 s, zero errors.
- Highest logged phase cgroup consumption 4,274,855,936 bytes (20,111,360 bytes below 4 GiB limit); this is not a complete-run peak. No new OOM events. Disposable backing and sidecar removed; final available disk 32,027,615,232 bytes.
- Small direct-path smoke 134,217,728 bits, sanitizer 83,886,080 bits, and archive rebuild smoke 25,165,824 bits passed complete physical inversion, full before/after verification and direct reads.

## Scope and next step

The C integration combines V34-compatible extracted codec, V35 SIMD verifier, V36-style partial reads, V40 replacement pools and V41 packed arena/direct I/O. It is **not** a build of the original full V34 native dependency tree; that source checkout remains a separate integration task. Preserve the old stable engine. V42 planner targets positive per-tier reserves of 16 MiB, not proof of a guaranteed resource margin. Generator used only for initialization and verification, not storage reads. Submitted bytes are not physical device traffic. The run did not complete inversion, so no final correctness or cleanup-of-inversion-state claim is made.

Next: optimize bounded physical inversion and streaming I/O, measure timings at a representative scale, then repeat a guarded capacity run when resource and runtime budgets permit. No changes to personal devices or alternate compute environments. All source, logs and checksums preserved.

## Version policy

V99 graduates to 1.0 on the following release only if the 400B goal has passed the full physical verification protocol. Otherwise continue pre-1.0 development. See the versioned GitHub roadmap.
