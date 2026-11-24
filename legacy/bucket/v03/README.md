# Bucket heap V03 — text-recovered historical snapshot

Separate numbering family, not the current native storage release. Source and logs recovered from the older conversation's Library text extraction; a final LF was restored where the reported byte size required it. No original raw-byte checksum is available, so the recovered text is not asserted byte-identical. No new compilation or benchmark run is claimed. Interpret capacity from the archived logs and source, not from the version number.

- `bucket_heap_v3.cpp`: recovered 3871 UTF-8 bytes; reported size 3871.
- `bucket_heap_v3_large_batch.cpp`: recovered 3701 UTF-8 bytes; reported size 3701.
- `bucket_heap_v3_tight.cpp`: recovered 3748 UTF-8 bytes; reported size 3748.
- `bucket_heap_v3_200m.txt`: recovered 4271 UTF-8 bytes; reported size 4271.
- `bucket_heap_v3_large_batch.txt`: recovered 3478 UTF-8 bytes; reported size 3478.
- `bucket_heap_v3_tight.txt`: recovered 2634 UTF-8 bytes; reported size 2634.

To reproduce, inspect the source and original logs for build/argument requirements. Do not run capacity tests on production storage.
