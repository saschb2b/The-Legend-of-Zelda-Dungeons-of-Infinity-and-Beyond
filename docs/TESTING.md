# Testing and releases

Run `python3 tools/beyond.py check` for the tests your changes need. See `checks` in [the guide](GUIDE.md), [engine and game tests](../engine/docs/TESTS.md), `tests/platforms/` for packages and `tests/host/` for tools and the website. For a handheld, `python3 tools/beyond.py mali 6:2` estimates shader work on a two-core Mali-G31 at 640×480. Without Mesa it prints setup instructions. Measure frame rate on the device itself.

Whoever changes how a save, a picture, a package, a sound or the answer of a server is read lets programs look for files that break it. `python3 engine/tools/fuzz.py` gives each of them a minute and needs Clang, `python3 engine/tools/fuzz.py save --seconds 28800` one of them a whole night. What they look for is in [engine/docs/TESTS.md](../engine/docs/TESTS.md).

**No test may touch the folder of whoever plays on this computer.** The program sees to that itself. With an option that presses, draws or counts something, like `--steps`, `--hidden`, `--input`, `--shots`, `--film`, `--fast`, `--screen` or `--seed`, it wants to hear where it may write: `FOLDER` or `--data DIR`. Without that it says one line and ends with exit code 5, before it opens, renames or makes anything. `--saves DIR` is not enough, because `log.txt` lies beside the saves and not in them.

A package that is tested as its player has it finds its folder by itself. Give it a `HOME` and an `XDG_DATA_HOME` of its own, and `BEYOND_AS_PLAYER=1` in the environment, which says that this is meant. [start.py](../tests/platforms/start.py) does so. It is no option because versions before 3.0.0-beta.6 would refuse one that they do not know, and because a program that has brought itself up to date gives it to the new one. Never set it for a whole shell.

## What GitHub checks

Drafts run **Quick checks**, including `python -m unittest discover` on Python 3.11 and shell syntax checks. On ready pull requests that change the engine, game or CI workflow, GitHub also builds with GCC and runs engine tests that need no game. On `main`, CI adds Python 3.14 and Clang.

After a pull request’s engine build, CI runs [`python3 tools/package_checks.py HEAD^ .build/engine/scripts`](../tools/package_checks.py) on the proposed merge. Linux GCC, Windows MinGW and the browser’s Clang compile changed sources with optimisation, and check changed headers through files that include them, with Windows headers where possible. They neither link nor run packages. Compiler errors fail the check. After 100 seconds no new file starts. Warnings such as `windows time budget, skipped` list files left for nightly builds. A failed download can also leave files unchecked.

[Package selection](../tools/systems.py) follows the files changed. Shared packaging changes build Linux. All systems build on a `release/…` pull request, a release tag, or overnight if `main` moved. To run all once by hand, use `gh workflow run ci.yml --ref main` (replace `main` for another branch). We share twenty runners. Fix platform failures promptly. Try other compilers locally with `python3 tools/beyond.py strict`.

**A green [`CI gate`](../.github/workflows/ci.yml) means the required jobs passed or were skipped.** It can pass without building any package. It never waits for `mac`, `mac-arm`, `iphone` or `simulator`. Check those results separately. Long play is optional and never holds up a release. Actions are pinned by commit and Dependabot checks monthly.

