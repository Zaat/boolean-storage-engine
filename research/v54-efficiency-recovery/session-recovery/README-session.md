# V54 session and atomic pool recovery — research checkpoint

V53 remains the official 700,004,171,776 B2b record; B1 unchanged. No capacity run or new release. Linux sandbox only. Native C worker `session54.c` includes the existing engine for codecs and extent validation, but runtime reads use only inherited read-only base fd, index and stored bytes. No generator, profile or seed used by the session API. Python `session54.py` keeps the worker and index open, caches one decoded block, holds a cooperating exclusive lock, and supplies authoritative full replacement words from a validated V40 pool. Base payload is never changed by the session. V53 and V54 formats supported. All mutations here use the pool, including otherwise directly writable RAW words. Up to 4096 flips per batch, 16000 distinct replacement words per shard (existing engine limit). Existing entries can still be updated at cap. No compaction or write amplification performance claim.

## Transaction semantics

Prepare complete new pool after-image in memory; validate bounds; bind journal to base device/inode/size/bit count/mtime/ctime and old/new SHA-256 of the pool. Publish journal by atomic rename after file sync, then sync directory; atomically replace pool with full after-image and sync directory; unlink journal and sync directory. Recovery accepts only old or new pool digest, rejects malformed journal, base mismatch or stale pool. If new image already published, sync directory before retirement. Reopening recovers before exposing data. Python guard samples 1 GiB free backing and 512 MiB cgroup headroom plus temporary record allowance before new writes or redo publication. Max pool 256032 bytes; max journal 256184 bytes; at most roughly 512 KB extra temporary space beyond previous pool, plus filesystem rounding/metadata and process workspace. A sampled guard is not a hard resource guarantee. Pre-publication temp files may remain after interruption; scratch names reused by future writes. Trusted private directories, cooperative exclusive ownership; no external/legacy writers, hardlink aliases or concurrently modified base. If session write errors occur after redo publication it is poisoned and must be reopened. Process death only tested, not actual power failure. RAM remains volatile; no multi-shard atomicity or crash-safe physical inversion yet. Session API not a general recovery solution for old native writes.

## Verified tests

- 10 transaction interruption points and 6 repeated recovery interruption points per tier (overlay and tmpfs): 32/32. Each recovery/reopen repeated, expected pool-visible bits checked, base SHA-256 unchanged. 5 corruption/stale cases per tier plus same-inode base modification with pending redo: 11/11 rejected without pool publication. First combined run hit outer timeout after disk group; discarded incomplete RAM scratch files, reran both tiers after hardening.
- 12 real-store cases (modes 4 and 5, six frozen profiles), 8,388,608 simultaneously stored bits each, 1011 flip requests twice per case, endpoint/duplicate/boundary queries, 100 extra controls, reopen, cooperating lock rejection, 5 invalid batches each; native full scan after double flip against frozen corpus, unchanged base SHA. All passed. Repeated same 12 cases under native worker ASan/UBSan, all passed. Python not sanitizer-instrumented. Existing native mutation pools: 3 format modes (3/4/5), each 3931 preexisting records, double flip and native scan passed. Capacity test reaches 16000 pool records, overflow rejected without changing pool, existing-word update passes. No new memory.max/OOM events in observed cgroup counters (all zero after tests). No retained scratch data. Not exhaustive adversarial audit.
- Reusable session vs reopening same API per query: two frozen B2b seeds, 384 groups each (1,610,612,736 bits simultaneously per trial), compact index mode 4, 128 fixed random reads. Order reversed by seed; matching values. Seed 0 reopen 0.356540 s, reuse 0.006202 s; seed 1 reopen 0.328779 s, reuse 0.023936 s. Ratio of means ~22.74x. Includes process startup, pool load and index validation; warm/unspecified filesystem cache; no cold-disk latency claim or comparison against optimized batch API. No significant statistical claim. No throughput benchmark of sustained mutation yet.

## Build/reproduce

From a disposable working directory copy `releases/v53/src/*.h`, `research/v54-efficiency-recovery/v54-next/integrated/staged54.c` and `research/v54-efficiency-recovery/decoder-iteration2/golomb11.h`. These exact dependencies were compared byte-for-byte against prior release transfer bundles and optimized checkpoint ZIP. Copy this checkpoint's C/Python source. Use Linux GCC, OpenMP and libzstd. Build:

```
gcc -O3 -march=native -DBLOCK_SHIFT=12 -fopenmp staged54.c -lzstd -o /tmp/staged54
gcc -O3 -march=native -DBLOCK_SHIFT=12 -fopenmp session54.c -lzstd -o /tmp/session54
gcc -O1 -g -DBLOCK_SHIFT=12 -fopenmp -fsanitize=address,undefined -fno-omit-frame-pointer -no-pie session54.c -lzstd -o /tmp/session54-san
python test_session54.py faults-disk
python test_session54.py faults-ram
python test_session54.py profiles
python test_session54.py capacity
python compat54.py
python bench_session54.py
WORKER=/tmp/session54-san python test_session54.py profiles
```

Use separate disposable test directory, do not overwrite previous evidence logs. Tests assume /mnt/data and /dev/shm with sufficient reserves; subprocess batches may exceed tool deadline, run separately. Environment override ENGINE and WORKER supported. No personal devices used.

## Decision and next

Keep as experimental engine extension. Next: multi-shard reusable handles with global address routing and constrained index/cache budget (avoid holding all E16 indexes at once); sustained updates and bounded pool compaction; journaled physical inversion (base extents/index/pool) with fail-closed recovery and durable progress cursor; independent process-death tests across shard boundaries. Full 710B attempt pending performance, exact tier placement and reserve gates. No release tag.
