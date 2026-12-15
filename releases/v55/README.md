# V55 — 750 billion physically verified Booleans

Qualified on 2026-12-05. Verified experimental release. Frozen B2b seed 0, mode 7 Q32, 178,814 corpus groups, 21 disk plus 2 authoritative tmpfs shards. Original B1 record remains 375,004,332,032. No generator-backed reads or lazy inversion. Actual data remains held at final audit; volatile payload is not included in this archive.

## Results

- 750,000,275,456 simultaneously stored, mutated, physically inverted and verified bits; raw equivalent 93,750,034,432 bytes.
- Base allocation 32,354,729,984 B; disk 30,315,155,456 B; RAM 2,039,574,528 B; all backing 32,388,567,040 B including 33,554,432 B shared recovery reservations.
- 183/183 stage receipts, 46 full shard scans, 4,000 mutation requests (3,999 distinct words), 48,000 sampled reads and 4,096 additional native reads per orientation; 8,096 global API reads per pass.
- 11,177 recoverable physical inversion commits in 88 bounded slices; cumulative journal payload 577,303,855 B, peak journal 51,820 B. This is logical submitted journal payload, not physical SSD writes.
- Sampled stage seconds 954.931284, inversion 454.571874, initialization 168.771208, preflight 93.175734. Excludes between-stage overhead; not end-to-end wall clock.
- Peak sampled cgroup 3,173,101,568 B; peak sampled process tree RSS 150,167,552 B; minimum available disk 1,660,174,336 B and tmpfs 1,062,010,880 B. Zero verification errors, new max or OOM events.

## Reproduction and evidence

Run sha256sum -c SHA256SUMS from this directory. The exact run engine source and the fingerprinted binaries are in engine/, the sizing CSVs are in sizing/, and all raw full-run evidence is in evidence/. live-plan.json is the exact admitted plan, not reusable for a fresh environment. The complete predecessor checkpoint F/G (including all earlier deltas, tests, raw logs and exact sizing methodology) is included. Historical V54 README files and manifest are explicitly labeled; their original source is in the nested checkpoint, not this modified engine. The archived run source and binary hashes can be checked directly against evidence/plan.json. The archive contains no physical multi-GB payload.

For a new run, see the F/G README. Rebuild in an empty scratch environment with make -j4 all and the additional shared-library/planner/import commands described there. Refresh placement_wide55.py; do not reuse old admission. Use the staged full_run55.py with a fresh name. Preserve all resource limits. Verification depends on actual simultaneous backing and final audit. Old V54 reader rejects Q32 magic. Recovery covers cooperative process interruption and simulated metadata ENOSPC, not host reboot or power-loss durability. Independent B4 pilot only, not comprehensive qualification. The complete original archive is preserved byte-for-byte in archive/part-00.bin through part-09.bin. See the release packaging notes below.

## GitHub release packaging

![V55 milestone](../../docs/assets/v55-milestone.svg)

The original sealed qualification archive is split into ten binary parts solely to accommodate transfer limits. The release-root SHA256SUMS covers every file except itself; the archived original manifest separately covers 837 files. To reconstruct and verify the original ZIP (including all 665 raw evidence files, all 183 receipts, the original build binaries, exact sizing CSVs and all development checkpoints):

```sh
cd releases/v55
sha256sum -c SHA256SUMS
python3 restore_archive.py /path/to/new/BSE-V55-750B-qualified.zip
unzip /path/to/new/BSE-V55-750B-qualified.zip -d /path/to/new/scratch
cd /path/to/new/scratch/BSE-V55-750B-qualified
sha256sum -c SHA256SUMS
```

Original ZIP SHA-256: `fc4cc92978e00666f75f39456993573f65a4c0ede8a1df4a48cc9b54274fad68`. The `engine/` source mirrors in this GitHub directory are exact text copies, provided for navigation; use the restored archive for sizing and full-run reproduction. The new fresh build and small mixed-tier smoke are separate packaging checks, not a rerun of 750B. No physical payload is distributed.

## Comparison with V54

| Metric | V54 | V55 |
|---|---:|---:|
| Verified B2b bits | 715,003,002,880 | 750,000,275,456 |
| Total backing (bytes) | 32,100,339,712 | 32,388,567,040 |
| Recoverable inversion time (s) | 683.580 | 454.572 |
| Physical commits | 21,309 | 11,177 |
| Cumulative journal payload (bytes) | 64,139,367,273 | 577,303,855 |
| Summed monitored stage time (s) | 1,199.190 | 954.931 |

Different full-capacity runs, not matched benchmarking. Journal payload is submitted logical bytes, not SSD wear or physical writes. B1 remains V34 375,004,332,032; V51 disk-only remains 567,720,017,920. Q32 mode 7 and new magic are incompatible with older readers. Recovery covers cooperative process interruption; no power-loss, arbitrary external writers or general cross-shard atomicity claim.
