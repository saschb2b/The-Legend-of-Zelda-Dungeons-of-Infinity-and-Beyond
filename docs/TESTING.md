# Testing and releases

The tests of the engine and the game are in [engine/docs/TESTS.md](../engine/docs/TESTS.md), those of the packages in `tests/platforms/`, those of the tools and the website in `tests/host/`. `python3 tools/beyond.py check` runs what a change needs, and the key `checks` of [the guide](GUIDE.md) says what that is.

Whoever changes how a save, a picture, a package, a sound or the answer of a server is read lets programs look for files that break it. `python3 engine/tools/fuzz.py` gives each of them a minute and needs Clang, `python3 engine/tools/fuzz.py save --seconds 28800` one of them a whole night. What they look for is in [engine/docs/TESTS.md](../engine/docs/TESTS.md).

## What GitHub checks

Every pull request runs `python -m unittest discover` with Python 3.11 and 3.14 and the engine's tests that need no game. Where something of the packages has changed, it also builds them all and starts each one on its system. [The workflow](../.github/workflows/ci.yml) says how. `CI gate` passes only when all of that has. It leaves out `mac`, because GitHub sometimes has no Mac for hours. Actions are pinned by commit, and Dependabot looks for new ones each month.

**Long play** is a workflow of its own: hours of play, spread over many machines, for a state that is to be released or that may have become fragile. It is only started by hand, on any branch: `gh workflow run play.yml --ref BRANCH -f minutes=20 -f seeds=1,2,3,4 -f adventures=2,6,9`. On every floor somebody without a plan walks, fights, uses things and opens pages on a clock that is never even ([soak.py](../engine/tools/soak.py)), and somebody who wants to win plays whole adventures from the title to the end ([whole_game.py](../engine/tests/whole_game.py)). Beside them run the menus with all of their pages, the walks in the village, the rules, and three thousand broken files of players. A game that hangs, crashes or meets a script error makes its job fail and leaves its log and every button there. With `-f checks=true -f minutes=5 -f seeds=1,2 -f adventures=2` the game has [the sanitizers](../engine/docs/TESTS.md#with-the-sanitizers) inside: the first wrong access to memory ends it, and the job shows the lines. The small tests of the engine run like that, too. When one floor has changed much, `-f floors=1 -f spread=true -f seeds=1,2,3,4,5,6,7,8 -f qualities=1,2,3,4 -f adventures=none` plays it with many seeds, each of them on a machine of its own. `-f screens=1280x720,1080x2400,1024x1024` gives the windows other sizes, which take longer the larger they are.

## GitHub Pages

The Website workflow puts the site together ([platforms/site.py](../platforms/site.py)) and publishes it through the `github-pages` environment. It is only started by hand, for a release or a pre-release, so nothing that is merged into `main` reaches players before one. On another branch, and for a pull request that changes how the site is made, it takes the game as it is there and publishes nothing. GitHub Pages must use GitHub Actions as its source.

- **The home page** and its pictures are `web/`. It names the version that the site was made for, and its buttons lead to the newest release that has the file, or to the newest pre-release as long as there is none.
- **`play/`** has the newest release with the new engine, and until there is one the newest pre-release. `play/switch.html` leads to the file for the Switch, whose browser cannot open the game. `play/?download=switch` was the address for it.
- **`beta/`** only leads to `play/`, for everybody who has the address from the time of `v3.0.0-beta.1`.

Before anything is published, Chrome starts the game in `play/`. `python3 -m unittest tests.host.test_website tests.platforms.test_site` looks whether everything is there that the pages name, and clicks through the home page.

**The films and pictures in `web/media`** are the running game, never painted or generated. [tools/site_media.py](../tools/site_media.py) plays every scene and cuts it for the page, so all of them can be taken again when the looks of the game have changed. Look at them in full size before they go in.

## Android signing in GitHub Actions

Phones only take an update that has the signature of the version before. The `release` job of **Checks** makes it with two secrets of the repository, which no other step sees. `ANDROID_KEYSTORE_BASE64` holds the base64-encoded PKCS12 keystore with alias `beyond`, `ANDROID_KEYSTORE_PASSWORD` unlocks the keystore and key. Keep a separate backup. [platforms/apk/sign.sh](../platforms/apk/sign.sh) knows the certificate and refuses any other key, so a wrong secret fails the job. Pull requests, pushes to branches and manual checks never sign.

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

- On 24 December 2026 the owner has authorized the pre-releases of 3.0. They come regularly, each from a state of `main` that has passed all checks, and nobody has to ask again. `v3.0.0` itself waits for the owner's word.
- They are whole releases with a file for every system, and marked as pre-release on GitHub. Each one brings the one before up to date, with all saves, and so does the release in the end. That chain begins with `v3.0.0-beta.1`, nothing is there for versions before it.
- Players of a release are not told about them.
- What their pages say, and how they get along with the page of the release itself, is in [the overview](releases/overview.md).

## Release procedure

A pre-release goes the same way as a release. `python3 platforms/build.py TARGET --version X.Y.Z` makes the files for one platform in `dist/`, on a Mac also `macos`, for a pre-release with `X.Y.Z-beta.N`. The same source gives the same file. The names of the files, and of the program in each of them, stay as they are, because the versions before look for them. So does the start script for handhelds: an update from the game replaces the program alone.

1. Read what `python3 tools/changelog.py` prints and choose the increment using the policy above. Play these packages on real devices, a 4:3 and a 16:9 handheld and a phone: B strikes and A acts, pages take A and close with B, the glyphs are those of the buttons, Status comes and goes, L and R turn the pages, Pause holds the game, the CRT effect is there, Select and Start together end it, and **Options > Updates** gets an answer when the game was started as a player does it.
2. `python3 tools/changelog.py release X.Y.Z` moves the entries into `CHANGELOG.md`. Write the [page](releases/overview.md) with its pictures, both in one [pull request](../AGENTS.md#pull-requests-and-merging). CI builds all packages as version 0.0.0 and starts each one on its system. Only the one for the Switch has to be started by hand, in an emulator (`tests/platforms/switch.sh`), and Setup for Windows has to be seen in Wine (`setup.sh` beside it). The artifact `pictures-macos` shows the window in which a player finds the app.
3. Tag the merge commit `vX.Y.Z` or `vX.Y.Z-beta.N` once publication is authorized, and push the tag. CI takes it only from `main` and with an entry in the changelog. It makes and starts all packages again with that version, lets the version before bring itself up to date on Linux and on a handheld's processor, signs the app and leaves everything with its checksums (`SHA256SUMS.txt`) as the artifact `release-TAG` for 14 days. If GitHub had no Mac, "Re-run failed jobs" tries again, for up to a week. Nobody has to wait for `mac-arm`, which only looks whether the app starts on the other kind of Mac. When all packages could be made, but one of them did not start as it should, the artifact is there too: the run is red, and a warning in it names the trial. Find out why and try the same package yourself before you publish it. The tag only stays if the reason lies in the trial. Nothing is published. `gh workflow run files.yml -f run=NUMBER` makes the artifact once more, from the packages of that run.
4. Bring a device with the version before up to date with these files, the app installed over it, the ZIP unpacked over the folder of a handheld. Players and adventures have to be there.
5. Run the Website workflow by hand on `main`. It builds the version for the browser and puts it online [in `play/`](#github-pages). This comes first, because as soon as GitHub lists a version, the game in the browser asks its player to reload the page for it.
6. Publish the GitHub release by hand with all files of the artifact, the title `TAG: a few words` and the text that `python3 tools/release_notes.py TAG` prints, a pre-release with `gh release create TAG --prerelease --latest=false`. Handhelds and PCs find it from then on.
7. Look at the home page as a visitor finds it: `node tests/platforms/website.mjs ADDRESS OUT` chooses every system there, compares the file behind the button and asks for all that the page names. The Website workflow does it, too, but before there is a release with the new files.

**Catalogs.** Recompa takes a repository with the topic `recompa` whose latest release has an app with `assets/recompa.json` in it ([its guide](https://recompa.app/sdk/)). The app has that file. The topic is not set, that is for the owner to decide. RecompLauncher reads `recomplauncher.json` in the files for Windows and Linux ([its page for developers](https://github.com/elripalda/RecompLauncher/blob/main/docs/DEVELOPERS.md)).

**Once, with `v3.0.0`:** `releases/latest` is version 2.2.4 until then. Afterwards the home page and `README.md` no longer speak of pre-releases.
