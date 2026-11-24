# Architecture

- Logical 64-bit addresses map to independently encoded blocks. Current releases use packed physical extents and compact indexes, with raw fallback for incompressible data.
- RAM-exclusive and disk-backed regions share an address space; RAM-exclusive data are volatile. Cached disk pages are not extra capacity.
- Grouped point updates modify encoded data directly when possible; representation-changing updates decode, re-encode and relocate.
- Bulk V25 operation sorts live physical extents, coalesces adjacent extents and modifies encoded values directly, then synchronizes. Exclusive access is required.
- V26 optionally uses disjoint aligned direct AIO windows, draining before exact buffered boundary writes, or persistent buffered workers with byte-budgeted sync waves. No disk-format change; V25 scheduler remains default.
- V27 RAM-only arenas use compact offset indexes, reusable holes and in-place compaction; no per-page pointers. Virtual reservation is not physical backing.
- V25 samples memory limits to size windows. Continuous resource adjustment, crash recovery and automatic hot/cold migration are not complete.

See the historical release notes for implementation-specific limits; experimental formats are not promised compatible.

- V28 samples compressed size and resource headroom for automatic initial tier sizing, with conservative reserves and phase-boundary queue selection. It is not continuous migration or a hard guarantee.

- V29 adds bounded verification windows and optional aligned direct-AIO point-update reads or sparse clean-close index sync. Reopening validates the full extent layout. No change to physical format or crash guarantees.

- V30 streams the original disk index in bounded batches, optionally uses compact 32-bit page ordering, and recalculates RAM capacity after the disk index is opened. Cache advice and allocator trim at the verification phase boundary preserve bulk workspace. Disk format and codec unchanged.

- V31 supports 16 KiB (default) and optional 32 KiB block geometry with distinct disk magic. The compressed-word format is unchanged; incompatible geometry is rejected on open. Bounded mapped physical inversion is opt-in and syncs before unmapping.
