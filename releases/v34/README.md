# V34 — 375 billion Booleans

**Milestone achieved: 375,004,332,032 fully verified, physically stored Booleans.** The unchanged benchmark distribution was used, with a complete physical inversion and two full readbacks. No new OOM events. The V32 16 KiB fast path remains the normal default; the larger formats are experimental and capacity-focused.

## Results

| Metric | Verified 128 KiB intermediate | Verified 512 KiB milestone |
|---|---:|---:|
| Logical Booleans | 374,618,456,064 | **375,004,332,032** |
| Disk allocation (bytes) | 32,018,436,096 | 32,002,891,776 |
| RAM payload (bytes) | 3,697,593,656 | 3,709,866,080 |
| Combined disk/RAM index (bytes) | 2,858,112 | 715,264 |
| Peak process RSS (KiB) | 3,629,160 | 3,633,948 |
| Physical inversion (logical Gbit/s) | 7.344 | 7.738 |
| First complete scan (seconds) | 30.962 | 92.262 |
| Post-inversion complete scan (seconds) | 30.377 | 101.049 |
| Sampled reads / point modifications | 48,000 / 4,000 | 48,000 / 4,000 |
| Errors / new OOM events | 0 / 0 | 0 / 0 |

The disk allocation includes its index; the RAM payload excludes its small index. At 512 KiB, the combined backing allocation including the RAM index is 76.1865% of raw storage. The RAM arena's virtual reservation is not counted as stored capacity. Submitted inversion writes were 32,067,067,904 bytes, not measured physical device traffic. The final milestone retained positive observed filesystem availability (about 4.6 MB after updates); the intermediate 128 KiB run exhausted reported non-reserved availability, so it is not a suitable operational configuration. The capacity run is deliberately near the 4 GiB cgroup / approximately 32 GB available disk limit, not production guidance.

## Changes

- **64 / 128 / 512 KiB optional geometries:** the same eight-byte extent entry trades offset width for encoded-length width. Distinct magic values prevent interpreting old data with a new geometry. 16/32 KiB formats retain their original layout.
- **Aligned direct inversion:** read-modify-write groups in physical order, one sector owner at a time. Preserve index, shared boundary sectors and holes; rewrite the real encoded payload. No lazy inversion. Serial direct I/O avoids large dirty cache waves.
- **Retired extent reclamation:** `V34_PUNCH=1` punches only entire aligned filesystem sectors contained in free extents. The direct scheduler skips gaps rather than allocating them again. An explicit free-space guard bounds the next write batch. Requires filesystem hole punching and direct I/O support.
- **RAM operations:** at 512 KiB, a one-slot fallback cache replaces 16 slots; stable-length flips change the authoritative compressed bytes directly. Small relocation batches and periodic compaction release unused RAM pages. Huge-page advice is optional kernel behavior, not extra capacity.

These changes reduce metadata and operating overhead, not entropy. Larger blocks amplify random-read and fallback-write costs; the successful run achieved 2,687–3,078 sampled mixed reads/s and 181 mixed point updates/s, including frequent compaction. Do not compare these tight-budget numbers with unrestricted cached operation rates.

## Development evidence

| Attempt | Outcome |
|---|---|
| [128 KiB first](original/first128.txt) | RAM initialization guard |
| [128 KiB second](original/second128.txt) | RAM initialization guard; includes memory.stat |
| [128 KiB intermediate](original/full128.txt) | Complete, 374.618B; available disk exhausted |
| [512 KiB first](original/first512.txt) | All 375B data materialized, sampled reads and disk writes passed; RAM-update guard |
| [512 KiB final](original/full512.txt) | **375.004B complete**; zero errors |

The successful 512 KiB benchmark used the exact source under `original/` (before presentation-only formatting), compiled with `gcc -O3 -march=native -pthread -fopenmp -DBLOCK_SHIFT=19 v34_hybrid.c -o v34hybrid512`. The intermediate 128 KiB variant uses the overrides under `original/verified128/` with unchanged dependencies from the parent directory. Earlier guarded attempts retain logs and scripts; not all intermediate source revisions were preserved byte-for-byte. No attempt with a guard stop counts as a fully verified record.

<details>
<summary><strong>Reproduce, inspect logs and validation</strong></summary>

Use a fresh disposable backing file, on Linux x86-64 with the required AVX-512/BMI2/VPOPCNTDQ, GCC, OpenMP and Linux AIO:

```sh
make build
make test
make smoke
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
MALLOC_ARENA_MAX=2 V34_TIGHT=1 V34_PUNCH=1 V22_DIRECT=1 V29_VERIFY_KIB=1024 V25_CHUNK_MIB=2 ./build/v34hybrid512 64 16 "$work/store.bin"
```

The full run used 40,060 logical disk MiB plus 4,644 logical RAM MiB. **Do not run that configuration on shared or production storage.** A resource guard does not guarantee operational headroom under all conditions.

- [Full record log](original/full512.txt), [environment](original/environment512.txt), [OOM before](original/oom512_before.txt), [OOM after](original/oom512_after.txt), [run script](original/run_375.sh)
- [Intermediate 128 KiB evidence](original/verified128/full128.txt), [smoke](original/smoke512_onecache.txt)
- [Regression results](original/regression.txt), [format token check](original/style.txt), [SHA-256](SHA256SUMS)

</details>

## Next steps

Preserve the capacity gain while restoring comfortable operating margins and improving cold random access. Reduce large-block mutation amplification via finer sub-blocks or mixed geometries, continue direct adaptive mutation research, and evaluate authorized additional cloud resources for 400B. No crash-atomicity or production-readiness claim is made.
