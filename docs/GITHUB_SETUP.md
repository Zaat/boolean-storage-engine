# GitHub publication

Recommended private repository name: `boolean-storage-engine`. Create an empty repository (no initial README, license or .gitignore) at https://github.com/new. Do not publish publicly until licensing and provenance are reviewed.

After downloading `boolean-storage-engine.bundle`:

```sh
git clone boolean-storage-engine.bundle boolean-storage-engine
cd boolean-storage-engine
git remote set-url origin https://github.com/Zaat/boolean-storage-engine.git
git push -u origin main
git push origin --tags
```

Git authentication is required. The bundle includes reconstructed Git commit history and annotated historical tags. GitHub Release objects are not created by pushing tags; create those separately from each tag if wanted. The source ZIP is a working-tree copy without `.git`; prefer the bundle to preserve history. No remote repository was created or modified by this packaging operation.
