# Release note template

Use this structure for future numbered releases. Keep the summary short; preserve the detailed evidence in the release directory.

## Vxx — Descriptive release title

**One-sentence result and decision.** Indicate whether changes are defaults, experimental, or reverted.

| Metric | Previous | New | Change / evidence |
|---|---:|---:|---|
| Verified capacity | — | — | Record only after full inversion and readback |
| Bulk logical throughput | — | — | Matched trial count and units |
| Random updates | — | — | Access mode, latency and submitted I/O |

### What changed

Explain design choices, relevant code paths, compatibility, ownership and failure behavior. Link to the architecture and code guide rather than duplicating them.

### Validation and trade-offs

State workload, resource limits, comparisons, errors, interrupted tests, and which options remain experimental. Distinguish local runtime tests from compile-only CI.

<details>
<summary><strong>Reproduction commands and detailed results</strong></summary>

Include exact commands, configuration, raw log links, environment and checksum manifest. Use fresh disposable paths. Preserve unsuccessful results as well as successful ones.

</details>

### Next investigation

Specify the next concrete target and its success criterion. Include separate B1/B2b records, exact gaps, expected vs actual benefit, decision and blockers. Update the progress ledger, roadmap and capacity graphic after the full record gate passes; verify GitHub source and documentation readback.
