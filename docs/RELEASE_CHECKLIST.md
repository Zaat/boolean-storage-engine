# Release checklist

Use this checklist before approving a release or new capacity record.

## Engineering

- [ ] Branch from the current validated history; preserve earlier tags and exact raw evidence.
- [ ] State the motivation, resource budget, format compatibility and expected trade-offs.
- [ ] Write readable code; use the repository ClangFormat profile and comments for invariants, ownership, safety and error paths.
- [ ] Keep presentation-only changes separate from functional changes where practical; validate token equivalence and run the full regression suite after formatting.
- [ ] Run codec, boundary, repeated-update, format-rejection and full readback checks on compatible hardware.
- [ ] Benchmark matched workloads; archive exact source, commands, resource data, raw logs and failures.
- [ ] Record disk format, RAM volatility and crash durability limitations.

## Documentation

- [ ] Lead with a concise result, status and decision; use tables/diagrams where they improve understanding.
- [ ] Include reproducible commands, metrics, assumptions, caveats and evidence links; move long details into sections or expandable blocks, never silently remove them.
- [ ] Update README, changelog, benchmarks, architecture, usage, archive status, progress scorecard, roadmap, code guide and SHA-256 manifest. Update both record-track visualizations only after verification; verify Git tree readback and disclose missing artifacts.
- [ ] Follow [code and documentation conventions](CODE_GUIDE.md).

## Publish and clean up

- [ ] Review local runtime evidence and CI separately; do not call compile-only CI a runtime pass.
- [ ] Publish the experimental release branch and verify its tree. Merge stable code or queue tags and formal GitHub Releases only after separate review; do not change historical tags. Verify release publisher success, asset digests, and latest release.
- [ ] Remove task-owned temporary artifacts, preferably to Trash; preserve required evidence. Never automatically empty Trash or remove unrelated files.
- [ ] Announce an all-time record only after all applicable verification gates pass.
