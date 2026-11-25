# V35 physical-storage verification probe

Standalone experiment, not a V34/V35 full-engine build. Private GitHub source could not be cloned into the compatible Linux x86-64 benchmark sandbox because network resolution was unavailable. A compact extraction of V34's hybrid_v18.c codec (entropy enabled), with the existing V35 verifier, used 512 KiB blocks, buffered pread/pwrite, distinct RAM extents, and a simplified in-memory extent index. File close/reopen retains that index; this is not the engine's persistent index reopen test. POSIX_FADV_DONTNEED advice does not guarantee cold storage. Actual encoded values were physically flipped, re-encoded and inverted; the oracle was only used for initialization and verification. No lazy inversion.

| Logical bits | Scalar mean s | SIMD mean s | Speed ratio |
|---|---:|---:|---:|
| 671088640 | 0.049996375 | 0.014198375 | 3.5213x |
| 19327352832 | 1.944709625 | 0.826540500 | 2.3528x |

Both sizes completed 16 full scans (eight per method, alternated before and after physical inversion) with 4,000 flips consumed each, zero mismatches, and detection of all 65,536 corrupted words after deliberately inverting a RAM block. Restoration also passed. The larger run had 2,048 logical disk MiB and 256 logical RAM MiB; allocated disk 1,886,162,944 bytes including retired extents, RAM live 204,694,652 bytes, peak RSS 203,392 KiB. Linux AMD EPYC 9V74, GCC 14.2.0, -O3 -march=native. No OOM events reported. Scratch backing files removed.

Exact standalone probe sources, both raw logs, and SHA-256 manifest were exported as v35-physical-probe.zip in the conversation. The large raw log is also in this directory. The probe does not test the actual V34 extent allocator, persistent index reopen, AIO or RAM arena. V34 remains the published record at 375,004,332,032. Next gate: transfer complete private source to a compatible Linux runner and compile and compare the actual V35 hybrid binary. No full-engine speedup or new capacity claim.
