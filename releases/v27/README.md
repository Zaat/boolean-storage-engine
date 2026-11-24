# V27 — Packed volatile RAM arena

Status: tested experimental storage release. The default V27 RAM path uses a compact arena; `V27_LEGACY_RAM=1` selects the previous per-page allocation for comparison. V25's bulk scheduler remains default. The V24 capacity record remains 373,024,620,544 bits; no new record claimed.

## Implementation

- The 8-byte index stores offsets into an anonymous mapped RAM arena, eliminating the separate 8-byte pointer table and per-page allocations. Virtual reservation is not physical capacity: compressed bytes are actually copied into the mapping. The RAM-only arena remains volatile; disk format is unchanged.
- Growing pages reuse a best-fit hole or append; shrinking pages release the unused extent. Compaction sorts widened physical offsets, moves live bytes in place, updates the index, and uses `MADV_DONTNEED` on complete unused OS pages. A full arena attempts compaction before reporting exhaustion. This is a quiescent, single-owner design. It does not provide crash recovery or automatic migration to disk; the legacy disk-backed tier remains unchanged.
- The V25 and V26 bulk paths use the shared `ram_ptr` accessor. `V27_SKIP_BULK=1` is for matched allocator-only tests; default smoke tests physically invert the full dataset and reopen the disk portion before each readback. The original workload distribution is unchanged.
- The new `v27_arena_test.c` stresses growth/shrink using constant and raw pseudorandom pages, verifies against a separate reference, and exercises automatic compaction on space exhaustion. These synthetic correctness patterns are not used for capacity claims.

## Results (Linux x86-64, 4 GiB cgroup)

Two matched legacy and two packed trials at 128 MiB disk + 2,048 MiB RAM (18,253,611,008 bits). All completed with 48,000 sampled reads, 4,000 physical flips, disk reopen and full post-update readback; allocator-only, no bulk inversion in these four runs.

| Trial | RAM layout | Init s | Peak RSS KiB | Full verify s |
|---|---|---:|---:|---:|
| 1 | legacy | 1.325154 | 1,616,244 | 1.354060 |
| 2 | packed | 1.475100 | 1,613,968 | 1.394560 |
| 3 | legacy | 1.030087 | 1,616,360 | 0.917813 |
| 4 | packed | 0.668754 | 1,613,968 | 0.904937 |

Mean RSS difference 2,334 KiB (2.28 MiB); total RAM+disk index 2,162,688 -> 1,114,112 bytes, exactly 1 MiB saved. RAM-only index halves from 2 MiB to 1 MiB. Both paths use identical live RAM payload, 1,638,936,968 bytes after updates. Packed trials reuse 9,248,264 bytes of holes and compact 2,800,592 bytes of remaining arena span; final live payload equals arena span (not all reclaimed span necessarily becomes resident-memory savings due to page granularity). No stable initialization speed improvement claimed. The first packed 2 GiB trial exposed an integer-width bug in sorting, fixed by widening before shift; failed log retained.

Out-of-core test: 4,096 MiB disk + 512 MiB RAM (38,654,705,664 bits), 48,000 sampled reads, 4,000 flips, then baseline and V26 buffered physical inversions. Three complete scans with disk reopen, zero errors. Logical throughput 7.446 vs 7.118 Gbit/s; one matched comparison, not a sustained record. Both write 3,277,789,712 bytes. V25 remains default. Final allocation 3,282,558,976 disk bytes + 409,683,192 RAM payload bytes. Arena compaction reduced span by 475,416 bytes. No full-capacity attempt: current cgroup overhead and disk margin leave too little conservative headroom for a meaningful new capacity record with bulk verification.

Stress: 40 rounds, 5,120 full-page checks, 1,749 relocated pages, 22 compactions, zero errors. Final span 1,394,688 bytes from peak 3,139,712. 320 codec round trips and two final 167,772,160-bit smoke tests (baseline + each V26 alternative) pass. `smoke.txt` is an early pre-compaction trial, `smoke_direct.txt` precedes offset-width fix; `final_smoke.txt` and `arena_stress.txt` use corrected source.

## Reproduce

From `original/`, Linux x86-64 with GCC, AVX-512/BMI2/VPOPCNTDQ, OpenMP and Linux AIO:

```sh
gcc -O3 -march=native -pthread -fopenmp v27_hybrid.c -o /tmp/v27hybrid
gcc -O3 -march=native -pthread -fopenmp v27_arena_test.c -o /tmp/v27arena
/tmp/v27arena
# fresh scratch paths only; remove backing files after verification
V27_LEGACY_RAM=1 V27_SKIP_BULK=1 /tmp/v27hybrid 128 2048 /tmp/fresh-legacy.bin
V27_SKIP_BULK=1 /tmp/v27hybrid 128 2048 /tmp/fresh-packed.bin
V26_COMPARE=1 V25_CHUNK_MIB=4 /tmp/v27hybrid 4096 512 /tmp/fresh-outofcore.bin
```

Next: tune low-memory planning and safe capacity allocation; repeat larger matched bulk comparisons; investigate entropy limits and targeted cold-write improvements. Maintain the original distribution and distinguish physical backing from virtual mappings. All scratch backing files were removed; no Mac was used for benchmarking.

## Publication verification

GitHub Actions [run 45369811990](https://github.com/Zaat/boolean-storage-engine/actions/runs/45369811990) compiled successfully but skipped runtime tests because its runner lacked the required ISA. Runtime verification was performed on the compatible Linux benchmark environment; raw logs are archived above. Newt independently verified all 27 archived source/log SHA-256 checksums before publishing tag `v27`.
