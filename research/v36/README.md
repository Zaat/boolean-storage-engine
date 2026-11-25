# V36 — Partial direct read probe (experimental)

Standalone test of the V34-compatible codec, not a native engine integration or new capacity record. Uses aligned direct I/O to read a compressed tag prefix, then locates the actual sign/literal byte, reading its sector only if necessary. No change to the disk format and no persistent extra metadata. Correctly handles the 1–3 separately stored literal tails.

128 logical 512 KiB blocks (536,870,912 bits) plus seven controls. Last benchmark block excluded from timing because it was modified in controls. Four counterbalanced matched pairs, 2,000 identical queries per method each. Both methods use the same point locator. 15,360 control addresses per method, across all four codec modes, before/after physical point mutation and physical inversion, including mode-3 literal counts 49,153–49,155. Zero mismatches.

| Metric | Full extent | Partial extent |
|---|---:|---:|
| Mean seconds | 0.62961275 | 0.456329 |
| Queries/s | 3176.56 | 4382.80 |
| Submitted bytes/trial | 806928384 | 32292864 |
| Requests/trial | 2000 | 3938 |

1.3797x throughput, 27.52% lower time and 95.998% fewer submitted bytes. Serial O_DIRECT on Linux AMD EPYC 9V74, compiler -O3 -march=native. This does NOT compare against the production-like grouped AIO path; submitted bytes are not physical SSD traffic. Initial longer run interrupted by runtime limit, tail-location edge case fixed before final validation. Exact standalone code, dependencies, raw logs and checksum manifest preserved in conversation artifact v36-partial-read-probe.zip. No change to main.

Next: two-phase batched AIO; evaluate volatile rank checkpoints (144 bytes/block or ~12.9 MB at 375B, before overhead); integrate and validate native engine including persistent index reopen and unpadded EOF handling. V34 capacity record remains 375,004,332,032 bits.
