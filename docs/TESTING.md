# Testing and releases

The tests of the engine and the game are in [engine/docs/TESTS.md](../engine/docs/TESTS.md), those of the packages in `tests/platforms/`, those of the tools and the website in `tests/host/`. `python3 tools/beyond.py check` runs what a change needs, and the key `checks` of [the guide](GUIDE.md) says what that is.

Whoever changes how a save, a picture, a package, a sound or the answer of a server is read lets programs look for files that break it. `python3 engine/tools/fuzz.py` gives each of them a minute and needs Clang, `python3 engine/tools/fuzz.py save --seconds 28800` one of them a whole night. What they look for is in [engine/docs/TESTS.md](../engine/docs/TESTS.md).

**No test may touch the folder of whoever plays on this computer.** The program sees to that itself. With an option that presses, draws or counts something, like `--steps`, `--hidden`, `--input`, `--shots`, `--film`, `--fast`, `--screen` or `--seed`, it wants to hear where it may write: `FOLDER` or `--data DIR`. Without that it says one line and ends with exit code 5, before it opens, renames or makes anything. `--saves DIR` is not enough, because `log.txt` lies beside the saves and not in them.

A package that is tested as its player has it finds its folder by itself. Give it a `HOME` and an `XDG_DATA_HOME` of its own, and `BEYOND_AS_PLAYER=1` in the environment, which says that this is meant. [start.py](../tests/platforms/start.py) does so. It is no option because versions before 3.0.0-beta.6 would refuse one that they do not know, and because a program that has brought itself up to date gives it to the new one. Never set it for a whole shell.

## What GitHub checks

**A request that is ready** runs `python -m unittest discover` with Python 3.11, builds the engine with GCC and runs its tests that need no game. That is `CI gate`, and it takes about ten minutes. A draft runs only the first of them. After the merge `main` does the same with Python 3.14 and Clang as well.

**The packages of all systems** are made, and each one started on its system, every night if `main` has moved, for the request of a release (a branch `release/…`) and for its tag. By hand it goes on any branch: `gh workflow run ci.yml --ref BRANCH`. GitHub has twenty machines at once for us, and this keeps them busy for more than an hour of one machine each time, so other requests do not wait for it. One that changes how a package is made builds that one ([tools/systems.py](../tools/systems.py)). What only one system refuses shows the next morning, and whoever brought it in mends it at once. `python3 tools/beyond.py strict` asks other compilers before that.

[The workflow](../.github/workflows/ci.yml) says how all of this goes. `CI gate` leaves out `mac`, `iphone` and `simulator`, because GitHub sometimes has no Mac for hours. Actions are pinned by commit, and Dependabot looks for new ones each month.

