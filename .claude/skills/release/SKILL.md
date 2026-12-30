---
name: release
description: Use it to prepare, test, publish or resume a release or pre-release, including Apple packages that finish later.
---

# From a frozen game to a release

The owner decides whether to release, the number and any public action beyond this procedure. Follow [finish](../finish/SKILL.md) for the freeze. Use a clean checkout, Git, Python 3.11 or newer and a signed-in GitHub CLI. Run commands from the repository root. Read each public step without `--publish` first. The flag authorizes that step to change GitHub.

## Before the merge

Use the approved version throughout, including its suffix for a pre-release.

```sh
version=3.1.0
python3 tools/beyond.py release plan "$version"
python3 tools/beyond.py release check "$version" --publish
python3 tools/beyond.py release pictures "$version"
python3 tools/beyond.py release cut "$version"
python3 tools/beyond.py release cut "$version" --publish
```

Complete the plan and page under `.build/release/VERSION/` as described in [the procedure](../../../docs/TESTING.md#release-procedure). Read the [page](../../../docs/releases/overview.md) once with each picture at full size and once without pictures as it reads under **Updates**. Show what a player would try first. Check each limitation against this version. Review the changelog and request for repeated entries, private details and claims beyond the proof. Enable auto-merge for the exact commit you reviewed.

## After the merge

```sh
python3 tools/beyond.py release tag "$version" --publish
python3 tools/beyond.py release files "$version" --publish
python3 tools/beyond.py release try "$version"
python3 tools/beyond.py release publish "$version"
```

Read the logs under `logs/` and inspect the pictures under `tried/`. Look for a fresh start, the continued adventure, the installer windows and the phone update. Record any skipped trial and cover it on another machine if possible. Rerun a failed trial by name. Publish once the checks pass.

```sh
python3 tools/beyond.py release publish "$version" --publish
```

Publish when the required non-Apple checks pass. Mac and iPhone builds, Apple silicon checks and simulator runs finish independently. The [Apple workflow](../../../docs/TESTING.md#the-steps) attaches each successful build automatically. Check the last available downloads until the new ones arrive, then verify the refreshed checksums and store listing.

## As a visitor

1. Read the public release. Check the pictures, links, downloads and checksums. The latest full release must stay latest when publishing a pre-release.
2. Open the home page in three languages on desktop and at phone width. Check the version and each download, run the browser game and click the trailer in both layouts. Check the version, build, size and download address in `altstore.json` against the iPhone package.
3. Start the download for this computer with sound. Continue an old adventure using a copy of the saves. Inspect the update and website results under `published/`.
4. Tell the owner what is available, what passed and what could not be tried. Run `python3 tools/beyond.py release back "$version"` on the original working branch. Submit any new test fixtures through a pull request.
