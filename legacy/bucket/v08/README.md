# Bucket heap V08 — text-recovered historical snapshot

Separate numbering family, not the current native storage release. Source and logs recovered from the older conversation's Library text extraction; a final LF was restored where the reported byte size required it. No original raw-byte checksum is available, so the recovered text is not asserted byte-identical. No new compilation or benchmark run is claimed. Interpret capacity from the archived logs and source, not from the version number.

- `bucket_heap_v8.cpp`: recovered 3821 UTF-8 bytes; reported size 3821.
- `bucket_heap_v8_retry.cpp`: recovered 3839 UTF-8 bytes; reported size 3839.
- `bucket_heap_v8_results.txt`: recovered 5765 UTF-8 bytes; reported size 5765.
- `bucket_heap_v8_retry_results.txt`: recovered 3852 UTF-8 bytes; reported size 3852.

To reproduce, inspect the source and original logs for build/argument requirements. Do not run capacity tests on production storage.