**Long play** is a workflow of its own: hours of play, spread over many machines, for a state that is to be released or that may have become fragile. It is only started by hand, on any branch: `gh workflow run play.yml --ref BRANCH -f minutes=20 -f seeds=1,2,3,4 -f adventures=2,6,9`. On every floor somebody without a plan walks, fights, uses things and opens pages on a clock that is never even ([soak.py](../engine/tools/soak.py)), and somebody who wants to win plays whole adventures from the title to the end ([whole_game.py](../engine/tests/whole_game.py)). Beside them run the menus with all of their pages, the walks in the village, the rules, and three thousand broken files of players. A game that hangs, crashes or meets a script error makes its job fail and leaves its log and every button there. With `-f checks=true -f minutes=5 -f seeds=1,2 -f adventures=2` the game has [the sanitizers](../engine/docs/TESTS.md#with-the-sanitizers) inside: the first wrong access to memory ends it, and the job shows the lines. The small tests of the engine run like that, too. When one floor has changed much, `-f floors=1 -f spread=true -f seeds=1,2,3,4,5,6,7,8 -f qualities=1,2,3,4 -f adventures=none` plays it with many seeds, each of them on a machine of its own. `-f screens=1280x720,1080x2400,1024x1024` gives the windows other sizes, which take longer the larger they are.

## GitHub Pages

The Website workflow puts the site together ([platforms/site.py](../platforms/site.py)) and publishes it through the `github-pages` environment. It is only started by hand, for a release or a pre-release, so nothing that is merged into `main` reaches players before one. On another branch, and for a pull request that changes how the site is made, it takes the game as it is there and publishes nothing. GitHub Pages must use GitHub Actions as its source.

- **The home page** and its pictures are `web/`. It names the version that the site was made for, and its buttons lead to the newest release that has the file, or to the newest pre-release as long as there is none.
- **`play/`** has the newest full release. `play/switch.html` leads to the file for the Switch, whose browser cannot open the game. `play/?download=switch` was the address for it.
- **`beta/`** only leads to `play/`, for everybody who has the address from the time of `v3.0.0-beta.1`.
- **`altstore.json`** is what SideStore and AltStore read. They install the app for iPhone and iPad from the release that it names, and offer the next one as soon as it says so. It has the size and the version of the file, so the workflow takes the app from the release, or from the checks of its tag as long as the release is not published.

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

The skill [`finish`](../.claude/skills/finish/SKILL.md) leads there on the day a version is wanted.

All of this has run on exactly the commit that is cut, and all of it was right. A state of which something is wrong is not cut. Mend it, or take out what brought the mistake, and run on the new commit whatever the repair can reach.

- **What the changes since the last version need:** `python3 tools/beyond.py check --base origin/main`. In it `same` plays all floors with and without the view and has 0 wrong, and `tour` goes on with the adventures that every earlier version has left. What it leaves out has a reason, and the pull request names it. `release check` and `release cut` say which of these checks were not right on this state.
- **Every room beside itself as it was:** `python3 tools/beyond.py world --base TAG` with the tag of the version before. For each room that has changed somebody knows why, and has looked at it. `tell` with the same base names what one sees worse now. How one looks at the work of several agents is in the skill [`parts`](../.claude/skills/parts/SKILL.md).
- **Hours of play:** [Long play](#what-github-checks) on GitHub, with whole adventures. Every job is right.
- **Every system:** the step `check`.

### The steps

1. **`plan`** drafts the [page](releases/overview.md) out of the entries, so nothing is forgotten that players notice. Choose the increment using the policy above. Play this state on real devices, a 4:3 and a 16:9 handheld and a phone: B strikes and A acts, pages take A and close with B, the glyphs are those of the buttons, Status comes and goes, L and R turn the pages, Pause holds the game, the CRT effect is there, Select and Start together end it, and **Options > Updates** gets an answer when the game was started as a player does it.
2. **`check`** has a state built and started on every system before anybody cuts it. What only one compiler or one system refuses is mended there and not in the pull request of the release. Before anything goes to GitHub for the first time, this step and `cut` name every line that may be private and every new file that is no text, and with `--publish` they only go on if somebody has seen that. `.build/release/words.txt` can have more words that they look for, one in each line.
3. **`pictures`** takes those of the page with the program of this state, and the version before beside it for the pull request. What one only sees in motion is a film of some seconds. It is a WebP, because GitHub and every browser play that without a player around it, and it stays below 1 MB, because a page has several of them.
4. **Home page films and pictures.** With the game built from the latest `main`, run `python3 tools/site_media.py play` and `python3 tools/site_media.py sheet`. Inspect the sheet and the recordings in `build/site/` at full size, including the phone views. Run `python3 tools/site_media.py cut`, then `python3 tools/site_media.py age` with the release tags available. It should print nothing. It lists files older than the last tag and fails for the header, pairs or gallery. When renewing the separate Linux catalogue pictures, update their source commits by hand. Commit the media and `web/media/filmed.json` together.
5. **`cut`** puts the state on top of `main`, in commits by area, and as the last one the release itself: the entries move into `CHANGELOG.md` with the highlights first, and the page gets its place. In the pull request CI builds all packages as version 0.0.0 and starts each one on its system, but the one for the Switch. The artifact `pictures-macos` shows the window in which a player finds the app, and `pictures-iPhone` and `pictures-iPad` how it plays there, upright and across: look at them, because only the start and the end are checked there.
6. **`tag`** tags the merge commit `vX.Y.Z` or `vX.Y.Z-beta.N` when its checks have passed. For a Mac it does not wait, which GitHub sometimes finds only after half a day: if `mac` or `iphone` has not begun and all others are right it goes on and says so, because the run of the tag makes these packages again. It does not wait for `simulator` either. CI takes a tag only from `main` and with an entry in the changelog.
7. **`files`** fetches what the run of the tag leaves. It makes and starts all packages again with that version, lets the version before bring itself up to date on Linux and on a handheld's processor, signs the app and leaves everything with its checksums (`SHA256SUMS.txt`) as the artifact `release-TAG` for 14 days. If GitHub had no Mac, or its job stands still or lost the file, "Re-run failed jobs" tries again, for up to a week, and nobody else waits for it: `gh workflow run files.yml -f run=NUMBER` makes the artifact without that file and says so, and the file goes into the release later, with the new checksums. For a Mac the disk image and ZIP go together. The files do not wait for two trials. `mac-arm` looks whether the app starts on a Mac with Apple's processor, and GitHub often has none. `simulator` plays the app for iPhone and iPad, needs an hour and waits until no other run does the same. This step says how far they are. If one has failed, find out why, and look at the pictures of the other before you publish. When all packages could be made, but one of them did not start as it should, the artifact is there too: the run is red, and this step names the trial. Find out why and try the same package yourself before you publish it. The tag only stays if the reason lies in the trial. The same command makes the artifact once more, from the packages of that run. Nothing is published.
8. **`try`** uses them as their players do: the AppImage new and with an adventure of the version before, Setup over that version in Wine, the file for the Switch in an emulator, the app installed over the one before. The check `mac-zip` reads the manifest, app version, signature files and permissions in the ZIP. CI verifies the signature and starts the app on a Mac. Players and adventures have to be there. The Switch is started nowhere else, and only here one sees the windows of Setup. What this PC cannot do is left out, with the reason. A real device shows more than all of them: bring one up to date, the ZIP unpacked over the folder of a handheld.
9. **`publish`** begins with the Website workflow on `main`, which builds the version for the browser and puts it online [in `play/`](#github-pages): as soon as GitHub lists a version, the game in the browser asks its player to reload the page for it. Then comes the GitHub release with all files of the artifact, the title `TAG: a few words` and the text that `python3 tools/release_notes.py TAG` prints, both from the page as `main` has it now: whoever corrects that lets the step run again. Handhelds and PCs find it from then on. `tests/platforms/website.mjs` looks at the home page as a visitor finds it: the file behind the button of each system, and all that the page names. The Website workflow does that, too, but before there is a release with the new files. At last the version before has to find this one on GitHub and become it.
10. **`back`** merges what the release has changed into the branch that it was cut from. Then the entries of this version are gone there, and the next one can be cut. The program of this version also writes adventures of its own into `engine/tests/players/`, and every later one has to go on with them.

**Catalogs.** The repository has had the topic `recompa` since 29 December 2026. [Recompa](https://recompa.app/sdk/) reads `assets/recompa.json` inside the Android app. [RecompLauncher](https://github.com/elripalda/RecompLauncher/blob/main/docs/DEVELOPERS.md) takes the Windows ZIP, the Linux AppImage, the Mac ZIP and the apps for Android and iPhone from the latest release. The three desktop packages carry `recomplauncher.json`. On a Mac the ZIP opens straight onto the signed app. The home page still offers the disk image.

**After publication**, check that `releases/latest` points to the newest full release. A pre-release never takes its place.
