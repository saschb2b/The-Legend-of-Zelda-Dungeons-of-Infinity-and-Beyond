# The patch

What players have installed today, up to version 2.2.x, is a patch for PortMaster's **1.1.6 GameMaker VM** build of the game, with selected 1.2.x backports, for ROCKNIX handhelds with 4:3, 16:9 and other screens. The reference devices are the Retroid Nova (1280×960) and Retroid Pocket Flip 2 (1920×1080). Patch release numbers are independent of the original game's versions. The browser, Android, desktop and Switch versions run the same patched game with the PC player gmRunner.

The new engine takes the place of all of this with version 3.0.0. Until then the website and what most players have come from here, and these rules hold for `src/`, `installer/`, `assets/`, the device tests, the builds with gmRunner, work on devices and releases. [AGENTS.md](../AGENTS.md) holds here, too. Afterwards this document goes.

Use Linux x86-64 and Python 3.11 or newer for builds. `build.py` downloads and verifies the pinned upstream package and UndertaleModTool CLI. The installer uses Python's standard library. Release packaging also needs `requirements-build.txt`.

| Task | Source of truth |
| --- | --- |
| Player experience, controls and installation | [README.md](../README.md) |
| Builds, running the game on this PC, device tests, captures and releases | [TESTING.md](TESTING.md) |
| Backport coverage, recovered behavior and deliberate adaptations | [BACKPORTS.md](BACKPORTS.md) |
| Shipped changes and release notes | [CHANGELOG.md](../CHANGELOG.md), [docs/releases/](releases/overview.md) |
| CRT provenance and tuning | [src/shaders/README.md](../src/shaders/README.md) |

## Layout

| Path | Contents |
| --- | --- |
| `build.py`, `package_release.py` | Build, verification and release packaging entry points |
| `src/apply.csx` | Compiler entry script; loads `content.csx`, `context.csx` and `arcade.csx` beside it |
| `src/data/` | Guarded upstream edits and recovered data: `backports.json`, `dungeon_fixes.json`, `content_1_2_1.json` |
| `src/gml/render/` | World composition, HUD and CRT: `composite.gml`, `hud.gml`, `crt.gml` |
| `src/gml/input/` | Bindings, glyphs and contextual hints: `controls.gml` |
| `src/gml/menus/` | Title-to-game flow, Options, updates and challenges: `adventure.gml`, `profiles.gml`, `options.gml`, `pause_cancel.gml`, `updates.gml`, `challenge_menu.gml` |
| `src/gml/inventory/` | Inventory behavior and presentation |
| `src/gml/gameplay/` | Combat and challenges: `sword.gml`, `gems.gml`, `challenges.gml`, `wallmaster_*.gml` |
| `src/gml/arcade/` | Village minigames, imported by `src/arcade.csx` |
| `src/shaders/` | CRT-Lottes port and its provenance |
| `assets/` | Imported art: controller glyphs, arcade resources, recovered content art |
| `installer/` | Everything the patch installer ships beside the player README and the `LICENSE`: `install.py`, `updater.py`, `controller.py`, launchers, `gameinfo.xml`, `manifest.json`, `patches/game.droid.bsdiff` |
| `platforms/` | All but `build.py`, `docker/` and `handheld/` builds today's versions with gmRunner |
| `tests/` | `host/` and `platforms/` Python tests, `build/verify.csx` compiled-game checks, `device/` runner, harness, feature suites and screenshot modes |
| `tools/patch/` | `doi.py` runs the patched game on this PC, also as the MCP server `patch` with the tools `shot`, `play` and `test`; `stage.gml` holds its staging commands. `repack.py` makes a local patched port |

`src/apply.csx` imports patch fragments into named GameMaker events. Treat `.gml` files as injected code: understand their event, instance scope and execution order before editing. Paths in the `.csx` scripts are relative to the repository root, where `build.py` runs the compiler.

## Implementation rules

- Make durable changes in tracked patch sources. Rebuild from the pinned original. Editing `.build/patched.droid` alone is not a reproducible fix.
- Keep replacement anchors exact and unique. A missing or repeated anchor must fail the build. Do not bypass hash or structural checks to make an edit compile.
- Preserve the GameMaker serialization version and FUNC locals-table handling unless deliberately changing the supported runtime.
- Use `build.py` for compilation. The CLI can exit successfully after a script error. Require completion markers and output verification.
- Inspect every caller before changing a shared GML function. Check object inheritance, constructor fields, instance lifetime and cleanup paths.
- Do not assume every caller has an item `Class` field. `Item_SetIndex` also serves Kinstone pedestals. Keep candle-specific behavior scoped to candles.
- Put behavior changes in Step events or shared state functions. Draw calls and contextual-hint queries must not advance gameplay or consume input.
- Restore shader, texture-filtering, blend, alpha and alignment state after drawing when the code changes them.
- Preserve saved item identities, inventory quantities and overflow access. Format changes need migration, save/load tests and installer backup coverage.

## Presentation

The decisions on controls and pages in the guide (`python3 tools/guide.py decisions`) hold here as well. The patch has the flat view only, so these hold for it besides:

