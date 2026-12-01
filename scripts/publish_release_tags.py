#!/usr/bin/env python3
"""Publish only explicitly approved, checksummed release commits from main."""
import hashlib
import http.client
import time
from urllib.parse import urlencode
import os
import tempfile
import zipfile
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


def gh(*args):
    return subprocess.check_output(["gh", *args])


def release_info(repo, version):
    # List includes drafts for the authenticated maintainer. Never treat a
    # failed API request as an absent release.
    pages = json.loads(gh("api", "--paginate", "--slurp",
                          f"repos/{repo}/releases?per_page=100"))
    matches = [r for page in pages for r in page if r["tag_name"] == version]
    if len(matches) > 1:
        raise ValueError(f"{version}: duplicate releases")
    return matches[0] if matches else None


def release_by_id(repo, release_id):
    return json.loads(gh("api", f"repos/{repo}/releases/{release_id}"))


def upload_asset(repo, release_id, path):
    # The documented upload endpoint takes raw bytes; use a fixed HTTPS host,
    # no redirects, and the repository-scoped workflow token.
    if not re.fullmatch(r"[A-Za-z0-9_.-]+/[A-Za-z0-9_.-]+", repo):
        raise ValueError("Invalid repository")
    route = f"/repos/{repo}/releases/{int(release_id)}/assets?" + urlencode({"name": path.name})
    conn = http.client.HTTPSConnection("uploads.github.com", timeout=60)
    try:
        with path.open("rb") as stream:
            conn.request("POST", route, body=stream, headers={
                "Authorization": "Bearer " + os.environ["GH_TOKEN"],
                "Accept": "application/vnd.github+json",
                "Content-Type": "application/octet-stream",
                "Content-Length": str(path.stat().st_size),
                "User-Agent": "BSE-verified-release-publisher",
            })
            response = conn.getresponse()
            raw = response.read()
            if response.status != 201:
                raise ValueError(f"Asset upload failed: HTTP {response.status}")
            result = json.loads(raw)
            if result["name"] != path.name or result["size"] != path.stat().st_size:
                raise ValueError("Asset upload response mismatch")
    finally:
        conn.close()


def wait_for_assets(repo, release, files):
    for delay in (0, 1, 2, 4, 8):
        if delay:
            time.sleep(delay)
        if not verify_remote_assets(repo, release, files, allow_missing=True):
            return
    raise ValueError("Missing remote release assets after bounded readback retries")


def file_digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def release_assets(version, sha, dest):
    prefix = f"releases/{version}/"
    archive = dest / f"boolean-storage-engine-{version}.zip"
    # Archive the immutable tagged commit, not the current checkout.
    git("archive", "--format=zip", f"--output={archive}", sha, prefix)
    expected = set(git("ls-tree", "-r", "--name-only", sha, "--", prefix).decode().splitlines())
    with zipfile.ZipFile(archive) as z:
        names = [i.filename for i in z.infolist() if not i.is_dir()]
        if len(names) != len(set(names)) or set(names) != expected:
            raise ValueError(f"{version}: ZIP coverage differs from tagged tree")
        for name in names:
            if z.read(name) != git("show", f"{sha}:{name}"):
                raise ValueError(f"{version}: ZIP byte mismatch: {name}")
    manifest = dest / f"{version}-SHA256SUMS.txt"
    manifest.write_bytes(git("show", f"{sha}:{prefix}SHA256SUMS"))
    checks = dest / f"{version}-asset-SHA256SUMS.txt"
    checks.write_text("".join(f"{file_digest(p)}  {p.name}\n" for p in (archive, manifest)), encoding="ascii")
    return (archive, manifest, checks)


def verify_remote_assets(repo, release, files, *, allow_missing=False):
    assets = json.loads(gh("api", f"repos/{repo}/releases/{release['id']}/assets?per_page=100"))
    by_name = {a["name"]: a for a in assets}
    if len(by_name) != len(assets) or set(by_name) - {p.name for p in files}:
        raise ValueError("Unexpected or duplicate remote release assets")
    missing = []
    for path in files:
        asset = by_name.get(path.name)
        if asset is None:
            missing.append(path)
            continue
        expected = file_digest(path)
        if asset["state"] != "uploaded" or asset["size"] != path.stat().st_size:
            raise ValueError(f"Asset state/size mismatch: {path.name}")
        actual = asset.get("digest")
        if actual is None:
            # Older API responses omit digest. Verify actual downloaded bytes.
            raw = gh("api", "-H", "Accept: application/octet-stream",
                     f"repos/{repo}/releases/assets/{asset['id']}")
            actual = "sha256:" + hashlib.sha256(raw).hexdigest()
        if actual != "sha256:" + expected:
            raise ValueError(f"Asset digest mismatch: {path.name}")
    if missing and not allow_missing:
        raise ValueError("Missing remote release assets")
    return missing


