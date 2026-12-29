# AGENTS.md

Dungeons of Infinity and Beyond is a dungeon game with a new dungeon in every run, for handhelds first, then PCs, phones and the browser. It runs on an engine of our own in C++17 (`engine/`) with the source of the game (`game/`). Its face and its main work is the **HD-2D view**: every room as a small lit model with the game's pixel figures in it.

Where it goes is written in [docs/DIRECTION.md](docs/DIRECTION.md): what the owner loves, what they refused and when something is finished. Decide by it, and by its examples when it is silent. What comes first: all areas are one world, each is a place of its own, and nothing in it looks as if it does not belong.

A release follows [docs/TESTING.md](docs/TESTING.md#release-procedure), and the skill `release` leads through it. Up to version 2.2.4 the game was a patch for the original. It is in the tag `v2.2.4`, with its tools and documents in `v3.0.0-beta.2`.

## How to work

1. Work from this repository's root. Check `git status` before editing and preserve unrelated changes.
2. `python3 tools/guide.py start` leads from a wish to the few sections, files and tools that it needs. If a document disagrees with the code, find out why before you repeat either.
3. `python3 tools/beyond.py` is the one door to all tools. In a fresh clone `python3 tools/beyond.py shot village --at 6:2` fetches, builds and takes a picture. This PC is shared: heavy work goes through it only. Clean up without being asked, but only what a command makes again and nobody else uses: builds, scenes, caches, checkouts that are merged and clean. `clean` lists it. Recordings, saves, notes and whatever you cannot explain stay, also in `.build/`. Name those to the owner.
4. Whoever changes what one sees takes stock first, judges pictures at full size and films as a strict art director, and goes on after the first version that works. The skill `look` leads through it, for a solid thing `bodies`.
5. `python3 tools/beyond.py check` runs what the change needs. Numbers and pictures are proof, a feeling is not. Say what could not be tried.
6. Work through to the merge without asking. Every change is a [pull request](#pull-requests-and-merging) from its first commit on.
7. When a version is wanted, the skill `finish` brings it out the same day.

**What others need stands in this repository,** not in an agent's memory or in notes on one PC. A rule, a decision or a tool that has proved itself goes into its document in the same change. Correct a document in the change that makes it wrong. What the owner loves, refuses or settles is written down in the change that follows from it: the look in DIRECTION.md, controls and pages in the key `decisions`. Write plain English in short sentences, and write everything in one place only.

## What always holds

- **The view never changes the game**: no rule, number, timing, control or chance. The combat balance, the duration of the spin, the hitboxes and the protection after damage stay unless the user requests changes. What is settled about controls and pages is in the key `decisions`.
- **Clean room.** The engine is our own from the first line. Whoever works on `engine/` does not read the source of other players or editors for GameMaker games, not here, not on the web and not from memory. That includes gmRunner. Pieces of it are in old states of `platforms/`, up to the tag `v3.0.0-beta.2`, so whoever works on `engine/` does not open those. The rules of GameMaker stand in `engine/docs/` and in its public manual, or can be measured with test scripts.
- **No new dependencies.** SDL2 and `engine/third_party/stb_vorbis.c` are the only ones.
- **`game/` keeps the author's names** and style in his files. Our functions begin with `Nova`, except `Say`, in files of their own. Players' words: `game/text` (key `words`).
- **Pictures and sounds** are the game's or our own. Nothing generated, nothing of others.
- **Never in a commit or a release:** generated games, native executables, decompilation dumps, saves, credentials, device logs, files of the original game, the recordings of GameMaker's player. A release has the packages of `platforms/build.py`, which hold our own program alone. This repository is public: private device history and other installed games stay out of it, too.
- **Devices and saves of players.** Device addresses and credentials stay in the local session. Confirm that a device is idle before testing or replacing files, and do not end a player's run for a test. Preserve `savedata/` and `save-backups/`. The key `platforms` has the rest.

## Pull requests and merging

Commit, push, open a pull request and enable auto-merge without asking. Use this command for the reviewed commit.

```sh
gh pr merge NUMBER --auto --merge --match-head-commit SHA
```

GitHub then merges it as soon as `CI gate` passes, and deletes the branch. No commit reaches `main` without that check.

- Ask first only before a gameplay decision (rules, balance, controls), reversing one of the owner's decisions, a risky change, or a public action outside this workflow. A release is one: its tag waits for the owner's word.
- **One topic, one branch, one pull request, from the first commit on.** Branch `AREA/topic` from `origin/main`, push, and open it as a draft at once. `python3 tools/beyond.py requests` says what waits and [what is stuck](docs/PULL-REQUESTS.md#from-the-first-commit-to-the-merge).
- **Nothing lives only on a PC.** Push after every step. No common branch beside `main`, neither for several agents (skill `parts`) nor for a release. Close what nobody wants, with a reason.
- **Follow your pull request through merge.** When work is complete, mark it ready and enable auto-merge together. Fix any failed checks.
- Commits name only their author, without `Co-Authored-By` lines.
- Every description has the one shape of [docs/PULL-REQUESTS.md](docs/PULL-REQUESTS.md), with pictures from the branch `pr-media`. The skill `pr-description` writes and checks it.
- What a player notices gets an entry of its own in [changelog.d/](changelog.d/README.md), never in `CHANGELOG.md`.
- Bring in `main` for a conflict and before the last proof: `python3 tools/beyond.py fresh merge`. Never rebase or force-push.
- Only a release puts something on the website, by hand.
- After the merge delete the local branch. If it breaks `main`, fix it forward at once.

**In a fork** [CONTRIBUTING.md](CONTRIBUTING.md) comes first: it says what needs a word before. Open the pull request. Maintainers enable auto-merge. Requests of others: skill `review-pr`.

Hand off with the link, what changed, what ran and what is unverified.
