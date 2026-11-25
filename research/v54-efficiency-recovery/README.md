# V54 research checkpoint — compact index, Golomb-11, redo

Status: research only; V53 remains the verified release. No new capacity claim, no full-size run, no personal-device use. Current sandbox preflight: 4,294,967,296 B cgroup limit, 502,104,064 B current charge, ~30 GiB available overlay. No full-size feasibility preflight. Preserve prior B1 and B2b workloads and physical inversion semantics.

## Decision
Evaluate bounded codec/index prototypes before any new on-disk format. Favor real savings, exact round trips, no more than 5% integrated whole-protocol regression, no material peak-memory increase. Recovery must be idempotent after a process interruption; no SQLite, no crash-atomicity claim without tests. Full target only after actual integrated allocation and guarded placement.

## Matched microblock probe (sequential, no store capacity claim)
Frozen B2b generator from V53; 128 original 512 KiB groups per seed, 4 KiB microblocks; two seeds (0, d1b54a32d192ed03). Scalar reference Rice3 and Golomb-11 with explicit pair selectors. Every block decoded, physically complemented, compared against complement, complemented again and byte-compared. 32,768 total blocks, 1,073,741,824 logical bits examined. No generator used to decode. The reference is a scalar reimplementation, not a performance comparison with optimized V53. Candidate code is separate, not wired into the store. Extent prototype: 32-bit shard-relative offset, 13-bit length, 10-bit aligned capacity/8, 3-bit mode, 6 reserved bits. 20,560 pack/unpack cases and six rejection tests passed; existing modes 0–4 only; integrated Golomb mode/format version remains to be decided. Shard end <= 2^32, explicit overflow checks.

| Metric | Rice3 / E16 | Golomb11 / E8 |
|---|---:|---:|
| Padded payload | 50,454,864 | 49,991,696 |
| Index | 524,288 | 262,144 |
| Combined bytes | 50,979,152 | 50,253,840 |
| Encoding seconds, sum | 1.794961 | 1.774603 |
| Decode/invert/check seconds, sum | 2.433678 | 2.858071 |

1.4228% combined saving; simple projection ~710.1B at V53 backing budget. Excludes per-file headers, pools and placement. Not a capacity record. Check phase ~17.4% slower than scalar comparator; do not promote yet. Small ASan/UBSan run (four groups per seed) passed.

Raw probe output:
```
index: 20560 round trips, 6 rejection checks PASS
seed=0000000000000000 blocks=16384 bits=536870912 rice_len=25169257 golomb_len=24938867 rice_padded=25228224 golomb_padded=24996128 base16=25490368 candidate8=25127200 rice_encode_s=0.898650 golomb_encode_s=0.890406 rice_check_s=1.220390 golomb_check_s=1.435640 PASS
seed=d1b54a32d192ed03 blocks=16384 bits=536870912 rice_len=25168153 golomb_len=24938194 rice_padded=25226640 golomb_padded=24995568 base16=25488784 candidate8=25126640 rice_encode_s=0.896311 golomb_encode_s=0.884197 rice_check_s=1.213288 golomb_check_s=1.422431 PASS
```

## Bounded redo prototype
Single owner, one 4 KiB page, 4,160 B checksummed after-image record. Publish journal with atomic replacement, file and directory sync; apply page, sync data; publish epoch; unlink journal and sync directory. Kill child at 13 transaction points and 9 recovery points on each of overlay and tmpfs; repeated recovery must produce exact expected bytes and epoch. Five malformed journal rejection tests per tier. All 44 process-death cases and 10 rejection cases passed. First subprocess-based attempt timed out without summary and is excluded; final test uses fork with freshly opened handles, emitted Python multithreaded-fork warning. Not power-loss testing, not multi-shard atomicity, not engine-integrated or long-lived durability. Temporary disposable files cleaned by harness. No new payload retained.

```
/mnt/data: 13 transaction interruptions, 9 repeated recovery interruptions, 5 rejection cases PASS; journal 4160 bytes
/dev/shm: 13 transaction interruptions, 9 repeated recovery interruptions, 5 rejection cases PASS; journal 4160 bytes
```

## Evidence integrity
Exact source, logs and SHA256SUMS retained in the conversation archive; this GitHub checkpoint records measurements and hash identifiers only. Source transfer pending; do not treat this note as independently reproducible until source is in repository.

```
e35bbdd7797d9ce3c5e52655766a3fe484c3ccea13ef876b9fb7a9b9e123113a  probe.c
15309307e80da1c86b3e8079e64f6b94959fc33d9ed4e45aff81519d3447ec02  probe.log
00913989fe1c509822de6834c0d877658b343dcbc255f546241dd72ed429de25  recovery.py
513bbe26c0ad50929d6c3c0660b641f96cf7ce53a21313450320969da4109f4c  recovery.log
28eaaf2b110018a9dc7e46f148f92fa45dd88ab9310bc30b035ef808d78338ee  sanitizer.log
```

## Next
1. Recover exact V53 source into sandbox; verify checksums, baseline optimized PAIR3.
2. Implement E8 as separately versioned on-disk format; validate cross-format rejection, bounds and large offset arithmetic; include full pool/index/metadata accounting.
3. Optimize Golomb11 reader/writer; compare full matched 4.83B trials on frozen seeds, all profiles and sanitizer cases; preserve existing fast paths.
4. Integrate bounded after-image transactions with actual extents, replacement pool and persistent manifest; test independent exec/reopen, interruption across real stages, journal corruption, stale epoch, capacity guards. RAM is volatile.
5. Establish reusable global API and sustained updates; full-scale 710B feasibility only if actual size, peak, time and hard reserves pass. No V54 release until meaningful integrated result. B1 and B4 remain separate tracks.
