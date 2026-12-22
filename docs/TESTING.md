# Testing and releases

Testing has three layers. Each catches a different failure:

| Layer | Location | Runs on | Checks |
| --- | --- | --- | --- |
| Host | `tests/host/` | Python, no downloads | Controller mapping, the HD-2D room model (with a C compiler), BSDIFF decoding, checksums, interrupted downloads, save preservation, 4:3-edition migration, repeated installation, archive traversal, release contents, compiler failure detection, runner binary format, device report formatting |
| Build | `tests/build/verify.csx` | Linux x86-64 | Pinned upstream and compiler hashes, exact patch anchors, GML compilation, compiled room and code invariants, production/test separation, release delta equality, installation of the real package |
| Device | `tests/device/` | This PC and CI; ROCKNIX device (Nova 4:3, Flip 2 16:9) | Real game events: menus, combat, movement, inventory and saves, HUD and screen layouts, CRT, shops, interaction hints, arcade, floor travel |

```text
tests/
├── host/              Python unit and integration tests (test_*.py)
├── build/verify.csx   static checks on the compiled game
└── device/
    ├── run_device.py  runner: installs a disposable copy, launches it, collects the report
    ├── harness/       framework.gml, sequencer.gml, inject.csx
    ├── suites/        one file per feature area
    ├── captures/      screenshot modes
    └── run_village.py, village.csx   playable village preview (manual)
```

## Local and CI checks

From the repository root:

```sh
python3 -m unittest discover -v
python3 build.py --runtime-tests
python3 tools/doi.py test
bash -n installer/*.sh
```

