# Benchmark methodology

Keep raw logs, exact source, build flags, seed/data distribution, environment limits, worker counts, logical capacity, allocated bytes, RSS/cgroup peak and timing. Distinguish logical throughput from filesystem-submitted bytes and actual device traffic. Label cold/direct, buffered/cache-resident, independent and batched access separately. Compare matched repeated trials when possible; historical cross-session numbers are not controlled comparisons. Record all failures and timeouts.

A capacity claim requires initialization, physical modification and complete readback, with zero errors. Newer hybrid tests also check randomized reads/writes and complete post-update scans. Clean reopen verifies persistent disk data only, not volatile RAM or power-loss safety. Do not run huge allocation tests on shared or production machines.

V24 record: `releases/v24/original/v24_full.txt`. V25's incomplete larger SIMD attempt remains in the logs. No historical benchmark has been rerun by this packaging operation.

V26: see [release methodology and raw results](../releases/v26/README.md). Direct AIO and buffered wave paths passed complete readback, with explicit post-inversion reopen checks in final smoke tests. Report order effects and both arithmetic and time-weighted rates; do not promote a peak trial to a sustained record. Capacity record remains V24.

V27: see [release notes](../releases/v27/README.md). Four matched RAM allocator trials, larger out-of-core comparison, stress test and failed offset-width attempt retained. No new capacity record.

V28: [release notes](../releases/v28/README.md), automatic plan, 370.33B verified before and after physical inversion; failed timeout attempt retained. No matched speed comparison or new capacity record.

V29: [release notes](../releases/v29/README.md), 372.337B verified before and after physical inversion; matched AIO, verifier and sparse-index comparisons. AIO regressed; sparse synchronization opt-in. No all-time capacity record.

V30: [release notes](../releases/v30/README.md), new all-time capacity record 373,100,118,016 bits with full physical inversion and complete before/after readback; first attempt stopped at the bulk headroom guard, second passed at identical capacity. Matched initializer evidence and exact file hashes archived.

V31: [release notes](../releases/v31/README.md), 373,561,491,456-bit new physical capacity record with 32 KiB blocks, full physical inversion and two complete zero-error readbacks. Entropy audit and mapped I/O experiment archived. 16 KiB remains default for ordinary use.
