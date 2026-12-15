# V54 performance engineering batch — native hot paths and preflight reuse

## Scope
Restored resource-optimization archive and checked all 61 manifest entries before changes. Previous V54 engine, reservation policy, on-disk formats and tests remain intact in the prior commit. This is an experimental checkpoint, not a new release or capacity record. Only disposable sandbox stores were used. Native replay library is optional; Python fallback remains available. All normal operations still require exclusive cooperative ownership; no external-writer, host-power-loss or full-filesystem-progress guarantee.

## Changes
- `src/reloc54.c`: replace per-byte `printf`/`scanf` with bounded bulk hexadecimal conversion. Existing B/D/E frame messages preserved for compatible callers; input is now strictly one complete hex token followed by newline. No generator or lazy representation. Output is checked for write/flush failure.
- `src/invert54.c`: fixed-length preflight validates by decoding once; ZSTD still performs actual complement/recompression and capacity checks. PAIR3/G11 complement every physical selector directly after successful full source decode, avoiding an extra parse; all execution paths still independently decode the output and compare every word to the source complement. Source and output padding rules unchanged. No weakening of arena ZSTD growth rejection.
- `inversion54.py` and `global_invert54.py`: preflight reuse only under the held coordinator lock and matching operation barrier, from the checksummed global intent that is published after all shards pass validation. Compare prepared base/arena/directory/reservation identities before publishing intent; recheck exact identities at local start and retain directory validation. Single-shard start still performs preflight; incompatible changes fail closed. Global state format unchanged; relies on existing cooperative-owner contract, not a malicious-file authentication protocol.
- `src/replay54.c` and `native_replay54.py`: optional native bounded extent-index range and torn-image validation via ctypes; Python fallback uses identical bounds and checks. Publication, hashing, physical writes, syncs, and cursor transactions remain Python-orchestrated. This is not a complete native journal executor. Full-image and selective-patch redo formats unchanged. `INV_NATIVE_REPLAY=0` disables native helper. Build library in trusted disposable checkout.

## Matched actual benchmarks (sandbox)
Each comparison uses exact resource-checkpoint reference binaries/Python, identical frozen input and configuration, independent initialization except for access test. Sequential trials; not a controlled cold-cache/device-throughput study. All verification passed. No full-scale attempt.
- Single-shard PAIR3 E8 1,610,612,736 bits seed 0: reference preflight/run 0.827816/1.729611 s, candidate 0.313935/1.506438 s. Same 76,079,104 B base, 48 chunks, 3,172,772 B peak journal, 152,170,375 B cumulative. Native comparator ~0.266 s. Exact native base hash and complete scan.
- Single-shard PAIR3 E8 4,831,838,208 bits seed 15111065706836454659: reference 2.716431/5.136262 s, candidate 1.009376/4.197681 s. Same 228,225,024 B base, 144 chunks, 3,174,052 B peak journal, 456,491,347 B cumulative; candidate native comparator 0.711137 s. Exact native hash/full scan.
- Global 1,610,612,736 bits, four simultaneous shards, 2 disk/2 tmpfs, B2b PAIR3/G11 two seeds, shared reserve: reference preflight/run 1.106883/3.121424 s, candidate 0.400896/1.680980 s. Same 75,735,040 B base, 32 MiB reserve, 52 chunks, 3,172,566 B peak, 151,522,016 B cumulative. Four exact native hashes/full scans, 12 relocated frames, 12 pool words and 1,044 ordered reads per trial. No new max/OOM events.
- Larger global 4,831,838,208 simultaneous bits, same layout and two seeds: reference 2.942218/9.337593 s, candidate 1.200925/4.709792 s (51.87% reduction total). Same 227,205,120 B base, 32 MiB reserve, 148 chunks, 3,174,105 B peak, 454,506,768 B cumulative. Four exact native hashes/full scans, 12 relocated frames, 12 pool words and 1,044 reads per trial. Candidate native base-only comparator 0.821461 s; recoverable run still ~5.73x slower, performance gate not passed. No new max/OOM events.
- Actual 4,831,838,208-bit G11 store, one base (226,148,352 B), same adopted overlays/pool and 4,152 word queries, reference/candidate/candidate/reference. Reference 1.537171/0.946114 s; candidate 0.214925/0.234577 s; mean 1.241643 vs 0.224751 s (5.52x). All reply hashes identical. Not cold-cache benchmarking.
- Localized million-flip regression reference 12.188401 s vs candidate 9.465415 s; same 1,048,576 requests, 65,536 words, 128 maintenance commits, 8,192 peak pool, 258,048 B peak arena, 401,408 B final backing and zero residual arena. Independent full snapshots every pass/reopen. Separate random 32,768 requests over 16,777,216 bits, reference 11.055360 s vs candidate 3.484324 s, same 15 maintenance commits, 9,578 final pool, 512 active extents, total backing 794,624 -> 2,101,248 B. Exact full snapshots/reopen; random storage growth remains.

