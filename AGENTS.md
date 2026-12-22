# AGENTS.md

## Project and scope

Dungeons of Infinity and Beyond (the 4:3 edition before 2.0.0) is a patch and our own player for ROCKNIX handhelds with 4:3, 16:9 and other screens, phones, browsers, Switch and PCs. The reference devices are the Retroid Nova (1280×960) and Retroid Pocket Flip 2 (1920×1080). The base is PortMaster's **1.1.6 GameMaker VM** build, with selected 1.2.x backports. Patch release numbers are independent of the original game's versions.

Use Linux x86-64 and Python 3.11 or newer for builds. `build.py` downloads and verifies the pinned upstream package and UndertaleModTool CLI. The installer uses Python's standard library. Release packaging also needs `requirements-build.txt`.

Work through to the merge without asking. Every finished change ends as an [armed pull request](#pull-requests-and-merging).

Work from this repository's root. Check `git status` before editing and preserve unrelated changes. Keep generated games, decompilation dumps, saves, credentials and device logs out of commits and releases. Executables stay out of commits, and releases contain only our own player.

## Read before changing

| Task | Source of truth |
| --- | --- |
| Player experience, controls and installation | [README.md](README.md) |
| Builds, running the game on this PC, device tests, captures and releases | [docs/TESTING.md](docs/TESTING.md) |
| Backport coverage, recovered behavior and deliberate adaptations | [docs/BACKPORTS.md](docs/BACKPORTS.md) |
| Shipped changes and release notes | [CHANGELOG.md](CHANGELOG.md) |
| CRT provenance and tuning | [src/shaders/README.md](src/shaders/README.md) |
| Our engine, its C interface and changes from gmRunner | [engine/BEYOND.md](engine/BEYOND.md) |

Read the relevant implementation too. If documentation disagrees with code, investigate the difference before repeating either claim.

## Repository layout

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
| `engine/` | The player for every system: our fork of gmRunner. This game's own C code is in `engine/game/` |
| `platforms/`, `portable.py` | Builds and packages for each system. `platforms/portmaster/` builds the player for ROCKNIX and PortMaster |
| `assets/` | Imported art: controller glyphs, arcade resources, recovered content art |
| `installer/` | Everything the patch installer ships beside the player README: `install.py`, `updater.py`, `controller.py`, launchers, `gameinfo.xml`, `manifest.json`, `patches/game.droid.bsdiff` |
| `tests/` | `host/` Python tests, `build/verify.csx` compiled-game checks, `device/` runner, harness, feature suites and screenshot modes; see [docs/TESTING.md](docs/TESTING.md) |
| `docs/` | Testing and release guide, backport audit, README screenshots |
| `tools/` | `doi.py` runs the game on this PC, also as the MCP tools `shot`, `play` and `test`; `stage.gml` holds its staging commands. `repack.py` makes a local patched port |

`src/apply.csx` imports patch fragments into named GameMaker events. Treat `.gml` files as injected code: understand their event, instance scope and execution order before editing. Paths in the `.csx` scripts are relative to the repository root, where `build.py` runs the compiler.

## Patch implementation rules

- Make durable changes in tracked patch sources. Rebuild from the pinned original. Editing `.build/patched.droid` alone is not a reproducible fix.
- Keep replacement anchors exact and unique. A missing or repeated anchor must fail the build. Do not bypass hash or structural checks to make an edit compile.
- Preserve the GameMaker serialization version and FUNC locals-table handling unless deliberately changing the supported runtime.
- Use `build.py` for compilation. The CLI can exit successfully after a script error. Require completion markers and output verification.
- The compiler turns the accessor `struct[$ name]` into an array access without any error. Use `variable_struct_get` and `variable_struct_set`.
- Inspect every caller before changing a shared GML function. Check object inheritance, constructor fields, instance lifetime and cleanup paths.
- Do not assume every caller has an item `Class` field. `Item_SetIndex` also serves Kinstone pedestals. Keep candle-specific behavior scoped to candles.
- Put behavior changes in Step events or shared state functions. Draw calls and contextual-hint queries must not advance gameplay or consume input.
- Restore shader, texture-filtering, blend, alpha and alignment state after drawing when the code changes them.
- Preserve saved item identities, inventory quantities and overflow access. Format changes need migration, save/load tests and installer backup coverage.

## Engine rules

- Move work out of GameMaker's script language into C under `engine/game/`, one script or event at a time. Reach the game only through `engine/game/engine.h`. Extend that interface before reaching around it.
- Keep a C version's result equal to the GML it replaces. Compare state and pictures of equal runs before removing or bypassing the original.
- Every released version runs this engine. The game was made in GameMaker, so keep the engine's numbers, texts, collisions, random numbers and event order equal to GameMaker's own player. `engine/BEYOND.md` lists the measured rules.
- Engine changes go into `engine/` itself. Platform scripts build it and must not patch its source.
- The engine is under the GNU GPL, version 3 or later, and so is all code linked into it. Keep notices and the source downloads complete, and list changes from gmRunner in `engine/BEYOND.md`.

## Controls and presentation

Preserve these decisions unless the requested change explicitly revises them:

- Nintendo button layout: **A interacts and confirms. B swings the sword and closes menus.** Shop entry uses A. B must close without submitting or buying.
- Menu Confirm, Back and Pause use the fixed verbs `nova_confirm`, `nova_back` and `menu_access`. Remapping gameplay actions must never move them. The remapper changes one action at a time, swaps on conflict and marks bindings that differ from `__input_config_verbs()`.
- Resolve prompts from the current action binding, including remapped controls and keyboard input. Keep physical controller translation separate from logical game actions.
- Use the checked-in **Kenney Nintendo Switch 2/Double** glyphs. Retain their filenames, checksums and license. Do not redraw or invent replacements.
- Place action hints at the bottom right, label before glyph. A precedes B Close. Keep L/R beside page headings and reserve space for the longest label.
- Size gameplay, inventory, map and arcade prompts from `NovaHUDLayout`. Anchor footer rows to its `right`, `footer_y` and `footer_width`. Keep page glyphs beside their headings on whole screen pixels. Title and adventure menus use their own scale. Place new gameplay overlays from the layout's `world_left`, `world_top`, `world_width` and `world_height`, never from the full screen.
- Keep one Options screen, `src/gml/menus/options.gml`, for the adventure and pause menus. Settings apply immediately and explain themselves below the list. Defaults restores one tab after confirmation. Nested pages keep the tab strip, name their parents in the header breadcrumb and label B as **Back**. Confirmations open as a dialog over the page they affect. Pause draws the screen after the CRT pass.
- Use **Status** for the collapsible HUD panels and **Close** for dismissal. Actions, Equip and Use have distinct meanings documented in the README.
- New adventure (`src/gml/menus/setup.gml`) keeps Begin one press away and explains the highlighted choice. Challenge presets are Hero's Path, Second Quest and Master Quest. Each player's last setup is stored as plain numbers under `[Setup]` in `nova-menu.ini`, because ini values cannot hold JSON. Last-played dates share that file under `[LastPlayed]`. Player cards and Details live in `src/gml/menus/players.gml`; Delete stays on Details and always opens a Cancel-first dialog.
- The pause menu (`src/gml/menus/pause.gml`, input in `pause_cancel.gml`) draws after the CRT pass on an offscreen canvas with separate alpha blending. The game saves only at Save Tents; quit options must say so. Gameplay cannot use `global.CharacterSprites`, which the title menu frees; use `global.NovaCharacterDraw`.
- Keep the centered title logo, then transition to the adventure menu. Continue resumes the selected player's save. Keep setup within one active frame.
- Match the game's existing fonts, sprites and window frames. Use original artwork for backports and record its provenance. Distinguish recovered behavior from patch adaptations.
- Preserve the complete 256×224 playfield and its 4:3 pixel-aspect correction on every screen shape; `NovaWorldRect` centers it with black borders. Square pixels (8:7) and integer scaling are device options. Never widen the camera: rooms are exactly one screen. Render the HUD separately at an integer scale with square pixels, 3× on the Nova and 4× at 1080p.
- Where the side borders fit the original 72-pixel Status panels at 2× or more (`layout.docked`), dock the panels there at a whole-number scale and default Status to open. Otherwise they open over the playfield. Status hides the interaction hint only when it covers the playfield (`NovaStatusCovers`).
- Start screens follow the display between 4:3 and 16:9. The title view widens from 300×225 to the original 400×225; menus keep their 400-unit column and `global.NovaMenuInset` extends the landscape and footer to the edges.
- Keep four-digit rupees and full heart rows visible. Keep the HUD visible through room travel. Suppress contextual actions when the player cannot use them.
- Render HUD and gameplay hints after the world CRT pass. Arcade machines retain their own effect. The gameplay shader is CRT-Lottes.

SNES alignment is selective. Preserve DOI's combat balance, spin duration, hitboxes and protection after damage unless the user requests changes. Consult the backport audit before extending alignment to another system.

## Verification

Run checks appropriate to the files and behavior changed:

| Change | Required checks |
| --- | --- |
| Documentation only | Check referenced paths, commands, claims and `git diff --check` |
| Python, installer, updater or controller adapter | `python3 -m unittest discover -v` |
| Shell launchers | `bash -n installer/*.sh`, plus affected installation or device behavior |
| GML, shader, resource import or patch data | Unit suite, `python3 tools/doi.py test`, a look at each changed screen with `tools/doi.py shot` at 1280x960 and 1920x1080, then affected device cases |
| Engine | Unit suite, `python3 tools/doi.py test`, `python3 -m tests.portable.check`, `python3 -m tests.portable.compare` against the player from before the change, then a build for every system the change reaches |
| Release package | Full suite on devices and `python3 build.py --check-release --runtime-tests` after packaging |

`--check-release` compares the checked-in release delta with a clean source build. During development, use `--runtime-tests`, which `tools/doi.py` runs whenever a source changed. Repackage before checking a changed release delta.

For regressions, add a device test (a `Test` in the feature's suite under `tests/device/suites/`) that fails through the affected game event, then verify the fix and neighboring behavior. A floor-generation fix needs actual generation and transition coverage. Test cancellation, remapping, save/load or vanished instances when the change affects those paths.

GitHub CI runs the host tests, then the device suite in our engine, the PC player that `tools/doi.py` uses. It uses the PC build with software rendering and cannot prove a handheld's GPU support, speed, physical button mapping or visual quality. Report those limits if device validation is unavailable.

## Pull requests and merging

This section is standing permission to commit, push, open a pull request and arm it. Once a change is verified, always do all four, without asking:

```sh
gh pr merge NUMBER --auto --merge --match-head-commit SHA
```

GitHub then merges it into `main` as soon as `CI gate` passes, and deletes the branch. The ruleset `main CI gate` requires that check, so no commit reaches `main` without it.

- Ask first only before a gameplay decision (rules, balance, controls), reversing one of the owner's decisions, a risky change, or a public action outside this workflow. A release is one. Arm its pull request only once publication is authorized, because the browser player uses the new patch once it is on `main`.
- Branch from `origin/main`. Open the pull request as a draft while work remains, because an armed one merges on its first green run.
- Commits name only their author, without `Co-Authored-By` lines.
- Keep the description short: what changes, **See it** for anything visible, **Checked** with what actually ran, and what remains open. Close issues with `Fixes #17`.
- See it shows whole frames from `tools/doi.py shot`, before and after, at both screen sizes where they differ. Take the before pictures first. Put them on the orphan branch `pr-media` under `prs/BRANCH/`, from a detached worktree in `.build/`, and link them by commit.
- A later push keeps the pull request armed and waits for its new checks. Fix a failed check on the branch.
- Merge `origin/main` into the branch only for a conflict or for something it needs. Never rebase or force-push.
- The Website build is not part of the gate. Look at it yourself when a change touches the site.
- Watch the pull request until it merges, then delete the local branch. If the merge breaks `main`, fix it forward at once.

## Device work and crash investigation

Use an authenticated SSH key or existing control socket. Keep device addresses and credentials in local session context, not this file.

```sh
python3 build.py --runtime-tests
python3 tests/device/run_device.py root@your-device.local \
  --control-path /path/to/socket \
  --report-dir .build/device-results
```

Confirm the device is idle before testing or replacing files. Do not terminate a player's active run to make room for tests. The runner checks EmulationStation's `runningGame` endpoint and creates a disposable installation with fresh saves.

- Production lives in `/storage/roms/ports/zeldadoi-beyond` (`zeldadoi-43` before 2.0.0; the installer migrates it). The player is `beyond.aarch64`. The game is in `game/`, with its code in `game/data.win`, as `installer/install.py` writes them. Before 2.3.0 it was `assets/game.droid` inside `zeldadoi.port`, run by GameMaker's own player.
- Preserve `savedata/` and `save-backups/`. Verify save hashes around deployment. Install only the verified production build, never an instrumented test or village-preview build.
- After a crash, preserve `log.txt` and the relevant saves locally before relaunching. Read the first error and call chain before attributing it to the latest visible change.
- Reproduce with isolated fixtures or a private copy of the affected save. Keep the regression report and crash log under ignored `.build/`.
- Before a test fixture generates another floor, activate all instances so `Dungeon_Clear` can remove dormant enemies. Follow normal floor travel's cleanup sequence.
- Use `--capture`, `--capture-context`, `--capture-arcade`, `--capture-profiles` or `--capture-updates` for the relevant screen. Inspect captures for clipping, spacing and incomplete frames.
- Remote screenshots can omit parts of a frame. Recheck on the physical screen before treating that artifact as a rendering defect.

Use the cleanup and playable-village instructions in [docs/TESTING.md](docs/TESTING.md) for interrupted runs or manual minigame testing. Keep user playtesting separate from production saves.

## Releases and documentation

Group development changes under **Unreleased**. Use patch versions for fixes and refinements, and minor versions for substantial gameplay additions. Avoid a release for every individual adjustment.

When the user requests or has already authorized publication, follow [the release procedure](docs/TESTING.md#release-procedure). Finish the build, device checks and package verification before tagging.

- Generate `installer/manifest.json` and the binary delta with `package_release.py`. Do not hand-edit their hashes. Use an unused output filename.
- Publish only the patch installer ZIP and its SHA-256 checksum. The ZIP holds the patch and our own player, built with `python3 -m platforms.portmaster.build`. Preserve the package allowlist and upstream hash checks. Never attach full games, GameMaker's runtime or instrumented builds.
- Keep published tags and downloads immutable unless the user explicitly requests replacement. Normally, ship corrections as the next patch version.
- Commit source, tests, delta, manifest and release notes together. Require GitHub checks to pass before tagging. Tag CI also verifies the release delta.
- Derive release notes from the matching changelog entry. Describe changes since the previous release and any save implications. Do not claim complete 1.2.1 parity.
- Use authentic device captures for screenshots, with comparable states for before/after images. Pin release-note image links to the release tag.
- After publication, verify the download checksum, screenshot links and updater selection from the preceding version.

Keep the README focused on the player: presentation, installation and controls before technical detail. Update the backport audit when coverage or provenance changes. Keep private device history and other installed games out of public documentation.

When handing off, link the pull request and state what changed, which checks ran and what remains unverified. State whether you deployed or published the change.
