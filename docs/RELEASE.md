# Maintainer release checklist

This archive prepares a repository. It does not create a remote, tag or public release.

## Before publishing

- [ ] Verify rights to distribute each component and preserve all third-party notices. The project license is [Apache-2.0](../LICENSE).
- [ ] Select the official GitHub organization, maintainers and private security reporting route. Enable private vulnerability reporting and branch protections.
- [ ] Review the Git staging area, dependencies, licenses and secrets manually. Keep all secrets.h files, .env files, private keys, NVS dumps, local logs and firmware binaries out of history.
- [ ] Run the host suite and the nine builds in [.github/workflows/ci.yml](../.github/workflows/ci.yml). Confirm the container tag is available on the runner. The workflow is read-only and has no publishing step. Pin reviewed action and image revisions under your release policy.
- [ ] Follow the [hardware test plan](TESTING.md). Record board revisions, physical results, known failures, bench safety and recovery steps. Confirm the watchdog and HTTPS update behavior on spare hardware.
- [ ] Resolve the security gates in [SECURITY.md](../SECURITY.md) before any production positioning. Check the README and test report against actual results.

## Local review

Run these commands only inside a clean extracted source directory. Use a private repository for initial CI. Inspect the staged changes before committing.

```sh
python3 tools/check_release.py
sh tests/channels.sh
git init -b main
git add .
git diff --cached --check
git diff --cached --stat
```

If Git reports whitespace in a vendored file, review that file against its original source before editing it. After owner approval and a successful private CI run, create a reviewed commit. Create an annotated v1.0.0-rc.1 tag for a preview. Use v1.0.0 only after the release gates pass. Build a source distribution from the approved tag using git archive, verify the extracted copy and publish its checksum separately. Never publish images built with production credentials.
