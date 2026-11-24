# V33 — Adaptive block storage

**Experimental storage path; V32 remains the high-speed default.** V33 integrates compact headers, sparse positions, transition runs and periodic templates into the existing packed disk allocator and RAM arena. No full-scale capacity claim: V31 remains the verified record at 373,561,491,456 bits.

## Results that matter

Each 32 KiB trial stores 64 MiB on disk and 64 MiB in RAM (1,073,741,824 logical bits); each 16 KiB trial stores 16 MiB per tier. The baseline uses the same prototype and allocator but the previous codec. Values include allocated disk blocks (`st_blocks * 512`) and aligned live RAM payload plus its 8-byte index; exclude process/cache overhead. RAM virtual reservations do not count. All measurements below are from the final 32 KiB trials, **after** 1,024 point flips and complete physical inversion.

| Distribution | Baseline / raw | Adaptive / raw | Additional saving | Baseline / adaptive inversion seconds |
|---|---:|---:|---:|---:|
| Unchanged benchmark | 76.3030% | 76.2513% | 0.0678% | 0.113 / 0.111 |
| Random 64-bit words | 100.0763% | 100.0763% | 0% | 0.066 / 0.070 |
| Sparse | 9.3660% | 1.5310% | 83.65% | 0.036 / 0.202 |
| Long runs | 3.2074% | 0.2255% | 92.97% | 0.028 / 0.066 |
| Periodic | 100.0763% | 1.6147% | 98.39% | 0.066 / 0.143 |
| Near-periodic | 100.0763% | 10.2157% | 89.79% | 0.066 / 0.359 |
| Initially uniform | 0.7713% | 0.0763% | 90.11% | 0.031 / 0.058 |

These timings are single matched pairs, not controlled cold-I/O or optimized V32 throughput measurements. Structured controls are intentionally compressible; the unchanged workload is the original `orig(k)` distribution. Near-periodic controls repeat 64-word templates with approximately 0.78% bit noise; templates differ across pages. No cross-block deduplication is implemented. Sparse and periodic recoding currently costs more CPU than the baseline. The small unchanged-workload improvement is not a new full-scale capacity record.

## How it works

```mermaid
flowchart LR
    A[Caller-provided block] --> B[Legacy lossless codec]
    A --> C[Density and transition screen]
    A --> D[Bounded lag autocorrelation]
    C --> E[Sparse or transition gaps]
    D --> F[Stored template + exact exceptions]
    B --> G[Compare aligned extent costs]
    E --> G
    F --> G
    G --> H[Packed physical disk or RAM extent]
```

- Compact mode 3 replaces the 16-byte legacy header and internal padding with one mode byte, tags, signs and packed literal high bits. Counts are recovered from the tags.
- Sparse mode stores background and positive varint bit gaps; transition mode stores initial bit and exact transition gaps. Periodic mode stores a real word template and every differing bit. The detector uses bounded lag comparisons, not FFTs at runtime. Candidate screening can miss compressible patterns, but cannot cause lossy reconstruction.
- Keep legacy modes, including raw fallback, when they cost less. The existing allocator requires 16-byte minimum extents and 8-byte alignment; the prototype respects both.
- The new format magic includes the geometry. Old readers and other geometries reject it. Mutations decode and re-encode the affected block, reuse or relocate extents, synchronize and reopen disk storage. Inversion decodes, physically complements and re-encodes every block. The stored representation never consults a generator.

## Validation and limits

Final 32 KiB and 16 KiB suites: 28 storage trials, 28 physical inversions, 84 full-dataset scans, 28,672 point flips, zero errors. Each geometry also passed 1,344 codec round trips and four malformed-payload rejection cases; eight mixed-mode overwrite/resize cycles, 1,024 full-page checks and 2,048 point checks per geometry. Two legacy-reader and two cross-geometry rejections passed. A 32 KiB mixed-mode test passed ASan and UBSan. These are bounded correctness tests, not a security audit. The store is single-owner, clean-sync only, and uses full-block recoding rather than the high-throughput SIMD bulk scheduler. RAM remains volatile. No global deduplication, crash recovery, production API, or adaptive full-scale run is claimed.

<details>
<summary><strong>Reproduce and inspect raw evidence</strong></summary>

Linux x86-64, GCC, AVX-512/BMI2/VPOPCNTDQ, pthreads and OpenMP. From repository root:

```sh
make build
make test
make smoke
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
./build/v33test32 "$work/store.bin" 64
./build/v33test16 "$work/store.bin" 16
./build/v33test32 "$work/store.bin" transition
```

The numeric argument is logical MiB **per tier** (1–512); each trial creates and removes a fresh disk file. Do not supply an existing file. Standalone archived build: `cc -O3 -march=native -pthread -fopenmp -DBLOCK_SHIFT=15 v33_test.c -o v33test32` from `original/`.

- [Final 32 KiB](original/final32.txt), [final 16 KiB](original/final16.txt)
- [Mixed-mode/format verification](original/transitions_format.txt), [sanitizer](original/sanitizer.txt)
- [Early 32 KiB trial](original/early32.txt), [early larger trial](original/early32_64m.txt) — before the uniform fast-path/formatting/final test changes; retained for history, not used for headline results.
- [Environment](original/environment.txt), [build](original/build.txt), [regression](original/regression.txt), [checksums](SHA256SUMS)
- [Compression research](../../research/compression/README.md)

</details>

## Next targets

Implement direct sparse/transition/template point updates, in-place physical complement of adaptive payloads, and a format-aware fast bulk scheduler. Evaluate global deduplication with reference counts and copy-on-write only when repeated blocks justify it. Revisit capacity limits on the unchanged workload without changing its distribution.
