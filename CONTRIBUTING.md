# Development workflow

1. Preserve the preceding tagged release. Work on a new branch.
2. Format C/C++ with clang-format using the repository configuration; keep formatting changes separate from functional edits.
3. Add codec round-trip and corruption/boundary tests. Run `make test` and `make smoke` on compatible hardware.
4. Run matched benchmarks and retain raw logs, failed runs and hardware/resource details.
5. Update CHANGELOG, release notes and manifest. Tag only after verification. No benchmark backing files or executables in Git.
6. Keep repository private until licensing, security and provenance are reviewed.

## Workspace hygiene

- Prefer the connected GitHub integration for repository-only operations; use a remote computer only for tasks that require it (such as local execution or native Git transfers).
- Create transfer chunks, patches, benchmark backing files and other disposable artifacts in a dedicated task-specific temporary directory, not Downloads or Desktop. Track the exact files created and arrange cleanup on success and failure.
- Preserve source, documentation, raw benchmark logs and checksums in the repository before removing their temporary copies. Verify the remote commit or tag and a clean working tree before cleaning up transfer files.
- Delete only task-owned temporary files and directories; never sweep unrelated user files. If a failure requires retaining a temporary artifact, report its exact location and purpose. Include cleanup verification in the end-of-task checklist.

- Prefer moving task-owned files to the operating system Trash (or Recycle Bin) when available. Permanent deletion is acceptable when the available tools do not support Trash. Never automatically empty the Trash.

## Cloud-first publication

Newt is optional. Commit, review, merge, and preserve every verified release directly on GitHub, even when all personal computers are offline. After merging and reviewing runtime evidence, append a record to `docs/RELEASE_TAG_QUEUE.json` with the exact merged commit SHA, version, explicit approval, runtime-verification flag, and evidence summary. The GitHub Actions release-tag publisher verifies archive SHA-256 coverage and publishes missing annotated tags, without force-pushing or moving existing tags. A successful compile-only CI run is not runtime verification.

If the publisher cannot run or fails, keep the queue entry and the merged release intact; continue developing from main. Retry the cloud workflow or publish pending tags from an authorized machine when available. Verify the actual remote tag target before calling a release tagged. Never queue an unverified release as approved. Historical tags remain unchanged.

## Readability and presentation

Follow the [code and documentation guide](docs/CODE_GUIDE.md), [release note template](docs/RELEASE_TEMPLATE.md) and [release checklist](docs/RELEASE_CHECKLIST.md). Keep maintained code consistently formatted and explain non-obvious invariants and failure paths. Lead documentation with verified outcomes, concise tables and diagrams; preserve detailed evidence and limitations in linked sections. Use ClangFormat 17 when practical; `make format` and `make format-check` use the configurable `CLANG_FORMAT` executable. Do not rewrite historical original source or raw logs. Formatting-only edits should preserve tokens and pass runtime regression tests.
