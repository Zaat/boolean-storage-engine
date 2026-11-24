# V31 — Larger blocks and a new physical capacity record

**373,561,491,456 physically stored, individually mutable Booleans**, fully verified before and after physical inversion: +461,373,440 over V30. No lazy inversion or generator substitution. Same benchmark distribution and lossless codec. Volatile RAM + persistent disk; clean-sync persistence, not crash atomicity.

## Changes

- Preserve the default 16 KiB block format and original disk magic. `-DBLOCK_SHIFT=15` enables 32 KiB blocks, with a distinct disk magic and the existing 8-byte extent entries. Both directions of incompatible open were explicitly rejected (exit 2). Only 16 and 32 KiB native blocks are supported. Existing 16 KiB files are not converted automatically. Raw 32 KiB encoded pages still fit the 16-bit length field.
- New optional `V31_MAPPED=1` physical inversion uses bounded shared mappings, disjoint encoded extents, synchronous `msync`, unmapping, file-specific cache advice and final `fdatasync`. `V31_WINDOW_MIB` defaults to 32 and is capped by memory headroom. It does not submit explicit payload `pwrite` calls; logged extent bytes are not measured SSD traffic. The established V25 buffered bulk path remains default.
- Entropy audit measures encoded and padded size and index bytes, decodes every sampled word, and estimates marginal entropy from the observed five categories and uniform 62-bit literal high parts. It is a model for an independent-word source, not a proof about the deterministic finite benchmark generator. No seed/generator representation is used to store data.

## Compression audit

| Block size | Sampled words | Estimated entropy bits/word | Padded payload bits/word | Payload + index bits/word |
|---|---:|---:|---:|---:|
| 16 KiB | 8,388,608 | 48.749113 | 48.841621 | 48.872871 |
| 32 KiB | 16,777,216 | 48.747687 | 48.794300 | 48.809925 |

Both samples decoded with zero errors, all pages mode 3. Different sampled word positions; comparisons are descriptive. Under the unchanged independent-word model, 32 KiB is already about 0.128% above estimated entropy, including index. Larger blocks trade less metadata for more I/O per cold point mutation. The 400B goal requires additional authorized resources (about 2.52 GB of payload at the ideal ratio for the remaining gap, plus overhead/reserves), or a genuinely more compressible workload—not seed reconstruction.

## Bulk and point performance

Two counterbalanced 36,507,222,016-bit 16 KiB trials, each with both physical inversion paths and full readback: V25 mean 6.813 logical Gbit/s, mapped mean 5.865 Gbit/s (~13.9% slower). All scans passed. Mapped remains opt-in.

Two additional 32 KiB trials used the same logical size and sampled modifications, but only the V25 bulk path. These sequential cross-format comparisons are indicative, not a controlled cold-I/O record; caching, extent grouping and inversion order vary.

| Metric | 16 KiB | 32 KiB |
|---|---:|---:|
| Mean mixed reads/s | 35263.9 | 30252.3 |
| Mean mixed updates/s | 10819.4 | 6522.3 |
| Mean disk payload bytes submitted for updates | 12502601 | 25018931 |
| Mean buffered bulk logical Gbit/s | 6.812 | 6.660 |

Retain 16 KiB as normal default, 32 KiB for capacity-oriented experiments. No new absolute speed record claimed.

## Full-scale validation

32 KiB build: 39,935 MiB logical disk and 4,597 MiB logical RAM; 373,561,491,456 bits. 48,000 sampled reads, 4,000 physical point flips, 29.242994 s pre-inversion scan, 29.487809 s physical inversion (12.668 logical Gbit/s; 31,927,248,352 disk extent bytes submitted), 34.839241 s post-inversion scan after disk reopen. Both scans consumed all flips and reported zero errors. Process exited 0; no new OOM events/kills. Peak RSS 3,616,536 KiB, allocated disk bytes 31,943,700,480, RAM payload 3,675,420,264, combined disk/RAM index 11,400,192 bytes (disk index included in disk allocation). Backing file cleaned up. Cross-session speed comparisons are descriptive.

## Regression and reproduction

320 codec inversion round trips per block size; byte-for-byte initializer equivalence and compact ordering/replan tests in each geometry; two successful same-format opens and two incompatible-format rejections; 5,120 arena checks, 498 budget cases, four repeated sparse-sync/reopen transactions; final three smoke runs with full readbacks (buffered, direct, mapped 32 KiB). All passed. Code follows project formatting; no clang-format binary available locally.

Linux x86-64 GCC, OpenMP, Linux AIO and AVX-512/BMI2/VPOPCNTDQ. Fresh disposable files only.

```sh
make build test smoke
# 16 KiB default:
./build/v31hybrid 16 4 /tmp/fresh16.bin
# 32 KiB capacity build:
./build/v31hybrid32 16 4 /tmp/fresh32.bin
# Full-scale reproduction only on suitable disposable storage:
MALLOC_ARENA_MAX=2 V25_CHUNK_MIB=1 V29_VERIFY_KIB=1024 ./build/v31hybrid32 39935 4597 /tmp/fresh-full.bin
```

Raw logs, source and session scripts are checksummed. Historical release archives remain unchanged. GitHub runtime CI depends on runner ISA; publication verification tracked separately. Older hybrid archive recovery is separate from this release.
