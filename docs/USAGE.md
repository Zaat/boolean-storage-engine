# Usage and reproduction

[Overview](../README.md) · [Architecture](ARCHITECTURE.md) · [Benchmark protocol](BENCHMARKS.md)

## V54 Q4 experiment

Read [V54 release evidence](../releases/v54/README.md). In a disposable Linux checkout, verify `SHA256SUMS`, build with `make -j2 all` from `releases/v54`, and start with the documented small qualification and interruption tests. The exact historical live placement is archived evidence, not an allocation permit; refresh the raw sizing rows and resource plan before any new large run. `full_run54.py` requires immutable source/binary fingerprints, dedicated paths, resource guards, checksummed stage receipts and refuses uncertain initialization or mutation replay. Never use personal machines or production storage. The completed 715B payload is absent after reset. Restore the archived raw evidence with `python restore_evidence.py NEW_DIRECTORY`.

## V53 paired-run experiment

Read [V53 release evidence](../releases/v53/README.md) and [extended qualification](../research/v53-extended/README.md). Build the engine and run only small disposable tests first. Historical `run53.py` uses dedicated fixed paths and an exact resource placement, requires clean stage logs and refuses existing backing on setup. It is not a generic full-scale command. Read-only global API operates on a clean manifest with exclusive ownership; no arbitrary write API or full crash recovery. The 700B checkpoint is partly volatile and absent from GitHub.

## V52 hybrid experiment

Read [V52 notes](../releases/v52/README.md). The full historical supervisor assumes the exact retained V51 checkpoint and sandbox limits, and mutates in place. Do not run it on unrelated data. Start with the documented small three-history mixed-tier smoke and sanitizer tests. RAM-backed tmpfs files count toward the cgroup and cannot be flushed to the nearly full disk at this capacity. No crash-atomic recovery or payload in GitHub.

## V51 expansion experiment

Read [V51 release notes](../releases/v51/README.md) before any use. V51's historical fixed-path supervisor changes an existing V50 checkpoint in place; do not invoke it on an unrelated store, on clone or on production storage. Build and first reproduce a small V50 checkpoint plus two appended shards in a disposable directory. The previous state is not a backup. The V51 manifest describes the expanded clean store; the V50 catalog is stale. No large payload in GitHub.

## V50 experimental staged smoke

See [V50 release notes](../releases/v50/README.md). Linux GCC, OpenMP and libzstd development headers are required for this separate experimental harness. Run the small disposable two-shard example from the release directory, not the full-scale supervisor. The historical `step.py` has fixed full-size paths and is preserved only as evidence. Never invoke it on an existing verified checkpoint. The 400B payload is not in GitHub.

## Build and smoke test — stable native engine

The maintained engine targets Linux x86-64 with GCC, pthreads, OpenMP, Linux AIO and AVX-512/BMI2/VPOPCNTDQ. The current `Makefile` builds default and experimental block geometries, codec tests, allocator tests and experimental paths.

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

## Capacity geometry — V34

Use disposable paths and start small. The larger formats and direct sector scheduler are experimental and can reduce point-operation throughput.

```sh
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
MALLOC_ARENA_MAX=2 V34_TIGHT=1 V34_PUNCH=1 V22_DIRECT=1 V29_VERIFY_KIB=1024 V25_CHUNK_MIB=2 ./build/v34hybrid512 64 16 "$work/capacity512.bin"
```

`v34hybrid128` supports the 128 KiB geometry. The 375B run used nearly all available disk and RAM and is **not** a safe default configuration. See [V34 notes](../releases/v34/README.md) for exact evidence and limits.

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

## V55 Q32 experiment

[Restore the sealed V55 archive](../releases/v55/README.md#github-release-packaging) and verify both manifests. Use an empty disposable Linux environment and the build/reproduction commands in README-development.md, inside the release archive or its source mirror. Fresh `make -j4 all`, native span/replay shared libraries and planner/import binaries are required. Start with the 33.55M-bit mixed-tier smoke; refresh exact sizing and placement before any larger run. The 750B payload is not included. Never reuse historical admission or silently replay uncertain mutation/init steps. See full_run55.py for the guarded staged workflow.
