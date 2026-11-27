# V54 recoverable physical inversion — single-shard checkpoint

Experimental, exclusive cooperative owner, no new release. Inherited exact automatic-compaction archive verified before editing (30 SHA256 entries). `src/invert54.c` reuses staged54 native codecs: read-only planner generates binary index/data before/after images, validates decoded complements, bounds physical data per chunk at 4 MiB and 1024 frames. All six modes supported; ZSTD recompression must fit existing capacity. `inversion54.py` uses a persistent checksummed intent, base/arena phases, monotonic cursor, bounded base64 redo, exact replacement-word after-directory, and final cleanup. Inversion modifies the hidden base as well as every live relocated frame and full authoritative replacement word. No generator or lazy inversion. Explicit `start()` and `run()` (resume only) prevent a retry after completion from starting a new inversion. `packed54.py` checks pending intent/redo under its cooperative lock before normal access. Old API/native writers are unsupported on adopted or pending stores. Global coordinator not implemented at this checkpoint.

A read-only preflight plans all chunks and checks arena capacity before publishing intent. Packed ZSTD extents whose aligned size changes are rejected, rather than attempting relocation; base ZSTD must fit reserved original cap. Base inode/size and timestamps are checked at clean checkpoints; pending writes accept bytewise before/after mixtures only within the journaled ranges and require unchanged unrelated backing. This is not cryptographic protection against an external writer modifying bytes outside the pending range. Metadata is checksummed, not authenticated; not a hostile-file audit. Directory remains unavailable until all physical phases finish and the final complemented pool and updated base identity are atomically published. Recovery is forward-only. No power-loss or host-reboot qualification; tmpfs volatile. The guard checks headroom, but does not preallocate a physically dedicated recovery reserve; external space consumption may block further new chunks. Operator must restore headroom; redo replay does not reapply admission guard. No full-scale run or default-mode promotion.

## Measured tests
- All 18 modes 3/4/5 x profiles 0–5, seed 0, each 4,194,304 simultaneously stored bits with 3 relocated frames, 3 pending full replacement words including relocated overlap. Full snapshots after physical inversion and double inversion; all 18 base files byte-identical after reversal. Repeat all 18 with ASan/UBSan native planner, no error. Independently forced 24 codec cases under sanitizers (6 modes x 4 patterns), exact logical complement and reversal, same bytes required for fixed-length codecs. Sanitizers do not instrument Python or all engine codepaths.
- 50 process-interruption cases on disk/tmpfs: 14 base transaction cutpoints per tier (including a genuinely partial compressed-data write), 4 repeated recovery per tier, 7 arena/final publication per tier. Four additional intent publication cuts on disk. All full snapshots exact; pending direct packed reader rejected in 28 base cases; resume after finish returns no pending operation, not a fresh inversion. Six malformed/stale redo tests rejected without changing backing. Forced valid ZSTD arena extent grows 1176 -> 1183 bytes; rejected before intent, all original files and values unchanged. No claim of exhaustive corruption testing.
- Two sequential matched B2b PAIR3 E8 stores, 1,610,612,736 bits each, seeds 0 and 15111065706836454659. Empty adopted arena/pool, native control copy of 76,079,104 B base in disposable test only. Native two-worker inversion wall 0.305741 / 0.270391 s; read-only planner preflight 1.752978 / 1.831512 s; recoverable run 3.787905 / 3.576500 s. 48 chunks per seed; max live journal 4,230,231 / 4,231,679 B; submitted base/index bytes 76,077,808 / 76,076,488. Exact base hash matches native control, native full scan1 with V52_UNMUTATED=1 and 48,000 sampled plus 4096 random reads zero errors; base allocation unchanged. Two trials, warm-cache effects, serial Python orchestration vs native 2 workers; not controlled full-scale I/O latency. Mean recoverable run ~12.8x native; preflight included ~19x; fails initial <=25% inversion overhead goal. No OOM/max events in cgroup at completion, not continuously sampled. No new capacity record.

## Reproduction
Use Linux GCC, OpenMP, libzstd, Python 3. Extract complete source checkpoint or restore exact dependencies from repository (script in this directory). In a disposable directory:
```
sha256sum -c inversion-SHA256SUMS
gcc -O3 -march=native -DBLOCK_SHIFT=12 -fopenmp src/staged54.c -lzstd -o staged54
gcc -O3 -march=native -DBLOCK_SHIFT=12 -fopenmp src/reloc54.c -lzstd -o reloc54
gcc -O3 -march=native -DBLOCK_SHIFT=12 -fopenmp src/invert54.c -lzstd -o invert54
gcc -O1 -g -DBLOCK_SHIFT=12 -fopenmp -fsanitize=address,undefined -fno-omit-frame-pointer -no-pie src/invert54.c -lzstd -o invert54-san
gcc -O1 -g -DBLOCK_SHIFT=12 -fopenmp -fsanitize=address,undefined -fno-omit-frame-pointer -no-pie src/test_invert54.c -lzstd -o test-invert-san
./test-invert-san
python test_inversion54.py profiles
INV_PLANNER=$PWD/invert54-san python test_inversion54.py profiles
python test_inversion54.py faults /mnt/data
python test_inversion54.py faults /dev/shm
python test_inversion54.py repeat /mnt/data
python test_inversion54.py repeat /dev/shm
python test_inversion54.py phases /mnt/data
python test_inversion54.py phases /dev/shm
python test_inversion54.py rejects
python test_inversion54.py preflight_reject
python test_inversion54.py intent_faults
python bench_inversion54.py 384 0
python bench_inversion54.py 384 15111065706836454659
```
Run separately, disposable files only. Do not overwrite historical logs when reproducing. Next: global coordinator, actual reserved recovery workspace, native persistent planner, binary journals/coalesced selector patches, larger matched qualification. V53 remains official; 710B not qualified.
