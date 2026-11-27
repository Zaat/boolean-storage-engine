# V54 global recoverable inversion — research checkpoint

## Design and scope
Extends the exact binary/patch inversion checkpoint (prior manifest verified) with a cooperative coordinator for schema-2 packed manifests, up to 256 contiguous shards. Acquires manifest and all shard locks in stable pathname order before preflight; checks duplicate backing identities and geometry. A checksummed global intent binds the exact manifest and initial shard identities. All shard barriers installed before physical inversion. Each local operation uses the global operation ID, persistent cursor and retained done receipt; global cursor advances only after local completion. All receipts and barriers survive process death until global completion is published. Cleanup is idempotent, and an already released shard may accept new mutations after all shards were physically completed. Global API rejects access until cleanup completes. Direct updated packed and single-shard inversion APIs reject active shard barriers; before all barriers are installed, unmarked shards can still be accessed directly, but any intervening change causes fail-closed preflight before inversion. Legacy tools and independent writers not supported. No full rollback/cancel procedure; a stale intent at barrier installation requires inspection. Direct readers must use the updated API. No lazy inversion or generator retrieval.

Preflight checks all native codecs and arena extents, and estimates aggregate per-filesystem headroom for retained state/markers and one active journal, and cgroup headroom. This is admission accounting only, NOT a dedicated reserved workspace; external space pressure may still prevent resume. Local preflight repeated when each shard starts; only one native planner active. RAM is volatile; missing RAM shard fails closed. No host power-loss guarantee or cross-shard atomic mutation batches. Existing single-shard start/resume continues to work. ZSTD overflow aligned-size changes still rejected before inversion. Experimental, not promotion.

## Measured results
- Four mixed-tier shards, 16,777,216 bits, modes 3/4/5 and four profiles, actual relocated and pending replacement words. Full independent snapshots after physical inversion and reversal; all four base byte sequences return exactly, 31 ordered reads per orientation. First inversion 12 chunk commits, peak journal 525859 B. Repeat with ASan/UBSan native planner and reader passed; optional patch mode full repeat passed. Single-shard regression passed.
- 25 global process interruption scenarios across two disk/tmpfs shards, including intent, barrier installation, local physical writes, final publication, retained completion receipts, global cursor and cleanup; 5 repeated interruption scenarios (two deaths each); 4 additional patch-mode cut scenarios. All completed exact full snapshots and compatible reader rejection where barriers pending. 7 rejection cases: changed manifest, unmarked shard modified, bad barrier, invalid cursor/missing receipt, competing lock, duplicate root. No data writes on rejection. Additional cleanup test preserves newly committed mutation and arena growth on already released shard. Missing RAM test intentionally removes disposable RAM backing; fails closed without reconstructing, disk unchanged. Two scratch roots left by combined fault-suite timeout removed after checking no workers; complete separate reruns included only.
- Larger trial: 1,610,612,736 simultaneous B2b bits across four 96-group shards, two disk/two tmpfs, modes 4/5, seeds 0 and 15111065706836454659. Base backing 75,735,040 B (38,039,552 disk, 37,695,488 RAM), no base growth. 52 chunk commits, peak live journal 3,172,566 B, cumulative journal 151,522,016 B. Native per-shard inversion wall sum 0.372860 s; global preflight 1.133785 s; recoverable execution 3.175199 s. All four base hashes match native controls; all four full native base verification scans and random reads report zero errors; all 12 relocated decoded frames and 12 replacement words complemented exactly; 1044 ordered global queries complement exactly. Native scans use empty retired adoption pools, not authoritative overlay verification; overlays checked separately. Cgroup max/OOM events zero before/after, not continuous peak monitoring. Timing includes global coordination, repeated preflight and overlays, not isolated overhead; ~8.5x native wall sum, not within performance gate. No personal devices used.

## Reproduce
Extract archive into disposable directory, `sha256sum -c SHA256SUMS`. For GitHub checkout use restore-dependencies.sh first. Linux GCC/OpenMP/libzstd and Python 3:
```
gcc -O3 -march=native -DBLOCK_SHIFT=12 -fopenmp src/staged54.c -lzstd -o staged54
gcc -O3 -march=native -DBLOCK_SHIFT=12 -fopenmp src/reloc54.c -lzstd -o reloc54
gcc -O3 -march=native -DBLOCK_SHIFT=12 -fopenmp src/invert54.c -lzstd -o invert54
python test_global_invert54.py correctness
python test_global_invert54.py faults 0 13
python test_global_invert54.py faults 13 25
python test_global_invert54.py repeated
python test_global_invert54.py rejects
python test_global_invert54.py cleanup_write
python test_global_invert54.py lost_ram
INV_PATCH=1 python test_global_invert54.py correctness
INV_PATCH=1 python test_global_invert54.py faults 16 20
MODES=4 PROFILES=3 python test_inversion54.py profiles
python bench_global_invert54.py
```
Run independently to avoid outer tool limits. Sanitizer builds for src/invert54.c and src/reloc54.c: replace optimization flags with `-O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer -no-pie`, output invert54-san and reloc54-san; `INV_PLANNER=$PWD/invert54-san RELOC_WORKER=$PWD/reloc54-san python test_global_invert54.py correctness`. All scratch data disposable. Archive excludes binaries and stored payloads.

## Next gate
Dedicated replay-space reservation and efficient native transaction path; eliminate repeated preflight/index loads and costly copies with measured controls, while maintaining full validation and recoverability. Larger qualification only after resource/performance gates. Fit-first integration and cross-shard atomic mutation remain open. V53 remains official 700,004,171,776 bits, B1 unchanged; no V54 release or new capacity record.
