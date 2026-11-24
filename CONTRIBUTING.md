# Development workflow

1. Preserve the preceding tagged release. Work on a new branch.
2. Format C/C++ with clang-format using the repository configuration; keep formatting changes separate from functional edits.
3. Add codec round-trip and corruption/boundary tests. Run `make test` and `make smoke` on compatible hardware.
4. Run matched benchmarks and retain raw logs, failed runs and hardware/resource details.
5. Update CHANGELOG, release notes and manifest. Tag only after verification. No benchmark backing files or executables in Git.
6. Keep repository private until licensing, security and provenance are reviewed.
