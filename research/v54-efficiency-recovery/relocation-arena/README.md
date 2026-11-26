# V54 relocatable extent arena — experimental checkpoint

## Scope and pre-test decision
Prove a bounded relocation path on actual V53/V54 compressed backing, preserve every value on process interruption and reject capacity exhaustion without losing pool entries. No capacity record, no new numbered release, no personal-device compute. Existing V54 fit-only compactor and global interface remain separate. This prototype deliberately uses 4096-byte physical slots to simplify recovery. It is not a replacement for dense packing.

## Design
`src/reloc54.c` reuses the exact V54 integrated codec and optimized Golomb header; opens an immutable V53/V54 base and decodes actual stored frames or arena payloads, never uses the generator for retrieval. The native worker re-encodes candidate frames and checks a round trip. `relocate.py` adopts a disposable base + existing pool into a separate single-owner store directory. The base and original pool are thereafter immutable snapshots; the checksummed directory and arena plus directory replacement words are authoritative. The previous API/native benchmark cannot read relocated state; DO NOT use legacy readers/writers on an adopted directory. No transparent format migration, global-router integration, or inversion yet.

Each occupied slot holds an encoded frame with explicit physical values, mode, length and SHA-256 in the directory. Slots are allocated only as needed, reused on rewrites and released when the entire current frame equals its original base. Free slots are reused before growing the file; physical file high-water allocation is retained, not hole-punched or shrunk. Base and retired bytes remain allocated and must be charged, not counted as extra logical capacity. Hard limit 1–4096 slots (maximum 16 MiB), 64 frames per transaction, 4096 flips per mutation batch, 16000 pending full-word replacements, 2 MiB metadata and 8 MiB journal bounds. Guard reserves 1 GiB filesystem and 512 MiB cgroup headroom plus conservative journal allowance. Pool limit still applies when arena fills; no automatic compaction. Re-encodes all selected frames, including those that might fit their original extent. Future integration should prefer fit-only compaction, then packed overflow only for unfittable frames.

Commit: journal contains before/after directory and bounded slot after-images (and before bytes); sync and publish journal, write and sync arena, atomically publish directory (including pool), retire journal. Reopening under exclusive cooperative lock replays idempotently. Validate base identity including timestamps, arena inode, directory epochs, slot hashes, bounds, uniqueness and before/after compatibility before writes. Process-death fault injection only. Adoption itself is not interruption-safe; an orphan arena after an interrupted initial setup requires explicit inspection, not automatic adoption. Not a hostile-file/security audit or a power-loss guarantee; no concurrent legacy writers. RAM remains volatile. JSON metadata, text IPC and full metadata rewrite per transaction are research-only performance limitations.

## Actual tests (2026-11-26 sandbox)
- Source restoration: prior fit-compaction archive checksums passed; V53 publication bundle Git blob hashes and all 254 release checksum entries verified; integrated source bundle blob hashes verified. Native worker uses decoder-iteration2 Golomb header. Existing frozen profiles unchanged.
- 18 full profile/format tests, 8,388,608 simultaneous bits each, modes 3/4/5 and profiles 0–5, 1000 deterministic random flip requests per trial. Exact full decoded snapshots before/after mutation, compaction, reopen and reversal; all pool words absorbed with sufficient arena slots; original base hash unchanged. Original 15 trials completed before batch timeout; remaining three rerun, included only completed trials.
- Sustained B2b G11: 196,608 flips across 65,536 distinct words, 48 compactions, 2.890 s elapsed, 8,388,608 simultaneous bits. All pool entries absorbed. Arena high-water 524,288 bytes (128 slots); reversal releases slots, third pass reuses all without growing allocation. Full snapshots checked at each pass. Not a million-flip or full-scale claim. Locality is intentional, not uniform random across a 700B store.
- Hard two-slot bound: third frame remains in pool, reverting first frame frees slot, third then compacted; exact full snapshot, 8192-byte file.
- 44 disk/tmpfs relocation process deaths (13 transaction + 9 recovery per tier), 6 active-slot overwrite/reuse process deaths, 11 disk pool-only process deaths. 6 invalid/stale redo rejections without writes. 9 targeted ASan/UBSan native worker cases; larger sanitizer snapshot batch timed out, excluded. No full engine sanitizer or power-loss claim.
- B2b G11 random 1000 flip requests: 253 slots; 386,273 B encoded, 1,036,288 B actual arena allocation (2.683x encoded). Original base 393,216 B; initial total allocation 401,408 B; final total 1,458,176 B including directory 24,576 B and retired original pool 4,096 B, excludes filesystem overhead and peak journal. This is much worse than retaining sparse replacements for randomly scattered mutations. No improvement to full-store capacity. Correctness-first prototype, not accepted as default.
- Two abandoned disposable overlay stores from timeouts identified and removed. No full-scale allocation attempted. No new OOM claim (not continuously monitored).

## Reproduce
In a fresh disposable directory, copy `releases/v53/src/*.h`, `v54-next/integrated/staged54.c`, `decoder-iteration2/golomb11.h` into `src/` (paths relative to repository research root for V54). Copy `fit-compaction/session54.py` alongside `relocate.py` (provided here for exact reproduction). Then:
```
gcc -O3 -march=native -DBLOCK_SHIFT=12 -fopenmp src/staged54.c -lzstd -o staged54
gcc -O3 -march=native -DBLOCK_SHIFT=12 -fopenmp src/reloc54.c -lzstd -o reloc54
gcc -O1 -g -DBLOCK_SHIFT=12 -fopenmp -fsanitize=address,undefined -fno-omit-frame-pointer -no-pie src/reloc54.c -lzstd -o reloc54-san
python test_relocate.py capacity
python test_relocate.py stress
# split profiles with MODES=3,4 or PROFILES=0,1,2 etc. if needed
python test_relocate.py profiles
python test_relocate.py faults /mnt/data
python test_relocate.py faults /dev/shm
python test_relocate.py rejects
python test_relocate.py reuse_faults
python test_relocate.py pool_faults
python test_relocate.py accounting
RELOC_WORKER=$PWD/reloc54-san python test_relocate.py small_san
```

## Decision and next gate
Retain this as reference for crash-resumable relocation, not a promotion. Next design packed size-class or variable extents with a bounded reusable allocator, physically reclaim obsolete allocations when safe, and integrate fit-only compaction before relocation. Measure total allocated bytes, not encoded bytes, with matched mutation locality and random distributions; retain pool for sparse changes when cheaper. Integrate with existing session/global interface and fail closed against legacy tooling. Only after those gates, automatic compaction and million-flip stress; recoverable physical inversion still pending. V53 remains official 700,004,171,776 B2b bits; original B1 record unchanged.
