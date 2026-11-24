# V37 — 376 billion capacity preflight

Target: 376,000,000,000 bits (376,002,576,384 rounded to 512 KiB blocks). V34 remains the physical verification record: 375,004,332,032. No new capacity claim.

The SIMD planner counts the unchanged workload's literal/uniform categories and predicts padded mode-3 extents. 256 sampled blocks were actually encoded and their padded sizes matched the predictor. The 89,646-block target predicts 35,803,180,976 payload bytes and 717,168 index bytes. Split example: 80,100 disk blocks require 31,990,465,656 bytes; the remaining 9,546 RAM blocks require 3,812,715,320 bytes. This split is not feasible under the current RAM limit.

At native baseline, disk availability 32,029,577,216 bytes; cgroup limit 4,294,967,296, current 508,243,968. Combined room before overhead is about 12.4 MB beyond payload + index. The guarded Python preflight (which includes Python's own memory) reserved 64 MiB disk, 64 MiB RAM, and 16 MiB workspace and measured a shortfall of 218,399,008 bytes. 256 MiB additional usable backing is a reasonable first target, not a guarantee; actual allocation split, mutation growth and resource margins must be checked. The 400B prediction is 38,088,541,104 bytes of payload and 762,944 index bytes.

No full-scale backing allocated, no processes killed, no personal-machine changes. The source, exact output, and checksum manifest are preserved in the conversation artifact v37-capacity-preflight.zip. Next: find legitimate additional physical resources and rerun the guarded full native benchmark with 4,000 physical point mutations, pre/post full scans, physical inversion and persistent index reopen, zero errors. No generator-only or virtual-reservation counts. The combined preflight is necessary, not sufficient.
