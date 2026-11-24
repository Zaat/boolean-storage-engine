# Compression research — adaptive codecs and CRAM feasibility

**Status:** standalone research, not a production engine release or a new capacity record.

## Block-level experiments

The probe samples the unchanged benchmark and five other distributions using 32 KiB blocks. Each candidate is decoded and compared to the original, including the selected smallest representation. Costs include 8-byte alignment and 8-byte index entries; no allocator or filesystem overhead is measured. Existing codec remains the baseline. Zstandard uses level 1. This is trusted-input research, not a hardened parser.

| Distribution | Baseline / raw | Best / raw |
|---|---:|---:|
| Unchanged | 76.275% | 76.219% |
| Random | 100.073% | 100.073% |
| Sparse (about 0.1%) | 9.344% | 1.524% |
| Runs | 3.198% | 0.317% |
| Repeating words | 100.073% | 1.660% |
| Uniform blocks | 0.073% | 0.049% |

See `final_results.txt` for exact byte counts. 128 additional inverted-sparse blocks passed. Total main sample 208 MiB. No workload generator is used by the decoder.

## CRAM and second-layer compression

Linux CRAM refers here to the experimental hardware-assisted compressed-memory subsystem, not the genomic CRAM format. The 6.18.57 benchmark environment exposes a 4 GiB cgroup memory cap, no configured swap and no CRAM/zram device; direct CRAM tests are unavailable. See the [kernel RFC](https://lists.openwall.net/linux-kernel/2026/02/22/71) and [October overview](https://www.phoronix.com/news/Linux-CRAM-Compressed-RAM).

The separate userspace page probe concatenates aligned compressed extents from 128 MiB of unchanged workload and attempts LZ4 and Zstandard level 1 on each complete 4 KiB page, using raw fallback if compression expands the page. All 24,986 complete pages failed to shrink with either codec; all decoded byte comparisons passed. The 272-byte tail is counted raw. Index bytes and compressor metadata are excluded. This is **not CRAM emulation** and does not predict its latency or its exact compression ratio.

## Reproduce

From the repository root at V32 or compatible source, on Linux x86-64 with required SIMD ISA, GCC, liblz4 and libzstd development headers:

```sh
cc -O3 -march=native -pthread -fopenmp -Isrc research/compression/compression_probe.c -lzstd -o /tmp/bse-compression-probe
/tmp/bse-compression-probe
cc -O3 -march=native -pthread -fopenmp -Isrc research/compression/page_compression_probe.c -llz4 -lzstd -o /tmp/bse-page-probe
/tmp/bse-page-probe
```

Build environment: GCC 14.2.0, Linux 6.18.57. The probes do not modify the engine format or allocate full-scale backing files.

## Next decision

Investigate integrating adaptive sparse, uniform and repetitive-block modes with mutable storage and full inversion tests. Compact mode headers produce modest savings on the existing near-entropy-limit workload. Revisit actual CRAM on explicitly supported hardware and measure end-to-end physical allocation and random access, rather than counting nominal compressed memory twice.

## Direct raw-block codecs and FFT

`fourier_codec_probe.py` tests Deflate, bzip2, LZMA, Brotli and LZ4-HC on 16 independent 32 KiB blocks per distribution. Each compressed block is decoded and compared; raw fallback includes a mode byte, 8-byte alignment and an 8-byte index. The unchanged sample uses the same SplitMix64 workload as the engine. Other controls use independently generated patterns. This smaller sample supplements, rather than replaces, the 128 MiB original Zstandard/engine comparison above.

| Codec, unchanged workload | Stored / raw |
|---|---:|
| Compact engine (128 MiB sample) | 76.219% |
| Brotli 9 | 79.718% |
| LZMA 6 | 79.814% |
| bzip2 | 79.883% |
| Deflate 9 | 80.077% |
| LZ4-HC 12 | 82.262% |

The FFT predictor uses the 8, 64, 256 or 1024 largest weighted spectral coefficients, serialized as an index and two quantized signed 32-bit values per coefficient, then Deflate-compresses the XOR corrections. It reconstructs every bit on the test platform; a production implementation would need portable deterministic prediction. Four blocks per distribution; 96 exact FFT predictor round trips. The unchanged data uses 82.617%, 84.973%, 91.608% and 118.689% of raw storage respectively. No exact shorter cyclic period was found in its sampled blocks. No full-store transform is proposed.

### FFT as a detector, not a stored representation

`periodic_probe.py` detects candidate power-of-two periods by FFT autocorrelation, computes a majority template and stores that actual template plus positive varint gaps for all bit exceptions. The decoder never needs an FFT or workload seed. Raw fallback is included; the research decoder assumes trusted input. Sixteen 32 KiB blocks per noise level, independent 4096-bit templates repeated 64 times, with randomly flipped bits:

| Flip probability | Template + exceptions / raw | Deflate 9 / raw | Detected period |
|---|---:|---:|---:|
| 0% | 1.636% | 2.367% | 16/16 |
| 0.01% | 1.797% | 2.644% | 16/16 |
| 0.1% | 3.114% | 4.984% | 16/16 |
| 1% | 11.880% | 24.983% | 16/16 |
| 5% | 100.049% (raw fallback) | 73.048% | 0/16 |

All 80 round trips passed. The 5% control shows why codec selection must compare actual stored cost and fall back to the best available codec. A cheaper exact hash/lag detector may suffice for regular patterns; benchmark detector overhead before integration. Group-level random updates and full physical inversion remain untested.

## Group deduplication

`group_dedup_probe.py` checks exact dictionary references on 16 MiB of unchanged data and a repeated-block control. The cost model includes distinct groups, packed fixed-width references and count headers, but excludes hash-table, allocator and mutable bookkeeping costs. All reference reconstructions matched. Best unchanged local dictionary case for groups of two bytes or more was 8-byte groups at 93.861% of raw, worse than the engine's 76.275% baseline. No duplicated groups of 64 bytes or larger in this sample. The repeated-block control with 32 KiB groups needs only 0.195% of raw, before mutable bookkeeping; this supports optional exact group deduplication with copy-on-write for repetitive inputs, not a capacity claim on the unchanged workload.

### Reproduce the Python probes

With Python, NumPy, Brotli and lz4 installed:

```sh
python research/compression/group_dedup_probe.py
python research/compression/fourier_codec_probe.py
python research/compression/periodic_probe.py
```

Each experiment is block-local except the separately reported global dictionary size model. Raw logs accompany the scripts. No full-capacity run or integration is claimed.
