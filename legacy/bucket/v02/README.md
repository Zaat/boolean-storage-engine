# Bucket heap V02 — text-recovered historical snapshot

Separate numbering family, not the current native storage release. Source and logs recovered from the older conversation's Library text extraction; a final LF was restored where the reported byte size required it. No original raw-byte checksum is available, so the recovered text is not asserted byte-identical. No new compilation or benchmark run is claimed. Interpret capacity from the archived logs and source, not from the version number.

- `bucket_heap_v2.cpp`: recovered 3981 UTF-8 bytes; reported size 3981.
- `bucket_heap_v2_100m.txt`: recovered 1833 UTF-8 bytes; reported size 1833.
- `bucket_heap_v2_1b.txt`: recovered 776 UTF-8 bytes; reported size 776.
- `bucket_heap_v2_200m_comparison.txt`: recovered 1846 UTF-8 bytes; reported size 1846.

To reproduce, inspect the source and original logs for build/argument requirements. Do not run capacity tests on production storage.
