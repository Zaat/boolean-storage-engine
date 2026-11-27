# V54 inversion optimization — persistent planner and binary/patch redo

Research only. Restored previous single-shard inversion checkpoint and verified all 41 entries in its SHA-256 manifest before editing (see inherited manifest). No new release or capacity record. The existing V53 release and earlier research remain unchanged.

## Changes
- Persistent native base planner uses a binary request/response stream, loads/validates the full extent index once, checks current index records against loaded geometry on each chunk, and suppresses bulk response data during preflight. Two workers with thread-local codec workspaces produce disjoint before/after image ranges. The conservative full logical complement validation is retained for every planned frame. Arena extent planning still starts a native process per frame.
- Default binary redo `INV54B01`: bounded checksummed metadata and raw paired before/after byte images, replacing base64. Optional `INV_PATCH=1` selects `INV54P01`, coalesced changed spans plus SHA-256 of both full images; reconstructs both from current stored bytes, validates unexpected changes inside and outside patches, and falls back to full images when patches cost more or exceed 65,536 spans. Both formats have outer checksums, bounds and existing transaction geometry/identity checks; both supported by new replay irrespective of current mode. Full backing after-images are still written; patch journaling reduces journal traffic, not base-write traffic. No format migration of pending legacy JSON redo; finish those using original version before switching. No authentication or external-writer guarantee. Existing packed access barrier, cursor, phase and forward-only recovery semantics remain. RAM volatile; process-death tests only. No actual reserved recovery workspace, cross-shard coordinator, or ZSTD aligned-size-changing overflow support yet.

## Results
Sequential, disposable B2b PAIR3 E8 trials, two frozen seeds (0, 15111065706836454659), two-worker native controls, exact base hashes and full native verification scans, no base allocation increase. Empty arena/pool in throughput trials; populated overlays in correctness tests. Timing variability, warm-cache effects and historical comparison limit causal interpretation. All seconds wall time; preflight separate.

| Configuration | Bits per trial | Mean native s | Mean preflight s | Mean recovery s | Peak journal bytes | Mean cumulative journal bytes |
|---|---:|---:|---:|---:|---:|---:|
| Previous (historical) | 1610612736 | 0.288066 | 1.792245 | 3.682203 | 4231679 | not measured |
| Persistent + binary, serial | 1610612736 | 0.257838 | 1.482981 | 2.328600 | 3173860 | not measured |
| Parallel binary, first pair | 1610612736 | 0.246879 | 0.751966 | 1.558382 | 3173860 | not measured |
| Final binary | 1610612736 | 0.240646 | 0.783201 | 1.673076 | 3173860 | 152169055 |
| Final optional sparse patch | 1610612736 | 0.268196 | 0.808860 | 2.184391 | 272366 | 13049747 |
| Final binary larger | 4831838208 | 0.792176 | 2.318615 | 4.683838 | 3174052 | 456498139 |

Final matched binary vs patch at 1.61B: 91.42% lower mean cumulative journal payload, 91.42% lower peak, patch execution 30.56% slower. Peak reduction from historical JSON to binary ~25%; first parallel binary pair 57.68% lower recovery wall vs historical. Final large binary ~5.91x native excluding preflight, fails <=25% penalty gate; 144 chunks each. One intermediate timing attempt interrupted by tool execution limit, excluded, exact scratch directory removed after checking no remaining workers. Incomplete log retained separately, not included in results. Cgroup memory.events at completion zero max/OOM (not continuously sampled). No personal devices.

## Correctness
Binary and patch each: 18 full format/profile tests and 18 sanitizer-planner repeats (modes 3/4/5 x six profiles, actual base, three relocated frames, three pending words), 50 disk/tmpfs interruption cases, four intent cuts, six malformed/stale journal rejection cases, valid ZSTD growth rejection unchanged. All full snapshots match complement and reversal; base bytes identical after double inversion. Patch unit test: 27 exact before/after/torn reconstructions, 17 corrupt/malformed rejections, bounded span fallback. Patch profiles/recovery suite ran after span cap was added; final-patch logs use final bounded implementation. Sanitizers cover native planner, not Python. Earlier forced codec tests retained in prior checkpoint, not rerun here. No exhaustive malformed format or power-failure qualification.

## Reproduction
Extract full zip into disposable directory, verify `sha256sum -c fast-SHA256SUMS`. Build:
```
gcc -O3 -march=native -DBLOCK_SHIFT=12 -fopenmp src/staged54.c -lzstd -o staged54
gcc -O3 -march=native -DBLOCK_SHIFT=12 -fopenmp src/reloc54.c -lzstd -o reloc54
gcc -O3 -march=native -DBLOCK_SHIFT=12 -fopenmp src/invert54.c -lzstd -o invert54
gcc -O1 -g -DBLOCK_SHIFT=12 -fopenmp -fsanitize=address,undefined -fno-omit-frame-pointer -no-pie src/invert54.c -lzstd -o invert54-san
python test_patch54.py
```
Run test_inversion54.py profiles, faults /mnt/data, faults /dev/shm, repeat /mnt/data, repeat /dev/shm, phases /mnt/data, phases /dev/shm, rejects, preflight_reject, intent_faults separately. Repeat with INV_PATCH=1, and profiles with INV_PLANNER=$PWD/invert54-san. Bench: `python bench_inversion54.py 384 0` and `384 15111065706836454659`; repeat with INV_PATCH=1; `1152` for larger binary. All scratch disposable. Archive contains final source and raw logs, not payloads or executables. Earlier serial and first parallel timings recorded before final patch addition; reproduce final results with current source. GitHub dependency restoration script copies inherited exact sources without overwriting changed files.

## Decision
Retain full binary redo as default research candidate and sparse patches as optional lower-write journal, not promotion. Next global coordinator and actual reserved recovery workspace, then performance profiling and native transaction path (eliminate redundant Python data copies/checks, preserve full validation and recovery semantics); consider larger chunks only after guard measurements. V53 remains official 700004171776 B2b bits, B1 unchanged. No 710B qualification.