**Long play** is an optional GitHub stress test. Use it for extra coverage when investigating a problem. The [local release checks](#before-a-state-is-cut) are required even if Long play succeeds. Investigate any actual failures it uncovers. Start it with `gh workflow run play.yml --ref BRANCH -f minutes=20 -f seeds=1,2,3,4 -f adventures=2,6,9`. [Random play](../engine/tools/soak.py) tries every floor with uneven timing. [Whole adventures](../engine/tests/whole_game.py) run from title to end. Other jobs cover menus, village walks, rules and three thousand damaged saves. Hangs, crashes and script errors fail the job and leave logs and button presses. For a shorter run use `-f checks=true -f minutes=5 -f seeds=1,2 -f adventures=2` with [sanitizers](../engine/docs/TESTS.md#with-the-sanitizers) in the game and small tests. The first memory error stops the run and reports the lines. To test one floor across seeds on separate runners, use `-f floors=1 -f spread=true -f seeds=1,2,3,4,5,6,7,8 -f qualities=1,2,3,4 -f adventures=none`. Try other window sizes with `-f screens=1280x720,1080x2400,1024x1024`. Larger windows take longer.

## Xbox UWP

The Windows runner builds the checked-out game with `python -X utf8 tools/xbox.py VERSION`, using Visual Studio 2022 with UWP C++ tools. [Recompilaciones’ adapter](https://github.com/jajdp/zelda-dungeons-of-infinity-xbox) supplies the console entry point, shader cache, device profiles and compiler driver. The job pins that source, SDL2, Mesa and LLVM. It skips the upstream download and patch steps. The engine selects console code with `BEYOND_XBOX`. The app uses the console's LocalState for both the original file and saves. Only the WinRT transport uses C++20. The manifest grants outbound internet access for the first download. The desktop updater and statistics stay off.

Each build uses a temporary non-exportable Developer Mode signing key. Keep the manifest identity and publisher stable. The fourth version component increases from beta to release candidate to final. The separate runtime is the x64 UWP package from the [Visual Studio redistributables](https://learn.microsoft.com/en-us/visualstudio/releases/2022/redistribution). Only the Xbox ZIP and game rules go to the assembly job.

On a console, follow [the Xbox instructions](PLATFORMS.md#xbox-series-x-and-s). Try a fresh launch with internet access and check the download. Disconnect and restart with the installed data. On a clean installation without internet, check the instructions and try a local PortMaster ZIP or `zeldadoi.port`. Test the controller, both views, local play and resuming a save after installing a newer package. Record the model and any first-room pauses. The automated package check cannot prove any of these.

## GitHub Pages

The Website workflow puts the site together ([platforms/site.py](../platforms/site.py)) and publishes it through the `github-pages` environment. It is only started by hand, for a release or a pre-release, so nothing that is merged into `main` reaches players before one. On another branch, and for a pull request that changes how the site is made, it takes the game as it is there and publishes nothing. GitHub Pages must use GitHub Actions as its source.

- **The home page** and its pictures are `web/`. It names the version that the site was made for, and its buttons lead to the newest release that has the file, or to the newest pre-release as long as there is none.
- **`play/`** has the newest full release. `play/switch.html` leads to the file for the Switch, whose browser cannot open the game. `play/?download=switch` was the address for it.
- **`beta/`** only leads to `play/`, for everybody who has the address from the time of `v3.0.0-beta.1`.
- **`altstore.json`** keeps the newest published iPhone and iPad download while a new one builds. The page reads its version and build from the app. Mac players also keep their last working download.

Before anything is published, Chrome starts the game in `play/`. `python3 -m unittest tests.host.test_website tests.platforms.test_site` looks whether everything is there that the pages name, and clicks through the home page.

**The films and pictures in `web/media`** are the running game, never painted or generated. [tools/site_media.py](../tools/site_media.py) plays every scene and cuts it for the page, so all of them can be taken again when the looks of the game have changed. Look at them in full size before they go in. Only the trailer's picture is put together elsewhere: one moment in the old view and in the new one, and the logo over it.

## Android signing in GitHub Actions

Phones only take an update that has the signature of the version before. The `release` job of **Checks** makes it with two secrets of the repository, which no other step sees. `ANDROID_KEYSTORE_BASE64` holds the base64-encoded PKCS12 keystore with alias `beyond`, `ANDROID_KEYSTORE_PASSWORD` unlocks the keystore and key. Keep a separate backup. [platforms/apk/sign.sh](../platforms/apk/sign.sh) knows the certificate and refuses any other key, so a wrong secret fails the job. Pull requests, pushes to branches and manual checks never sign.

## Epic's library in GitHub Actions

Epic's library carries a game over the internet ([engine/docs/ONLINE.md](../engine/docs/ONLINE.md)), and it may not lie in a public repository. [.github/actions/online](../.github/actions/online/action.yml) takes it from the owner's private one and stops the packages if its archive has another checksum than ours. The secret `EOS_SDK_DEPLOY_KEY` is a deploy key that can only read there. Five more secrets name the game at Epic: `EOS_PRODUCT_ID`, `EOS_SANDBOX_ID`, `EOS_DEPLOYMENT_ID`, `EOS_CLIENT_ID` and `EOS_CLIENT_SECRET`. The jobs `packages` and `mac` of **Checks** give them to `platforms/build.py`, which puts them into the program. Everybody can read them there, so Epic's portal allows this client nothing but to find and join a game.

GitHub gives the secrets to `main`, to tags and to branches of this repository, never to a fork. Without one of the six the packages are made all the same and only lack online play, and the run says so in a warning. With the key the job `start` asks each package for Linux, macOS and Windows whether it can play over the internet. Nobody signs in for that. On a PC the same is `python3 platforms/build.py linux --eos FOLDER` with the five values in the environment.

**Two homes** is a workflow that is only started by hand. Two programs on one PC share its network, two players do not. `gh run download NUMBER -n linux` takes the AppImage of a run of **Checks**, and `sh tests/platforms/far/host.sh FILE.AppImage` invites with it from your own PC and shows the code. Within ten minutes `gh workflow run far.yml -f run=NUMBER -f code=CODE` lets the same AppImage join on a machine of GitHub's, and both play to the second floor. The artifact `guest` of that run is `guest.txt`, and `python3 tests/platforms/far/compare.py host.txt guest.txt` says whether both saw the same game and whether Epic had to pass it on.

## Versioning and release cadence

Use [SemVer-style](https://semver.org/spec/v2.0.0.html) version numbers for our game, independently of the upstream one. Compatibility means existing installations can update and load saves, including through documented automatic migrations.

| Increment | Use for |
| --- | --- |
| Patch (`x.y.Z`) | Bug fixes and refinements to existing layout, controls, or installation |
| Minor (`x.Y.0`) | A planned batch of new gameplay features, modes, or substantial backports |
| Major (`X.0.0`) | Changes that break the documented installation or save compatibility contract |

Whatever a player notices waits for the next release as an entry in [changelog.d/](../changelog.d/README.md). A completed task, commit, or test run does not require a release. Publish routine fixes together after the batch passes verification. Publish a separate hotfix when an existing release has a serious crash, save, or installation problem.

Keep work-in-progress builds local. Documentation, release-note corrections, tests, and CI maintenance alone do not need a release or a version bump.

Published tags, version numbers, archives, and checksums stay unchanged. Correct release titles or notes when needed, without replacing their downloads. The next version describes the actual shipped changes, not the amount of development activity.

The changelog has the form of [Open Work Work](https://github.com/saschb2b/open-work-work), as the owner wishes: an entry for each change, `CHANGELOG.md` with all of them by area, and a page for players with highlights and pictures, [docs/releases/TAG.md](releases/overview.md). That page is the text of the release on GitHub and what the game shows under Updates. It names what is new since the release before, what the update means for saves and what is known not to work. It is not made from the titles of commits. Check its wording against the actual tag diff before publishing.

### Pre-releases

They lead to a version step by step: `v3.0.0-beta.N` as long as something of it is missing, `v3.0.0-rc.N` when only mistakes are left. N begins at 1 and ends at 48. For Android each version is one number that has to grow, and `numbers()` in [platforms/build.py](../platforms/build.py) has that much room for a stage.

- The owner approved the seven pre-releases of 3.0 and then 3.0.0. A new release needs its own approval.
- They are whole releases with a file for every system, and marked as pre-release on GitHub. Each one brings the one before up to date, with all saves, and so does the release in the end. That chain begins with `v3.0.0-beta.1`, nothing is there for versions before it.
- Players of a release are not told about them.
- What their pages say, and how they get along with the page of the release itself, is in [the overview](releases/overview.md).

## Release procedure

`python3 tools/beyond.py release STEP VERSION` does these steps, each as often as one likes, and what others can see only with `--publish`. A pre-release goes the same way as a release. What is particular to a version lies in `.build/release/VERSION`. The skill [`release`](../.claude/skills/release/SKILL.md) says what a person writes, decides and looks at. This is why the steps are as they are.

`python3 platforms/build.py TARGET --version X.Y.Z` makes the files for one platform in `dist/`, on a Mac also `macos` and `ios`, for a pre-release with `X.Y.Z-beta.N`. The same source gives the same file. The names of the files, and of the program in each of them, stay as they are, because the versions before look for them. So does the start script for handhelds: an update from the game replaces the program alone.

### Before a state is cut

Use the [freeze rules](../.claude/skills/finish/SKILL.md) and record the commit under test. To start before the last merges, give `ahead` the numbers in merge order. This example joins two requests in a clean checkout.

```sh
python3 tools/beyond.py release ahead 3.1.0 12 34
git switch --detach refs/release-tests/3.1.0
python3 tools/beyond.py check --base v3.0.1
git fetch origin main
git diff --exit-code HEAD origin/main
```

Use the previous tag as the base. The last two commands belong **after** the merges. An empty diff means the tested files are identical, even if the commits differ. Otherwise read the diff, explain every change and repeat the checks it can affect. With the proof recorded, start a working branch at the frozen commit with `git switch --no-track -c prepare/3.1.0 origin/main`. Cut there. The tool creates the public release branch separately. Never push the temporary merge or include an unmerged request in the release.

- **Test changes since the previous tag** with `python3 tools/beyond.py check --base v3.0.1`. Substitute your tag. The changed files determine which checks run. Run `python3 tools/beyond.py same` to check that identical inputs produce the same game in flat and HD-2D. Run `python3 tools/beyond.py tour` for menus and older saves. Repeat with `--quality 0` for flat. Record commands, results and every skip in the release request.
- **Compare every room with the previous release** using `python3 tools/beyond.py world --base TAG`. Inspect and explain every difference. Run `tell` with the same base to find lost detail. See [reviewing combined changes](../.claude/skills/parts/SKILL.md).
- **Run the focused checks locally** on the combined build. Use the commands below, then add a short replay for each change a player will notice. Record the results, including any errors or timeouts. Repeat failures after a fix. No release needs a GitHub Long play dispatch or a wait for its queue.
- **All packages except those built on Macs** must be checked before cutting the release. Use step 2 below.

### Local release checks

Use the staged build from `check` and set `BEYOND_ORIGINAL` to the original game folder. The tests use temporary profiles. Keep your own saves separate.

```sh
python3 engine/tests/legacy_keys.py build/beyond build/stage/beyond.pack "$BEYOND_ORIGINAL"
python3 engine/tools/tour.py loose-mace --quality 0 --data "$BEYOND_ORIGINAL"
python3 engine/tools/tour.py loose-mace --quality 3 --data "$BEYOND_ORIGINAL"
python3 engine/tests/friends.py build/beyond build/stage/beyond.pack "$BEYOND_ORIGINAL" whole --jobs 1 --seeds 6 --steps 200000 --limit 30 --keep build/delayed-6
```

- **Older saves.** Check all 13 damaged cases, a valid profile and a custom key with and without a missing action. A missing key must leave the adventure playable. A broken stack must show a warning and preserve the save. Run the full [damaged-save suite](../engine/tests/broken_players.py) when the repair needs it, as for 3.1.0.
- **Mace contact.** Both views must keep playing after a loose mace appears beside the player and again on top of them.
- **Delayed co-op.** Use a fresh folder for `--keep` each time. Check both logs for a win, matching state checks and no script errors. Giving up or timing out leaves the result open. Keep strict checks and the normal input delay enabled.

### The steps

1. **`plan`** drafts the [page](releases/overview.md) out of the entries, so nothing is forgotten that players notice. Choose the increment using the policy above. Play this state on real devices, a 4:3 and a 16:9 handheld and a phone: B strikes and A acts, pages take A and close with B, the glyphs are those of the buttons, Status comes and goes, L and R turn the pages, Pause holds the game, the CRT effect is there, Select and Start together end it, and **Options > Updates** gets an answer when the game was started as a player does it.
2. **`python3 tools/beyond.py release check 3.1.0`** previews the package run. Add `--publish` to create a temporary branch and run CI for all systems. Fix failures before opening the release request. Both `check` and `cut` require you to review flagged private text and new binary files before pushing. Add terms to `.build/release/words.txt`, one per line.
3. **`pictures`** takes those of the page with the program of this state, and the version before beside it for the pull request. What one only sees in motion is a film of some seconds. It is a WebP, because GitHub and every browser play that without a player around it, and it stays below 1 MB, because a page has several of them.
4. **Home page media.** On the frozen build run `python3 tools/site_media.py play`, then `python3 tools/site_media.py sheet`. Inspect full-size takes in `build/site/`, including phone views. Compare each old film’s middle frame with the same moment now. Record the review commit separately from the capture commit. Run `python3 tools/site_media.py cut` with the names of the parts you replace. With tags fetched, `python3 tools/site_media.py age` lists older files and fails for older headers, pairs or gallery files. Review each flag. Update Linux catalogue sources by hand. Commit media with `web/media/filmed.json`.
5. **`cut`** puts the state on top of `main`, in commits by area, and as the last one the release itself: the entries move into `CHANGELOG.md` with the highlights first, and the page gets its place. In the pull request CI builds all packages as version 0.0.0 and starts each one on its system, but the one for the Switch. The artifact `pictures-macos` shows the window in which a player finds the app, and `pictures-iPhone` and `pictures-iPad` how it plays there, upright and across: look at them, because only the start and the end are checked there.
6. **`tag`** checks the merge on `main` against the release head recorded by `cut`. Keep the release checkout until it is public. The annotated tag starts a fresh build. Only redundant runs for this merge and the merged request may be stopped to free machines. Check that the tag run has jobs after a minute. If it is still empty, cancel and rerun that run once. Never move a tag. A machine that never started a job can be retried once. A failure in the game stops publication.
7. **`files`** downloads the artifact from the tag. [Files of a release](../.github/workflows/files.yml) checks the game rules across systems, signs the Android app and writes `SHA256SUMS.txt`. The seven downloads for Android, Linux, PortMaster, Switch, Windows and Xbox can go out as soon as their checks and the gate pass. Apple and optional homebrew builds can finish later.
8. **`try`** checks the files against their sums. The `xbox` trial reads the MSIX and its separate UWP runtime, checks the app identity and version, and rejects desktop binaries and original game files. The `signature` trial uses `apksigner` on PATH or the Android build image to verify both APKs and compare signing certificates. The `mac-zip` trial checks the manifest, app version, signature files and permissions. CI verifies the signature on a Mac. If both Mac files are late, the trial says why it was skipped. The other trials start Linux fresh and with an older save, run Setup over the previous version in Wine, and test the Android update and Switch package in emulators. Use `--before FOLDER` for a local copy of the previous downloads, `--saves FOLDER` for a copy of an earlier adventure and `--switch FOLDER` for Ryubing. See [the emulator script](../tests/platforms/emulator.sh) for Android. The logs name any trial this computer cannot run. Try the handheld ZIP on a device as well.
9. **`publish`** checks the same files again and requires a result for each trial. A failed trial must pass on a rerun. A preview never clears a failure. The release goes online with its notes and downloads, then the Website workflow runs. The previous Linux version must find the update, restart, keep the save and match the tested download byte for byte. A full version does not offer a pre-release. Follow the [visitor checks](../.claude/skills/release/SKILL.md#as-a-visitor).
   **Optional downloads** follow automatically. [Add optional downloads](../.github/workflows/apple.yml) runs at publication and after each successful Apple or homebrew build of the tag. It checks the tag commit, the Linux download and the game rules, then adds the Mac disk image and ZIP together or the iPhone and iPad app separately. It verifies the uploads, replaces only the checksum list, removes the corresponding notice and refreshes the site. Review the simulator and Apple silicon results separately.
   Each homebrew job supplies its own archive and `rules.txt`. A validator in `platforms/SYSTEM/release.py` on main checks the archive and version. For New Nintendo 3DS it also checks the CIA title, version, contents and match to the ZIP. Older tags may have just the ZIP. The same workflow adds the files to the release and refreshes the checksums and site. Only one run per tag writes at a time. Every run considers all successful jobs, so it can also pick up a second package that finished during an upload. On the site, check the three console downloads and scan the QR code to confirm it gives the CIA of the same version. Never use the ZIP as the QR destination.
   If a build failed, retry the job in the tag run. To resume an interrupted upload, run `gh workflow run apple.yml --ref main -f tag=vX.Y.Z` while the artifacts are available. The next run checks all optional packages and keeps every existing download. The manual `mac` step is for older tags only.
10. **`back`** merges what the release has changed into the branch that it was cut from. Then the entries of this version are gone there, and the next one can be cut. The program of this version also writes adventures of its own into `engine/tests/players/`, and every later one has to go on with them.

**Windows checks.** Before running the Windows packages from a tag and before assembling release files, Microsoft Defender checks both downloads, the game, its online library, the installer plug-in and the uninstaller. The installed files must match the portable ZIP. A missing verdict, stale definitions or a detection stops the job. For a report about an earlier version, run **Files of a release** on its original tag build with **scan_only** checked. This reads the original artifact without starting it or publishing anything. Record the hashes, engine version and security intelligence version. A clean scan alone cannot settle a report about a download or a running program.

**Withdrawing a version.** With the owner's approval, return the release to draft and keep its tag and files. Check the latest release and old download addresses while signed out. Run **Website** on main to return the browser game and fallback links to the latest public release. Check the Apple feed as well.

**Catalogs.** The repository has had the topic `recompa` since 29 December 2026. [Recompa](https://recompa.app/sdk/) reads `assets/recompa.json` inside the Android app. [RecompLauncher](https://github.com/elripalda/RecompLauncher/blob/main/docs/DEVELOPERS.md) takes the Windows ZIP, the Linux AppImage, the Mac ZIP and the apps for Android and iPhone from the latest release. The three desktop packages carry `recomplauncher.json`. On a Mac the ZIP opens straight onto the signed app. The home page still offers the disk image.