## Regression evidence
18 format/profile full double-inversion tests and 18 sanitizer reader/planner repeats; 24 forced codec ASan/UBSan tests; 50 disk/tmpfs single-shard process-death cases, four intent cuts, six invalid redo rejections, ZSTD growth rejection, four Python fallback repeated-death cases; 15 shared global interruption cases, three repeated-death, five shared-reservation rejection cases, seven global stale/invalid cases, one patch shared interruption. Final coordinator barrier check hardened after first tests, four targeted cases rerun and larger global benchmark after change. Native/Python differential validation 5,120 cases (valid, malformed, random corruption, torn image); native replay helper itself not sanitizer-instrumented. Automatic compaction policy and mixed-tier router regressions passed. All logged tests completed; no new full-filesystem exhaustion test, previous resource checkpoint remains evidence. No scratch data remains; tmpfs allocation zero at completion.

## Reproduction
Extract this archive into a disposable directory (or restore dependencies in a disposable repository checkout). `sha256sum -c performance-SHA256SUMS` checks exact source, reference code and evidence. Linux GCC, OpenMP, libzstd, Python 3. Build:
```
for n in staged54 reloc54 invert54; do
  gcc -O3 -march=native -DBLOCK_SHIFT=12 -fopenmp src/$n.c -lzstd -o $n
done
for n in reloc54 invert54; do
  gcc -O3 -march=native -DBLOCK_SHIFT=12 -fopenmp -Isrc reference/$n.c -lzstd -o $n-ref
  gcc -O1 -g -DBLOCK_SHIFT=12 -fopenmp -fsanitize=address,undefined -fno-omit-frame-pointer -no-pie src/$n.c -lzstd -o $n-san
done
gcc -O3 -march=native -shared -fPIC -Wall -Wextra src/replay54.c -o replay54.so
gcc -O1 -g -DBLOCK_SHIFT=12 -fopenmp -fsanitize=address,undefined -fno-omit-frame-pointer -no-pie src/test_invert54.c -lzstd -o test-invert54-san
./test-invert54-san
python test_native_replay54.py
python test_inversion54.py profiles
RELOC_WORKER=$PWD/reloc54-san INV_PLANNER=$PWD/invert54-san python test_inversion54.py profiles
python test_inversion54.py faults /mnt/data
python test_inversion54.py faults /dev/shm
python test_inversion54.py repeat /mnt/data
python test_inversion54.py repeat /dev/shm
python test_inversion54.py phases /mnt/data
python test_inversion54.py phases /dev/shm
python test_inversion54.py intent_faults
python test_inversion54.py rejects
python test_inversion54.py preflight_reject
INV_NATIVE_REPLAY=0 python test_inversion54.py repeat /mnt/data
INV_RESERVE=shared python test_resource54.py cases 0 4
INV_RESERVE=shared python test_resource54.py cases 4 9
INV_RESERVE=shared python test_resource54.py cases 9 15
INV_RESERVE=shared python test_resource54.py repeats
INV_RESERVE=shared python test_resource54.py reject_cases
INV_PATCH=1 INV_RESERVE=shared python test_resource54.py cases 5 6
python test_global_invert54.py rejects
python test_auto54.py policy
python test_auto54.py globaltest
python bench_access54.py 1152
python test_auto54.py stress
python test_auto54.py randomstress
python bench_inversion54.py 384 0
python bench_inversion54.py 1152 15111065706836454659
INV_RESERVE=shared python bench_resource54.py
INV_RESERVE=shared python -c 'from bench_resource54 import bench; bench(288)'
```
For matched reference trials extract the previous resource-optimization archive to a separate directory and build original source as documented there, or use the supplied reference Python modules and `*-ref` binaries with unchanged inherited dependencies in a separate disposable directory (do not load candidate `replay54.so`). Run each test separately to avoid execution limits.

## Decision
Retain the candidate for unified-engine qualification; correctness and access improvements are material. Recovery still misses the original <=25% slowdown target, especially compared with native base-only inversion. Full native transaction execution, fit-first integration, cross-shard atomic mutation, guaranteed metadata-space reservation and host-power-loss remain unqualified. Do not expand feature scope indefinitely; choose an explicit release profile, repeat matched codec/normal-mode performance, exact tier placement and guarded capacity qualification. Official V53 record remains 700,004,171,776 B2b Booleans; B1 unchanged. No new release.
