# V39 — sparse low-class exceptions

Sandbox-only standalone codec research. Newt and all personal computers are excluded from development, tests and benchmarking. A necessary fallback on Newt requires explicit prior user approval with purpose, resources, duration and cleanup disclosed. GitHub connector preferred. This branch starts from V37, not the separate unauthorized portable run.

Mode 4 retains the mode-3 packed representation plus a sorted list of up to 128 exceptional word positions. The missing low class is explicitly encoded. Physical inversion complements payload, tags and signs and the stored missing-class value; positions stay invariant. Original unmodified mode-3 blocks remain byte-identical. No lazy inversion or generator-backed reads.

4096 blocks, 17,179,869,184 logical bits processed sequentially, 4,000 point flips; not simultaneous capacity.

- Initial aligned payload: 1,635,856,192 bytes.
- Existing codec live payload after mutation: 1,637,770,008 bytes.
- Experimental live payload: 1,635,865,624 bytes.
- Live growth reduced from 1,913,816 to 9,432 bytes (99.507%).
- 466 blocks use mode 4; zero verification errors.
- All words checked after mutation, physical inversion and restoration.
- 32 forced exception cases, all four missing classes, 1–128 exceptions, last word and truncated list rejection passed.
- Modeled append-on-growth allocation remains 350,251,432 bytes versus 356,549,736 bytes; not actual disk traffic.

Exact standalone source, logs and SHA256 manifest in conversation artifact v39-exception-codec.zip. No integrated allocator or persistent index validation yet. No new capacity claim. Next: bounded in-place expansion and actual allocation validation. 376B target remains open. Sandbox only; no personal-device activity or service shutdowns.
