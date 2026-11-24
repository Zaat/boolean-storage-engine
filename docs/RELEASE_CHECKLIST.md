# Release checklist (V26 onward)

- [ ] Create a branch from the latest validated release.
- [ ] Document the motivation, resource budget, format changes and compatibility.
- [ ] Preserve original historical artifacts; format new sources using clang-format.
- [ ] Compile and run unit, smoke, boundary, duplicate-update and full readback checks.
- [ ] Benchmark matched workloads, with raw logs, parameters, resource usage and errors retained.
- [ ] Identify changes to persisted file format, crash durability and RAM volatility.
- [ ] Update README, changelog, benchmark records and checksums.
- [ ] Commit and tag the release; publish release notes and source archive only after reviewing the logs.
- [ ] Announce any new all-time capacity record explicitly.