- Place action hints at the bottom right, label before glyph. A precedes B Close. Keep L/R beside page headings and reserve space for the longest label.
- Size gameplay, inventory, map and arcade prompts from `NovaHUDLayout`. Anchor footer rows to its `right`, `footer_y` and `footer_width`. Keep page glyphs beside their headings on whole screen pixels. Title and adventure menus use their own scale. Place new gameplay overlays from the layout's `world_left`, `world_top`, `world_width` and `world_height`, never from the full screen.
- The Options screen is `src/gml/menus/options.gml`, for the adventure and pause menus. Settings explain themselves below the list. Nested pages keep the tab strip and name their parents in the header breadcrumb. Pause draws the screen after the CRT pass.
- New adventure is `src/gml/menus/setup.gml`. Its setups are plain numbers because ini values cannot hold JSON. Player cards and Details live in `src/gml/menus/players.gml`. Keep setup within one active frame.
- The pause menu (`src/gml/menus/pause.gml`, input in `pause_cancel.gml`) draws after the CRT pass on an offscreen canvas with separate alpha blending. Gameplay cannot use `global.CharacterSprites`, which the title menu frees; use `global.NovaCharacterDraw`.
- Keep the centered title logo, then transition to the adventure menu.
- Match the game's existing fonts, sprites and window frames. Use original artwork for backports and record its provenance. Distinguish recovered behavior from patch adaptations.
- `NovaWorldRect` centers the playfield with black borders. Render the HUD separately at an integer scale with square pixels, 3× on the Nova and 4× at 1080p.
- Where the side borders fit the original 72-pixel Status panels at 2× or more (`layout.docked`), dock the panels there at a whole-number scale and default Status to open. Otherwise they open over the playfield. Status hides the interaction hint only when it covers the playfield (`NovaStatusCovers`).
- Start screens follow the display between 4:3 and 16:9. The title view widens from 300×225 to the original 400×225; menus keep their 400-unit column and `global.NovaMenuInset` extends the landscape and footer to the edges.
- Render HUD and gameplay hints after the world CRT pass.

## Verification

| Change | Required checks |
| --- | --- |
| Python, installer, updater or controller adapter | `python3 -m unittest discover -v` |
| Shell launchers | `bash -n installer/*.sh`, plus affected installation or device behavior |
| GML, shader, resource import or patch data | Unit suite, `python3 tools/patch/doi.py test`, a look at each changed screen with `tools/patch/doi.py shot` at 1280x960 and 1920x1080, then affected device cases |
| Release package | Full suite on devices and `python3 build.py --check-release --runtime-tests` after packaging |

`--check-release` compares the checked-in release delta with a clean source build. During development, use `--runtime-tests`, which `tools/patch/doi.py` runs whenever a source changed. Repackage before checking a changed release delta.

For regressions, add a device test (a `Test` in the feature's suite under `tests/device/suites/`) that fails through the affected game event, then verify the fix and neighboring behavior. A floor-generation fix needs actual generation and transition coverage. Test cancellation, remapping, save/load or vanished instances when the change affects those paths.

GitHub CI runs the host tests, then the device suite in gmRunner, the PC player that `tools/patch/doi.py` uses. CI **does not execute the handheld's runtime** and cannot prove its GPU shader support, physical button mapping or visual quality. Report those limits if device validation is unavailable.

## Device work and crash investigation

Use an authenticated SSH key or existing control socket. Keep device addresses and credentials in local session context, not in a file of this repository.

```sh
python3 build.py --runtime-tests
python3 tests/device/run_device.py root@your-device.local \
  --control-path /path/to/socket \
  --report-dir .build/device-results
```

Confirm the device is idle before testing or replacing files. Do not terminate a player's active run to make room for tests. The runner checks EmulationStation's `runningGame` endpoint and creates a disposable installation with fresh saves.

- Production lives in `/storage/roms/ports/zeldadoi-beyond` (`zeldadoi-43` before 2.0.0; the installer migrates it). Game code is `assets/game.droid` inside `zeldadoi.port`.
- Preserve `savedata/` and `save-backups/`. Verify save hashes around deployment. Install only the verified production build, never an instrumented test or village-preview build.
- After a crash, preserve `log.txt` and the relevant saves locally before relaunching. Read the first error and call chain before attributing it to the latest visible change.
- Reproduce with isolated fixtures or a private copy of the affected save. Keep the regression report and crash log under ignored `.build/`.
- Before a test fixture generates another floor, activate all instances so `Dungeon_Clear` can remove dormant enemies. Follow normal floor travel's cleanup sequence.
- Use `--capture`, `--capture-context`, `--capture-arcade`, `--capture-profiles` or `--capture-updates` for the relevant screen. Inspect captures for clipping, spacing and incomplete frames.
- Remote screenshots can omit parts of a frame. Recheck on the physical screen before treating that artifact as a rendering defect.

Use the cleanup and playable-village instructions in [TESTING.md](TESTING.md) for interrupted runs or manual minigame testing. Keep user playtesting separate from production saves.

## Releases and documentation

Each change has its entry in [changelog.d/](../changelog.d/README.md). Use patch versions for fixes and refinements, and minor versions for substantial gameplay additions. Avoid a release for every individual adjustment.

When the user requests or has already authorized publication, follow [the release procedure](TESTING.md#release-procedure). Finish the build, device checks and package verification before tagging.

- Generate `installer/manifest.json` and the binary delta with `package_release.py`. Do not hand-edit their hashes. Use an unused output filename.
- Publish only the patch installer ZIP and its SHA-256 checksum. Preserve the package allowlist and upstream hash checks. Never attach full games, runtimes or instrumented builds.
- Keep published tags and downloads immutable unless the user explicitly requests replacement. Normally, ship corrections as the next patch version.
- Commit source, tests, delta, manifest and release notes together. Require GitHub checks to pass before tagging.
- Write the [page of the release](releases/overview.md) from its entries, with any save implications. Do not claim complete 1.2.1 parity.
- Use authentic device captures for screenshots, with comparable states for before/after images. Pin release-note image links to the release tag.
- After publication, verify the download checksum, screenshot links and updater selection from the preceding version.

Keep the README focused on the player: presentation, installation and controls before technical detail. Update the backport audit when coverage or provenance changes. Keep private device history and other installed games out of public documentation.
