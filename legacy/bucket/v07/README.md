# Bucket heap V07 — text-recovered historical snapshot

Separate numbering family, not the current native storage release. Source and logs recovered from the older conversation's Library text extraction; a final LF was restored where the reported byte size required it. No original raw-byte checksum is available, so the recovered text is not asserted byte-identical. No new compilation or benchmark run is claimed. Interpret capacity from the archived logs and source, not from the version number.

- `bucket_heap_v7.cpp`: recovered 3523 UTF-8 bytes; reported size 3523.
- `bucket_heap_v7_results.txt`: recovered 4507 UTF-8 bytes; reported size 4507.

To reproduce, inspect the source and original logs for build/argument requirements. Do not run capacity tests on production storage.
