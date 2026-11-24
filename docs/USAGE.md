# Usage and reproduction

[Overview](../README.md) · [Architecture](ARCHITECTURE.md) · [Benchmark protocol](BENCHMARKS.md)

## Build and smoke test

The maintained engine targets Linux x86-64 with GCC, pthreads, OpenMP, Linux AIO and AVX-512/BMI2/VPOPCNTDQ. The current `Makefile` builds both block geometries, codec tests, allocator tests and experimental paths.

```sh
make build
make test
make smoke
```

Use disposable paths. Large experiments can exhaust disk space and RAM. Never run them on production storage or unrelated backing files.

```sh
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
# Disk MiB, RAM MiB, fresh backing file
./build/v32hybrid 16 4 "$work/default.bin"
./build/v32hybrid32 16 4 "$work/capacity.bin"
V32_STREAM=1 V32_PREFIX_WRITE=1 ./build/v32hybrid32 16 4 "$work/experimental.bin"
```

## Adaptive compression prototype — V33

`./build/v33test32 "$work/adaptive.bin" 16` compares legacy and adaptive representations on seven distributions, using 16 MiB per tier. `v33test16` uses the 16 KiB geometry. The `transition` argument tests repeated mixed-mode overwrites and disk reopen. The new format is separate from V32; both old readers and other geometries reject it. The test creates and removes its own fresh backing path. See [V33 results and commands](../releases/v33/README.md).

## Choose a configuration

| Setting | Normal choice | Purpose / caution |
|---|---|---|
| Executable | `v32hybrid` | 16 KiB default format; general performance |
| `v32hybrid32` | Capacity experiments | 32 KiB format, lower index overhead, larger point-update I/O |
| `V32_STREAM=1` | Off | Experimental streaming bulk scheduler; may stop at headroom guard |
| `V32_WAVE_MIB` | 64 | Requested wave limit; maximum 256 MiB, further constrained by memory |
| `V32_PREFIX_WRITE=1` | Off | Experimental partial reads; less submitted traffic, slower local updates in matched tests |
| `V29_VERIFY_KIB` | 4096 | Verification window; 1024 reduces temporary memory |
| `V29_SPARSE_SYNC=1` | Off | Selective index sync; may fall back |
| `V29_AIO_WRITE=1` | Off | Aligned direct-AIO update reads |
| `V31_MAPPED=1` | Off | Bounded mapped bulk path |
| `V26_COMPARE=1` | Off | Two physical inversions with readback; see release command logs |

<details>
<summary><strong>Automatic resource sizing</strong></summary>

`./build/v32hybrid auto auto "$work/auto.bin"` requests the automatic planner. It may select an enormous allocation; inspect a plan first using `V28_PLAN_ONLY=1`, and read the planner's resource estimates and limits. Do not assume the plan will complete. Use manual small allocations while exploring the code. The complete full-size V31 command and V32 interrupted command are archived in their respective releases.

</details>

## Understand the result

A successful small run checks sampled reads, physical point updates, complete readback, physical inversion and readback after disk reopen. It does not prove crash recovery. `logical_Gbps` describes logical bits inverted per second; `submitted_read_bytes` and `payload_write_bytes` measure application I/O, not SSD-level physical traffic. Exit 2 can indicate a guarded resource or format rejection; exit 3 can indicate verification/layout failure. Consult the exact log and source.

For historical reproduction, start with a version's [`README.md`](../releases/v31/README.md), archived source and commands, rather than assuming current executables reproduce every historical implementation.