def publish_release(repo, version, sha, evidence, count, latest):
    if remote_target(version) != sha:
        raise ValueError(f"{version}: tag changed before publication")
    marker = f"<!-- bse-verified-release:{version}:{sha} -->"
    existing = release_info(repo, version)
    if existing is not None and marker not in (existing.get("body") or ""):
        raise ValueError(f"{version}: existing unmanaged release; refusing to modify")
    # Already published releases are immutable from this publisher's perspective.
    if existing is not None and not existing["draft"]:
        print(f"{version}: formal release already published: {existing['html_url']}")
        return
    readme = git("show", f"{sha}:releases/{version}/README.md").decode("utf-8")
    title = readme.splitlines()[0].removeprefix("# ").strip()
    if not title:
        raise ValueError(f"{version}: missing release title")
    base = f"https://github.com/{repo}/tree/{version}/releases/{version}"
    body = (f"{marker}\n\n## Verified release\n\n{evidence}\n\n"
            f"**Tagged commit:** `{sha}`\n\n"
            f"**Archive verification:** {count} SHA-256 manifest entries checked against the tagged commit. "
            "Historical manifests cover the original/ subtree; later manifests cover the release root. "
            "The downloadable ZIP contains the full tagged release directory.\n\n"
            f"## Documentation and downloads\n\n"
            f"- [Release documentation and benchmark results]({base}/README.md)\n"
            f"- [Archived source and evidence]({base})\n"
            "- Release ZIP, original checksum manifest, and checksums for the downloadable assets are attached.\n\n"
            "Historical publication of archived evidence is not a new runtime or capacity claim. "
            "See the linked documentation for workload, storage-tier and durability limitations.\n")
    with tempfile.TemporaryDirectory(prefix="bse-release-") as tmp:
        dest = Path(tmp)
        files = release_assets(version, sha, dest)
        if existing is None:
            existing = json.loads(gh("api", "--method", "POST", f"repos/{repo}/releases",
                                     "-f", f"tag_name={version}", "-f", f"target_commitish={sha}",
                                     "-f", f"name={title}", "-f", f"body={body}",
                                     "-F", "draft=true", "-f", "make_latest=false"))
        if existing is None or not existing["draft"] or existing["tag_name"] != version or marker not in (existing.get("body") or ""):
            raise ValueError(f"{version}: draft identity mismatch")
        for path in verify_remote_assets(repo, existing, files, allow_missing=True):
            upload_asset(repo, existing["id"], path)
        wait_for_assets(repo, existing, files)
        if remote_target(version) != sha:
            raise ValueError(f"{version}: tag changed during publication")
        published = json.loads(gh("api", "--method", "PATCH",
                                  f"repos/{repo}/releases/{existing['id']}",
                                  "-F", "draft=false",
                                  "-f", "make_latest=" + ("true" if latest else "false")))
        if published.get("id") != existing["id"]:
            raise ValueError("Release publication identity changed")
        if published is None or published["draft"] or published["tag_name"] != version or marker not in (published.get("body") or ""):
            raise ValueError(f"{version}: publication readback failed")
        wait_for_assets(repo, published, files)
        print(f"{version}: published {published['html_url']} with {len(files)} verified assets")

def main():
    entries = json.loads(QUEUE.read_text())["entries"]
    repo = os.environ["GITHUB_REPOSITORY"]
    if not os.environ.get("GH_TOKEN"):
        raise ValueError("GH_TOKEN is required")
    approved = [e for e in entries if e.get("approved_for_tag") is True and e.get("runtime_verified") is True]
    latest = max((int(e["version"][1:]) for e in approved), default=0)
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
            publish_release(repo, version, sha, entry["verification"], count, int(version[1:]) == latest)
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
        publish_release(repo, version, sha, entry["verification"], count, int(version[1:]) == latest)


if __name__ == "__main__":
    main()
