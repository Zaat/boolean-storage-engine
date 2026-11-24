# Bucket heap V06 — text-recovered historical snapshot

Separate numbering family, not the current native storage release. Source and logs recovered from the older conversation's Library text extraction; a final LF was restored where the reported byte size required it. No original raw-byte checksum is available, so the recovered text is not asserted byte-identical. No new compilation or benchmark run is claimed. Interpret capacity from the archived logs and source, not from the version number.

- `bucket_heap_v6.cpp`: recovered 5184 UTF-8 bytes; reported size 5184.
- `bucket_heap_v6_results.txt`: recovered 5376 UTF-8 bytes; reported size 5376.

To reproduce, inspect the source and original logs for build/argument requirements. Do not run capacity tests on production storage.
