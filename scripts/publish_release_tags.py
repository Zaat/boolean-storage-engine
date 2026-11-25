#!/usr/bin/env python3
"""Publish only explicitly approved, checksummed release commits from main."""
import hashlib
import json
from pathlib import Path, PurePosixPath
import re
import subprocess

QUEUE = Path("docs/RELEASE_TAG_QUEUE.json")


def git(*args):
    return subprocess.check_output(["git", *args])


def verify_archive(version, sha):
    subprocess.run(["git", "merge-base", "--is-ancestor", sha, "HEAD"], check=True)
    prefix = f"releases/{version}/"
    git("show", f"{sha}:{prefix}README.md")
    manifest = git("show", f"{sha}:{prefix}SHA256SUMS").decode("ascii")
    lines = manifest.splitlines()
    # Historical releases cover original/ only; V53-style releases cover
    # every file under the release root except SHA256SUMS itself.
    root_layout = bool(lines) and all(
        re.fullmatch(r"[0-9a-f]{64}  \./[A-Za-z0-9._/-]+", line)
        for line in lines
    )
    pattern = (
        r"([0-9a-f]{64})  \./([A-Za-z0-9._/-]+)"
        if root_layout else
        r"([0-9a-f]{64})  (original/[A-Za-z0-9._/-]+)"
    )
    paths = set()
    for line in lines:
        match = re.fullmatch(pattern, line)
        if not match:
            raise ValueError(f"{version}: invalid checksum entry")
        digest, path = match.groups()
        if (any(part in ("", ".", "..") for part in path.split("/"))
                or PurePosixPath(path).is_absolute() or path in paths
                or path == "SHA256SUMS"):
            raise ValueError(f"{version}: unsafe or duplicate path {path}")
        paths.add(path)
        data = git("show", f"{sha}:{prefix}{path}")
        if hashlib.sha256(data).hexdigest() != digest:
            raise ValueError(f"{version}: checksum mismatch: {path}")
    scope = prefix if root_layout else prefix + "original/"
    actual = set(git("ls-tree", "-r", "--name-only", sha, "--", scope).decode().splitlines())
    if root_layout:
        actual.remove(prefix + "SHA256SUMS")
    if not paths or actual != {prefix + path for path in paths}:
        raise ValueError(f"{version}: archive is empty or manifest coverage differs")
    return len(paths)


def remote_target(version):
    ref = f"refs/tags/{version}"
    rows = git("ls-remote", "origin", ref, ref + "^{}").decode().splitlines()
    refs = {name: sha for sha, name in (line.split("\t") for line in rows)}
    return refs.get(ref + "^{}", refs.get(ref))


def main():
    entries = json.loads(QUEUE.read_text())["entries"]
    seen = set()
    for entry in entries:
        version, sha = entry["version"], entry["commit"]
        if not re.fullmatch(r"v[0-9]{2,}", version) or not re.fullmatch(r"[0-9a-f]{40}", sha):
            raise ValueError("Invalid version or commit")
        if version in seen:
            raise ValueError(f"Duplicate queue entry {version}")
        seen.add(version)
        if entry.get("approved_for_tag") is not True or entry.get("runtime_verified") is not True:
            print(f"{version}: awaiting approval or runtime verification")
            continue
        if not isinstance(entry.get("verification"), str) or not entry["verification"].strip():
            raise ValueError(f"{version}: missing verification evidence")
        count = verify_archive(version, sha)
        target = remote_target(version)
        if target is not None:
            if target != sha:
                raise ValueError(f"{version}: remote tag points to a different commit; refusing to move it")
            print(f"{version}: already published at {sha}; {count} checksums verified")
            continue
        ref = f"refs/tags/{version}"
        try:
            local = git("rev-parse", "--verify", ref + "^{commit}").decode().strip()
        except subprocess.CalledProcessError:
            local = None
        if local is not None and local != sha:
            raise ValueError(f"{version}: conflicting local tag")
        if local is None:
            git("-c", "user.name=github-actions[bot]", "-c",
                "user.email=41898282+github-actions[bot]@users.noreply.github.com",
                "tag", "-a", version, sha, "-m", f"{version}: verified release")
        git("push", "origin", f"{ref}:{ref}")
        if remote_target(version) != sha:
            raise ValueError(f"{version}: remote readback failed")
        print(f"{version}: published at {sha}; {count} checksums verified")


if __name__ == "__main__":
    main()
