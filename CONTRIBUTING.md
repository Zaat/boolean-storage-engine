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
