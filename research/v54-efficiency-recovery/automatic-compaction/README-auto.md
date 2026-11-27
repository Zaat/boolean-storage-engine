# V54 automatic compaction and packed global sessions — research checkpoint

## Scope and decision
Preserve V53 and prior packed checkpoint; add pressure-triggered maintenance before admitting a user mutation batch, and route adopted packed stores across mixed disk/tmpfs shards. No new on-disk format, no full-capacity run, no personal devices. Test one million localized requests, independent full snapshots, pressure rejection, interrupted maintenance, and mixed-tier routing. Exact prior packed archive verified (27 SHA-256 entries); original packed allocator retained in GitHub. This checkpoint changes only its candidate-selection interface, and adds a policy and router. Immutable base remains authoritative for nonrelocated frames. **Fit-only in-place compaction is not integrated**, because the immutable base identity and crash protocol would need redesign; this is not the final unified engine. No legacy writer on adopted stores.

## Design
- `packed54.py` adds optional bounded explicit frame selection, leaving prior default selection and redo format unchanged.
- `auto54.py` computes prospective pool entries before admitting up to 4096 flips; default high/low watermarks 12000/8000, 8 maintenance rounds, at most 64 candidate frames each. Dense-first ordering avoids sparse low-address starvation; cost-aware first, bounded forced relocation second. Maintenance only changes representation of already committed values. A rejected new batch leaves prior logical state intact even if maintenance has committed. No promise that an operation fits a full arena. Service targets are best effort. No background worker or unbounded growth. Policy settings are runtime configuration, not stored in the manifest.
- `global_auto54.py` reuses bounded LRU router/read grouping, schema 2 root-based manifests, base/arena identity checks, up to 256 shards and 1–4 open sessions. Single cooperative owner. Cross-shard atomic batches rejected before mutations. Each shard has its own bounded pool and arena. Reopen recovers per-shard redo; no cross-shard snapshot/transaction guarantee or concurrent external writer support. RAM volatile.

## Actual results (sandbox, 2026-11-26/27)
- Localized B2b G11, 8,388,608 simultaneous bits, 65,536 distinct words, 16 passes of 65,536 flips each (1,048,576 total), 256 batches of 4096. High/low 12000/6000, 1 MiB arena. 128 maintenance commits including final explicit drain, peak committed pool 8192 entries, peak observed arena allocation 258048 B, final arena zero allocated, final total backing 401408 B; 12.854 s including full snapshots after every pass and final reopen. Exact original base hash unchanged. Repeated toggling/locality intentionally enables reuse; not uniform-random mutation of 700B or a full-capacity claim.
- Separate random B2b G11, 16,777,216 simultaneous bits, seed 54 random addresses, 32768 flip requests in eight batches, 15 maintenance commits, 10 forced rounds, peak committed pool 11978, final pool 9578, 512 active extents, 999424 B arena, total backing 794624 -> 2101248 B (including directory and original base/pool; not peak journal). 11.331 s; exact full snapshot and reopen. Earlier 32-batch attempt hit outer command timeout without summary; excluded, exact abandoned disposable directory removed. Random mutations impose real storage overhead. Do not infer universal sustained throughput from locality test.
- Three policy cases passed (dense-first across 100 sparse low-address groups; full 8-byte arena rejects 16001st distinct word without modifying values; forced sparse fallback). Twelve process-death cases: six cutpoints during maintenance on each of disk and tmpfs; incoming flip batch never partially applied, exact full snapshots, retry once. These are process failures, not power-loss tests.
- Mixed-tier four shards, 16,777,216 simultaneous bits, mixed modes/profiles; 32768 flips across four shards, triggered compaction per shard, one-open-worker cap, eight opens/seven evictions, 508 ordered/boundary reads, all four full snapshots after reopen; duplicate backing and cross-shard batch rejection. Repeat policy and global tests with ASan/UBSan native worker passed. No new OOM/max events reported by current cgroup memory.events at completion (not continuous monitoring). No personal devices.

## Reproduction
Extract the complete checkpoint into disposable sandbox directory. All exact inherited dependencies included. Linux GCC, OpenMP, libzstd, Python 3. Run:
```
sha256sum -c auto-SHA256SUMS
gcc -O3 -march=native -DBLOCK_SHIFT=12 -fopenmp src/staged54.c -lzstd -o staged54
gcc -O3 -march=native -DBLOCK_SHIFT=12 -fopenmp src/reloc54.c -lzstd -o reloc54
gcc -O1 -g -DBLOCK_SHIFT=12 -fopenmp -fsanitize=address,undefined -fno-omit-frame-pointer -no-pie src/reloc54.c -lzstd -o reloc54-san
python test_auto54.py policy
python test_auto54.py stress
python test_auto54.py randomstress
python test_auto54.py faults /mnt/data
python test_auto54.py faults /dev/shm
python test_auto54.py globaltest
RELOC_WORKER=$PWD/reloc54-san python test_auto54.py policy
RELOC_WORKER=$PWD/reloc54-san python test_auto54.py globaltest
```
Run each separately, not one combined long execution. GitHub checkpoint new files plus inherited exact dependencies from packed-extents/relocation-arena and global-addressing; restore with `sh restore-dependencies.sh` in disposable repo checkout. `packed54.py` is the changed copy and must not be overwritten by restoration.

## Next gate
Journaled physical inversion for packed stores: process bounded groups and physical after-images; no orientation flag in place of physical complement; account for immutable base identity and relocated/pool values, reject external readers during pending inversion. Then integrate fit-first storage or explicitly separate modes, sustained random mutation sizing, memory/index improvements, matched full-engine performance and guarded capacity. V53 remains the official 700,004,171,776 B2b record, B1 unchanged. No V54 tag yet.