The host suite uses temporary synthetic archives and needs no game files or third-party packages. CI runs it on Python 3.11 and 3.14. The build job uses Python 3.12 on Ubuntu 24.04. `CI gate` passes only when all of these jobs have. The ruleset `main CI gate` requires it, so an [armed pull request](../AGENTS.md#pull-requests-and-merging) merges once it is green. Actions use full commit pins, read-only repository permissions, and timeouts. Dependabot checks action pins monthly.

`build.py` verifies every cached input before use. `--utmt /path/to/UndertaleModCli` and `--upstream-zip /path/to/zeldadoi.zip` can reuse local downloads. A custom compiler path bypasses the compiler archive download check. Use version 0.9.2.0.

The compiler can exit successfully after a script exception. The build requires completion markers and an output file, then reloads the result for structural checks. The original game's audio alignment warning requires the CLI's verbose flag. The patch pins serialization to the older runner's format and verifies that the FUNC chunk includes a locals-table count. The tool can otherwise misidentify the empty upstream table as newer alignment padding and produce a file that crashes at startup.

`--check-release` requires the checked-in delta to reconstruct exactly the bytes from the clean source build, and installs the release twice with the handheld player from `.build/portmaster/`. Branch and pull-request CI builds the source and that player and runs the device suite. Version-tag CI also checks the release delta and installer. The player's build has to give the same bytes everywhere, because the manifest records its hash. Before publishing a tag, run `python3 -m platforms.portmaster.build` and `python3 build.py --check-release --runtime-tests` locally. The build job uploads only `.build/build-report.json`. Stable tags also produce the [signed Android installer](#android-signing-in-github-actions). CI never uploads full games, runtimes, saves, or instrumented builds.

## Running the game on this PC

`tools/doi.py` runs the patched game in [our engine](../engine/BEYOND.md) without a window or a handheld. It first rebuilds whatever changed. Agents get the same commands as MCP tools through `.mcp.json`. Building the player needs CMake and SDL2 development files. Pictures need Pillow.

```sh
python3 tools/doi.py test --suite pause
python3 tools/doi.py shot options/display --screen 1920x1080
python3 tools/doi.py shot floor/3 --do "room boss; hold DOWN 40" --every 10
python3 tools/doi.py shot floor/8 --do "set global.NovaHDView=1; wait 60"
python3 tools/doi.py play kai --start castle --do "hold UP 60"
```

- `test` runs the [device suite](#device-suite) at 1280×960 and 1920×1080. It prints the totals and every failed check, and writes the reports to `.build/device-results/player-WIDTHxHEIGHT/`.
- `shot` starts a fresh game, goes to a screen and prints its state and the path of a picture. `--every N` makes a sheet with a picture every N frames.
- `play` keeps a game between calls and adds steps to it. `--undo` takes back the last ones.

`shot --help` lists the routes, which lead from power-on to a menu page, the castle or a floor. Add one to `ROUTES` when a new screen needs it. After a route, these steps run at 60 frames a second, separated by `;`.

| Step | Effect |
| --- | --- |
| `press A`, `press A 20` | Hold a button for 6 or 20 frames, then release it for 6 |
| `hold UP+B 30` | Hold buttons for 30 frames |
| `mash A 90` | Press a button again and again for 90 frames |
| `wait 60` | Wait for one second |
| `shot` | Add a picture of this moment to the sheet |
| `set oLink.x=120` | Set an object's variable to a number |
| `floor 3`, `room boss` | Take the stairs to a floor. Put Link in the boss room, the `start` room or a room number |
| `give hookshot`, `spawn oEnemy_Keese 48 0` | Give an item. Create an object at that distance from Link |

The same script and seed always play the same game, so `play` stores only the script. The last two rows are commands of `oNovaStage` in `tools/stage.gml`. Only `stage.droid` contains this object, and packaging rejects it.

## Portable checks

The [platform guide](PLATFORMS.md) lists local builds and their verification limits. All of them compile [engine/](../engine/BEYOND.md). Portable builds use the **checked-in installer delta**. Rebuilding the PortMaster sources alone does not update the portable game. Keep exports under `.build/` and out of release artifacts.

After the normal build, with CMake, SDL2 development files and a JDK on PATH, run the following.

```sh
python3 -m platforms.build_runner
python3 -m tests.portable.check
```

The check uses the verified `.build/port.zip`, checks that RecompLauncher requests no files and starts a fresh adventure in the Linux runner. It compares the player position against controller holds, releases, a reversal and both camera draws in the opening rain. Hold Up against the first trees, slide to Up-Right and then back to Up. Link should stay visible without jumping or moving through walls. It also checks the number of shader changes to catch regressions in rain batching. It then enters the castle with three seeds and requires the fade-in to finish, because an error while building a floor leaves only the HUD on a black screen. gmRunner stops at 512 nested calls, so game code must not recurse once per tile. Five virtual controllers with real vendor and product IDs then have to pass the title with A and report ZR, because the game's Input library picks a button layout by ID. A controller without an ID does not cover this. It also verifies the mobile save name and compares the Android first install and offline update against the Python export. CI runs this headless check alongside the compiler checks. No device is involved.

When taking changes from gmRunner into `engine/`, keep GameMaker's measured rules in [BEYOND.md](../engine/BEYOND.md#gamemakers-rules), the VM variable import, the drawing grid and the save folder derived from `GEN8.name`. The conversion in `platforms/gmrunner.py` applies only after both patch and original have passed verification. Keep the depth event guard. Test a new game, movement, inventory, a Save Tent and a fresh launch on each target. On the web, verify all shaders compile and inspect site storage after reloading. On Switch, verify A and B on hardware.

### Comparing engine changes

Moving a script to C or changing the engine must not change the game. Keep a copy of the player from before the change and let both play the same tour through a floor.

```sh
python3 -m tests.portable.compare path/to/old/gmrunner --floor 1 --floor 8
python3 -m tests.portable.compare path/to/old/gmrunner --floor 1 --floor 8 --hd2d
```

It compares the state of every object and the pictures of all rooms and keeps both versions in `.build/compare`. Add `--other-game` with the `tour.droid` of another source tree when the scripts differ too. Sounds end in real time, so leave them out of any comparison of your own. This proves the picture, not the speed. Measure that on the device.

### GitHub Pages

The Website workflow tests changes to the site on pull requests. A push to `main` or a manual run on `main` builds and publishes the site through the `github-pages` environment. No signing secrets or release tag are needed. GitHub Pages must use GitHub Actions as its source.

With Docker, Emscripten 6.0.10, CMake, Python 3.11+, Node 22+ and Chrome available, reproduce the checks in a clean checkout.

```sh
python3 -m platforms.web.build .build/pages-player
python3 -m platforms.switch
python3 -m platforms.web.site
python3 portable.py web --upstream-zip .build/port.zip --output .build/web-game
node tests/portable/web.cjs
google-chrome --headless --disable-gpu --dump-dom "file://$PWD/tests/portable/touch.html" | grep 'data-result="passed"'
```

Upload only `.build/pages`. The site builder stages an explicit list of assets, the desktop patch launcher, the WebAssembly player and Switch launcher with corresponding source and notices, and a compressed patch. The original ZIP, extracted game and Python reference export stay outside this directory.

The player downloads two parts from the pinned PortMaster source commit because the release ZIP redirect does not allow cross-origin fetches. Update the source alongside any upstream version change. The check verifies browser access headers, compares both paths against the reference export and tests damaged input. The Chrome check exercises input switching, short taps, diagonals, multiple fingers and interrupted touches.

In a fresh browser profile, record startup in the Performance panel. The page should repaint throughout the download, patch and first room. Test both the JSPI player and the Asyncify fallback in a browser without JSPI. Check a second launch with the original download cached, then launch the installed web app offline. Confirm it opens directly with its saves. Test touch vibration and controller rumble separately. Losing health, a shield block, a filled large chest and a boss crystal should pulse. Walking, ordinary sword swings and empty chests should stay silent. Verify the Audio preview and zero setting.

On a phone, verify fullscreen entry from Start game, exit and re-entry from the corners button, and normal play when fullscreen is unavailable. Try moving and swinging together. Check the translucent controls in landscape, rotate to portrait and verify that the entire game is above the controls. Press a key while moving and check that movement stops. Tap to restore the controls. Connect a controller, press a button so the browser can detect it and check that the controls stay hidden until disconnection.

### Android app

Use Linux x86-64, JDK 17+, CMake, Ninja, Google Chrome, Android SDK 36.1 with build tools 36.0.0, and NDK 28.2.13676358. Set `ANDROID_HOME` and optionally `ANDROID_NDK_HOME`. Run `python3 -m platforms.android.build --platform android-36.1 --upstream-zip .build/port.zip`. [The native build](../platforms/android/player.py) compiles [engine/](../engine/BEYOND.md) with verified [SDL 2.32.10 source](https://github.com/libsdl-org/SDL/releases/tag/release-2.32.10). The Android player is based on gmRunner under GPL v3 or later. Chrome renders the same CSS and Kenney glyphs as the web player into a single transparent texture at build time. Check the idle and pressed D-pad, A/B positions and Status toggle on the opening path. The APK includes notices under `assets/licenses`. No original game is included.

Check the full launcher label, signature and 16 KiB alignment. On a fresh install, try offline first and confirm retry works. Launch online without touching any buttons and wait for the title. Start an adventure, walk into the first trees and slide diagonally. Close and relaunch offline. Check vibration preview, device rotation, backgrounding and controller input. Install an update in place. Verify that app saves survive and no shared-storage permissions or file pickers appear.

The debug key stays in that folder. For an authorized release build, use `--keystore /private/path/key.jks --alias beyond` and provide `BEYOND_STORE_PASSWORD` through the environment. Always use the same release certificate. The embedded [Recompa manifest](https://recompa.app/sdk/) matches only `doi-beyond-installer.apk`. Catalog discovery also requires the repository topic and an eligible published release. The [RecompLauncher manifest](https://github.com/elripalda/RecompLauncher/blob/main/docs/DEVELOPERS.md) ships inside the local desktop ZIP. No catalog submission or additional publication is part of the PortMaster release procedure.

### Android signing in GitHub Actions

On a new stable `vX.Y.Z` tag push, **Patch checks** runs `android-release` after the host and build jobs pass. The commit must be on `main` and the tag must match the installer manifest. Pull requests, branch pushes, prerelease tags and manual checks skip signing.

The job prepares an unsigned release build before the signing step receives the two repository secrets. `ANDROID_KEYSTORE_BASE64` holds the base64-encoded PKCS12 keystore with alias `beyond`. `ANDROID_KEYSTORE_PASSWORD` unlocks the keystore and key. Keep a separate backup. A missing or invalid secret fails the job. The temporary keystore is removed on exit.

After signature verification, the `android-installer-vX.Y.Z` Actions artifact holds only `doi-beyond-installer.apk` and `doi-beyond-installer.apk.sha256` for 14 days. The job has read-only repository permissions and leaves GitHub Releases and catalog listings unchanged.

## Device suite

### Running it on a device

[On this PC](#running-the-game-on-this-pc), `tools/doi.py test` runs the same suite. For a device, close any running game first. It needs SSH access with a key or an existing control socket. The runner contains no credentials.

```sh
python3 build.py --runtime-tests
python3 -m platforms.portmaster.build
python3 tests/device/run_device.py root@your-device.local --control-path /path/to/socket
```

The runner sends a complete disposable installation to `/storage/.cache/`, with the player from `platforms.portmaster.build`, fresh saves and a temporary Ports launcher, launches it through EmulationStation, collects the report, removes the installation and checks that production save hashes are unchanged. It never switches the production game to a test build. If SSH disconnects before cleanup, remove the reported `doi-harness-*` directory and matching `DOI Harness *.sh` launcher after closing the test game.

It prints one line per suite and every failed test with its failed checks, and writes `report.json`, `junit.xml` and `game.log` to `--report-dir` (default `.build/device-results`). Other options:

| Option | Effect |
| --- | --- |
| `--suite WORD` | Runs only suites whose name contains the word; repeatable. The title and menu-exit suites always run because later contexts depend on them. |
| `--capture`, `--capture-profiles`, `--capture-updates`, `--capture-context`, `--capture-arcade` | Screenshot modes, see below |
| `--patch-version X.Y.Z` | Bundles a version file with the test game, as the installer does, so screenshots show a release version instead of `dev` |
| `--game PATH` | Another instrumented build, such as the baseline |

Inspect `game.log` even when every test passes. The report verifies the tests, not a clean shutdown.

### Structure

The instrumented build adds one object, `oNovaTests`. `inject.csx` concatenates the framework, every suite file in run order and the screenshot modes into its Create event, and the sequencer into its Step event. It fails the build when a suite file is missing from the run order. Only `runtime-tests.droid` and `runtime-baseline.droid` contain this object and the input substitution; packaging rejects both.

The framework follows the usual xUnit shape:

- A **suite** covers one feature area and names the game context it needs: `title`, `menu`, `menu-exit`, `gameplay`, or `travel` for multi-frame tests after gameplay.
- A **test** checks one behaviour and is named as a sentence ("closing rename discards the draft"). Table-driven tests loop over their cases inside one test and name the row in each check.
- A **check** is one expectation. A test passes when all its checks pass; a test without checks fails.
- `BeforeAll` arranges state a whole suite needs. Exceptions fail the current test, or the suite setup, and the run continues.
- `AsyncTest(name, start, step)` runs `step` every frame until it returns true.

The sequencer moves the game through the title, the adventure menu, back to the title, into a dungeon, and through floor and arcade travel. At each stage it runs the suites registered for that phase in file order.

The suites call compiled game events directly. `PressEvent` substitutes input at the input-query boundary, so a test presses Confirm by running the target's real Step event. Tests create real enemies, pots, chests, merchants and machines, and they check projectiles, timers, inventory, saves and menu state.

### Writing a test

Add it to the suite file for its feature, or create `tests/device/suites/<area>.gml` and add the name to the run order in `inject.csx`. Keep each test independent: create the instances it needs, destroy them, and restore any global it changes. GML methods do not capture locals, so tests share state only through instance variables with a suite prefix or through `BeforeAll`. Keep helper fixtures as named functions at the top of the file.

```gml
Suite("Pause menu", "gameplay", function() {
    Test("every close input resumes", function() {
        var pause = PauseOpen();
        PausePress(pause, "escape");
        Check("Escape resumes from the pause list", pause.Close && !pause.Quitting);
        PauseClose(pause);
    });
});
```

For a regression, add a test that fails through the affected game event before the fix.

### Coverage

| File | Suites | Covers |
| --- | --- | --- |
| `title.gml` | Title screen, Adventure menu exit | Title skip option, version label, shape of the adventure menu, Escape back to the title |
| `menus.gml` | Adventure menu navigation | Close, Back and Escape on every page; drafts, delete default, binding scans |
| `setup.gml` | Challenges, New adventure setup | Presets, custom mixes, Random, remembered setups, damaged records, layout and footers |
| `profiles.gml` | Player profiles, Players screen | Continue, partial hearts, player switching, rename, 64-bit play times, last-played dates, Cancel-first delete |
| `updates.gml` | Updates | Update states, stale responses, confirmation, cancellation, retry, restart, window bounds; the network worker is disabled |
| `options.gml` | Options | Tabs, toggles, device settings (including square pixels and integer scaling), volume, Defaults, remapping with swaps, Reset, timeout, Restore all, About, layout |
| `backports.gml` | Kinstones, Backported fixes, Progression, Floor travel | Upstream fixes, Moon Pearl, Treeman, Red Armos, Zora, templates, keys, rods; the floor 2-to-3 staircase through generation with both orientations and CRT settings |
| `movement.gml` | Movement and facing | Eight-frame SNES distances (12 px straight, 8 per diagonal axis walking; 10 and 6.5 carrying or sword-ready), the reconstructed [SNES facing routine](https://github.com/snesrev/zelda3/blob/fbbb3f967a51fafe642e6140d0753979e73b4090/src/player.c#L5932-L5967) with eight seeds, strafe, doorways, corner assistance, knockback, falls, wall sliding |
| `pause.gml` | Pause menu | Rows, Options and Controls under Paused, Cancel-first quits, Save Tent warning, run summary, every resume input |
| `enemies.gml` | Enemy status guards | Medusa, cannon and Pikit while frozen, stoned, paused or protected |
| `inventory.gml` | Inventory, Sword charge | Candle and lamp, gear slots, bags, overflow, migration, save/load; poke, spin readiness at exactly 48 updates, pause, falls, pots |
| `content.gml` | Recovered 1.2.1 items, Challenge effects, Wall Master | Gem recipes, Topaz save/load, challenge limits and legacy saves, Wall Master behaviour |
| `controls.gml` | Controller bindings, Inventory controls, Map controls | Nintendo A/B, remapped glyphs, keyboard keycaps, old profiles, inventory footers and paging, map dismissal |
| `hud.gml` | HUD scaling, Screen shapes, HUD visibility | Integer HUD pixels at eight resolutions, 4:3 playfield on 4:3, 16:9, 3:2, 5:3, 1:1 and 1440p screens, docked panels, square pixels, integer scaling, HUD through room transitions |
| `crt.gml` | CRT shader, CRT image, CRT performance | Compilation, black level, neutral grays, bloom, native-pixel sampling, stable phosphors, fallback, restored graphics state; frame times with CRT off and on |
| `shop.gml` | Shop | Closing every choice without buying, item information, insufficient funds, single charge on Buy |
| `context.gml` | Interaction hints, Interaction hint motion | Talk, Open, Lift, Throw, Read and Inspect against the real Interact result; read-only queries; 120 ms entrance, 100 ms exit and label changes at 30, 60 and 120 Hz |
| `arcade.gml` | Arcade slot machine, Arcade claw machine, Arcade doorways | Every slot roll, stakes and payouts, reel rendering against 1.2.1, wallet caps; claw pools, payment and refunds; walking through both doors; Link in front of a machine behind him |

The build verifier covers what needs no device: that prompts use the HUD layout, the HUD follows world scaling and restores filtering, the compositor draws into the playfield rectangle, the sword indicator uses the attack's readiness function, the interaction query stays read-only, and start screens size their views from the window.

### Screenshots

Screenshot modes run after the tests and report under the Screenshots suite. Menu modes take three consecutive samples, because remote captures can omit parts of a frame.

| Option | Captures |
| --- | --- |
| `--capture-profiles` | Adventure menu, setup, challenges, players, Details, Rename, the delete dialog, Options tabs including About, the Defaults dialog, gamepad and keyboard remapping, a remap in progress, Credits |
| `--capture-updates` | Update available and update error |
| `--capture` | Both of the above, then every inventory page, item actions and information, keyboard prompts, CRT, overflow and curse text, the map, the pause menu and its quit dialog, pause Options over the CRT, Status in four variants and the Status panels (docked on wide screens) |
| `--capture-context` | Talk, Open, Lift, a remapped button, the keyboard, and 96 motion frames at simulated 60 Hz |
| `--capture-arcade` | Pub, slot, claw and prize screens |

Review captures for clipping, overlap, spacing and incomplete frames on both a 4:3 and a 16:9 device. For inventory prompts, Close must keep its position and shoulder hints must stay fixed across all page titles, following [XAG 112's guidance on consistent prompt locations](https://learn.microsoft.com/en-us/xbox/accessibility/xbox-accessibility-guidelines/112). Remote screenshots can omit parts of a frame; recheck on the physical screen before treating that as a rendering defect.

### Baseline and limits

To show that the tests catch the original regressions:

```sh
python3 tests/device/run_device.py root@your-device.local \
  --game .build/runtime-baseline.droid \
  --report-dir .build/baseline-results
```

The baseline contains the unpatched 1.1.6 game with the same harness. It must fail on the behaviours the patch adds; review each failed test. Some original bugs end the run before the report completes; keep the partial report and the error in `game.log`. A launch error does not prove coverage.

CI runs the device suite at both screen sizes with software rendering. The handheld has its own GPU driver, which CI cannot execute. On this PC the engine's clock advances exactly 1/60 second per frame, so the CRT frame-rate check always passes there and only a device measures it. Before a release, run the suite on a 4:3 and a 16:9 device. Injected input does not verify physical controller mapping, rendering quality, audio, or an entire generated dungeon run, so also check on the device: B swings the sword, A interacts, menus confirm with A and close with B, the glyphs match the buttons that trigger them, Status toggling, shoulder paging, item actions, the pause layout, CRT mode, all three challenge pages, and Select + Start. Verify **Options > Updates** through the real launcher, and check the live release service separately; the updater downloads and verifies while the game runs, installs after it exits, and logs to `zeldadoi-beyond/update.log`.

## Playable village test

After a clean build, this command leaves a separate **DOI Village Test** entry in Ports and launches it:

```sh
python3 tests/device/run_village.py root@your-device.local --control-path /path/to/socket
```

The test starts outside the village arcade with 500 rupees and normal physical controls.

1. Walk through the entrance so the game records the return doorway.
2. Face the CLAW cabinet and press A. Move left/right and grab with A.
3. Leave the arcade and enter the pub to try Mothula's Money. Change bets with L/R.
4. Check both entrances and exits, repeated plays, insufficient funds, prize collection, audio, and B to close.

The slot rendering checks compare pixels before the CRT pass: title font and baseline, Bet/Spin buttons, payout suffixes, payline markers and reel-strip wrapping. They also require the CRT shader to compile on the device and produce a dark border with filtered interior pixels. Compare the final capture with the original 1.2.1 screen; a passing economy test does not establish visual parity.

Each launch starts a fresh village adventure in an isolated save directory. The script checks production save and backup hashes, disables the updater worker, and records the test paths in `.build/village-preview.json`. After closing the test, remove its `DOI Village Test.sh` launcher and the recorded `doi-village-*` directory. The build and release packager reject the preview object in production binaries.

## Versioning and release cadence

Use [SemVer-style](https://semver.org/spec/v2.0.0.html) version numbers for the patch, independently of the upstream game. Compatibility means existing installations can update and load saves, including through documented automatic migrations.

| Increment | Use for |
| --- | --- |
| Patch (`x.y.Z`) | Bug fixes and refinements to existing layout, controls, or installation |
| Minor (`x.Y.0`) | A planned batch of new gameplay features, modes, or substantial backports |
| Major (`X.0.0`) | Changes that break the documented installation or save compatibility contract |

Batch related work under **Unreleased** in [CHANGELOG.md](../CHANGELOG.md). A completed task, commit, or test run does not require a release. Publish routine fixes together after the batch passes verification. Publish a separate hotfix when an existing release has a serious crash, save, or installation problem.

Keep work-in-progress builds local. For shared testing, use a GitHub draft or an `-rc.N` prerelease for the intended version. Promote a tested batch to stable once it is ready. Documentation, release-note corrections, tests, and CI maintenance alone do not need an installer release or a version bump.

Published tags, version numbers, archives, and checksums stay unchanged. Correct release titles or notes when needed, without replacing their downloads. The next version describes the actual shipped changes, not the amount of development activity.

Follow [Keep a Changelog](https://keepachangelog.com/en/1.1.0/) for release notes. `CHANGELOG.md` is the source for GitHub release bodies. Each entry lists only changes since the preceding release, grouped under Added, Changed, or Fixed when useful. Omit empty groups and cumulative feature lists. Include save-migration details, known limitations introduced by the release, and a comparison link. Link to the installation guide instead of repeating it in every entry.

Use the title `vX.Y.Z: Short description` and copy that version's changelog section into the GitHub release body. Do not generate player-facing notes from raw commit subjects. Check the wording against the actual tag diff before publishing.

## Release procedure

1. Review the Unreleased changes, choose the increment using the policy above, and run unit tests, `python3 build.py --runtime-tests` and `python3 tools/doi.py test`.
2. Build the handheld player with `python3 -m platforms.portmaster.build`. Run the device suite on a 4:3 device (Nova) and a 16:9 device (Flip 2) and inspect any failures. Complete the physical-control and visual checks above.
3. Create the delta and the installer with that player, an unused version and an unused output filename:

   ```sh
   read -r -p 'New patch version (without v): ' release_version
   python3 -m venv .build/patchenv
   .build/patchenv/bin/pip install -r requirements-build.txt
   .build/patchenv/bin/python package_release.py \
     --original-game .build/game.droid \
     --patched-game .build/patched.droid \
     --version "$release_version" \
     --output "dist/Dungeons-of-Infinity-and-Beyond-v${release_version}-Patch-Installer.zip"
   python3 build.py --check-release --runtime-tests
   ```

4. Move the shipped changelog entries from Unreleased to the chosen version, with the release date and comparison link.
5. Commit the source, tests, binary delta, manifest, and changelog together in one [pull request](../AGENTS.md#pull-requests-and-merging). Arm it once publication is authorized, because the browser player uses the new patch once it is on `main`. Tag the merge commit after the GitHub checks pass.
6. Publish the matching changelog section, installer ZIP, and SHA-256 checksum. Never attach `.droid`, `.port`, `.build/`, test reports containing device data, or upstream downloads.

`package_release.py` writes a fixed allowlist of installer files with stable ZIP timestamps. It verifies binary-patch reconstruction and refuses an existing output filename. `installer/manifest.json` records the hashes of the original game, the patched game, the delta, the player and the upstream archive. The installer holds the player and its licences, whose source is the release's own tag.
