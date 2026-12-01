import hashlib
import json
import os
from pathlib import Path
import subprocess
import tempfile
import unittest
from unittest.mock import patch
import zipfile

import publish_release_tags as p


class ReleaseTests(unittest.TestCase):
    def test_real_git_archive_and_manifest(self):
        old_cwd = Path.cwd()
        with tempfile.TemporaryDirectory() as tmp:
            try:
                os.chdir(tmp)
                subprocess.run(["git", "init", "-q"], check=True)
                root = Path("releases/v99")
                root.mkdir(parents=True)
                (root / "README.md").write_text("# V99 test\n")
                (root / "source.c").write_bytes(b"test source\n")
                names = ["README.md", "source.c"]
                (root / "SHA256SUMS").write_text("".join(
                    f"{p.file_digest(root / name)}  ./{name}\n" for name in names))
                p.git("add", ".")
                p.git("-c", "user.name=Test", "-c", "user.email=test@example.invalid",
                      "commit", "-qm", "fixture")
                sha = p.git("rev-parse", "HEAD").decode().strip()
                self.assertEqual(p.verify_archive("v99", sha), 2)
                (root / "source.c").write_bytes(b"uncommitted change")
                dest = Path("out").resolve()
                dest.mkdir()
                archive, manifest, checks = p.release_assets("v99", sha, dest)
                with zipfile.ZipFile(archive) as z:
                    self.assertEqual(z.read("releases/v99/source.c"), b"test source\n")
                self.assertEqual(manifest.read_bytes(), p.git("show", f"{sha}:releases/v99/SHA256SUMS"))
                self.assertIn(p.file_digest(archive), checks.read_text())
            finally:
                os.chdir(old_cwd)

    def test_remote_digest_missing_and_mismatch(self):
        with tempfile.TemporaryDirectory() as tmp:
            asset = Path(tmp) / "test.zip"
            asset.write_bytes(b"abc")
            remote = {"id": 8, "name": asset.name, "size": 3, "state": "uploaded",
                      "digest": "sha256:" + hashlib.sha256(b"abc").hexdigest()}
            with patch.object(p, "gh", return_value=json.dumps([remote]).encode()):
                self.assertEqual(p.verify_remote_assets("owner/repo", {"id": 1}, [asset]), [])
            with patch.object(p, "gh", return_value=b"[]"):
                self.assertEqual(p.verify_remote_assets("owner/repo", {"id": 1}, [asset],
                                                       allow_missing=True), [asset])
                with self.assertRaises(ValueError):
                    p.verify_remote_assets("owner/repo", {"id": 1}, [asset])
            remote["digest"] = "sha256:" + "0" * 64
            with patch.object(p, "gh", return_value=json.dumps([remote]).encode()):
                with self.assertRaises(ValueError):
                    p.verify_remote_assets("owner/repo", {"id": 1}, [asset])
            remote.pop("digest")
            with patch.object(p, "gh", side_effect=[json.dumps([remote]).encode(), b"abc"]):
                self.assertEqual(p.verify_remote_assets("owner/repo", {"id": 1}, [asset]), [])

    def test_release_lookup_including_drafts(self):
        release = {"id": 7, "tag_name": "v99", "draft": True}
        with patch.object(p, "gh", return_value=json.dumps([[], [release]]).encode()):
            self.assertEqual(p.release_info("owner/repo", "v99"), release)
            self.assertIsNone(p.release_info("owner/repo", "v98"))
        with patch.object(p, "gh", return_value=json.dumps([[release], [release]]).encode()):
            with self.assertRaises(ValueError):
                p.release_info("owner/repo", "v99")

    def test_conflicting_tag_and_unmanaged_release(self):
        sha = "a" * 40
        with patch.object(p, "remote_target", return_value="b" * 40):
            with self.assertRaises(ValueError):
                p.publish_release("owner/repo", "v99", sha, "evidence", 1, True)
        with patch.object(p, "remote_target", return_value=sha), \
             patch.object(p, "release_info", return_value={"body": "unmanaged"}):
            with self.assertRaises(ValueError):
                p.publish_release("owner/repo", "v99", sha, "evidence", 1, True)

    def test_published_release_not_modified(self):
        sha = "a" * 40
        with patch.object(p, "remote_target", return_value=sha), \
             patch.object(p, "release_info", return_value={
                 "body": f"<!-- bse-verified-release:v99:{sha} -->",
                 "draft": False, "html_url": "https://example.invalid/release"}), \
             patch.object(p, "gh") as gh:
            p.publish_release("owner/repo", "v99", sha, "evidence", 1, True)
            gh.assert_not_called()

    def test_draft_upload_then_publish(self):
        sha = "a" * 40
        marker = f"<!-- bse-verified-release:v99:{sha} -->"
        draft = {"id": 1, "tag_name": "v99", "body": marker, "draft": True}
        final = dict(draft, draft=False, html_url="https://example.invalid/release")
        with tempfile.TemporaryDirectory() as tmp:
            asset = Path(tmp) / "test.zip"
            asset.write_bytes(b"abc")
            with patch.object(p, "remote_target", return_value=sha), \
                 patch.object(p, "release_info", return_value=None), \
                 patch.object(p, "git", return_value=b"# V99 test\n"), \
                 patch.object(p, "release_assets", return_value=(asset,)), \
                 patch.object(p, "verify_remote_assets", side_effect=[[asset], [], []]) as verify, \
                 patch.object(p, "upload_asset") as upload, \
                 patch.object(p, "gh", side_effect=[json.dumps(draft).encode(), json.dumps(final).encode()]) as gh:
                p.publish_release("owner/repo", "v99", sha, "evidence", 1, True)
                self.assertEqual([c.args[:3] for c in gh.call_args_list],
                                 [("api", "--method", "POST"), ("api", "--method", "PATCH")])
                upload.assert_called_once_with("owner/repo", 1, asset)
                self.assertEqual(verify.call_count, 3)
                self.assertIn("target_commitish=" + sha, gh.call_args_list[0].args)
                self.assertIn("make_latest=true", gh.call_args_list[-1].args)

    def test_bounded_asset_visibility(self):
        with patch.object(p, "verify_remote_assets", side_effect=[[Path("pending")], []]) as verify, \
             patch.object(p.time, "sleep") as sleep:
            p.wait_for_assets("owner/repo", {"id": 1}, [])
            self.assertEqual(verify.call_count, 2)
            sleep.assert_called_once_with(1)


if __name__ == "__main__":
    unittest.main()
