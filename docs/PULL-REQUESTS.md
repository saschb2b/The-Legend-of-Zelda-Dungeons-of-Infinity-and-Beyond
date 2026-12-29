# Pull requests

Use the same format for every pull request. A reader should see in a minute what a player gains and how you checked it.

GitHub supplies [the template](../.github/PULL_REQUEST_TEMPLATE.md). To check a draft privately and get examples for missing sections, run

```sh
python3 .claude/skills/pr-description/scripts/check_pr_description.py DRAFT.md --title "What a player notices"
```

## The shape

**One topic, finished.** A stranger understands it in two minutes. Large work goes in portions that each leave the game better and whole, in the order in which a player meets them.

1. **The title** says what a player notices, in at most 80 letters, like those of `git log --first-parent origin/main`.
2. **Before the first heading** stand one or two sentences, 10 to 50 words: what was wrong or missing, and what a player sees now. `Fixes #17, fixes #18` closes both issues. "Fixes #17 and #18" closes only the first.
3. **`## What changed`** has two to six points, one if it is something small. Each begins in bold with what a player notices. No list of files.
4. **`## Proof`** shows it:

   | What has changed | What belongs there |
   | --- | --- |
   | Something one sees | Whole [pictures](#pictures) of the game, before and after, a row for each change. Never a table of words |
   | Something that moves | A film |
   | Speed or memory | A table with the numbers before and after, on which device or PC, and the command that measures them |
   | Everything else | Three to five lines of what a test says |
   | You changed drawing code but the game looks the same | `**Looks the same:**` and why, with numbers or the lines of a test |
   | Only words in documents, or a translation | The heading can go |

5. **`## Checked`** has a ticked line for everything that really ran, with what came out.
6. **`**Adventures and saves:**`** unchanged, or what happens to those of older versions.
7. **`**Open:**`** what is left or could not be tried. If rules, balance or controls change, `## Decision for the owner` asks one question about it.
8. **The two last lines** are promises, and you tick both: it is your own work, and we may publish it under these terms. Leave their words as they are. Why we ask is in [CONTRIBUTING.md](../CONTRIBUTING.md#what-never-goes-in).

80 to 220 words read well, and 300 are the limit. Pictures, addresses and code do not count. How it works inside belongs into the commits and into the documents: link to them. Only the request of a release may be longer.

## From the first commit to the merge

**Open a draft with your first commit.** See [open pull requests](https://github.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/pulls) or run `python3 tools/beyond.py requests` for drafts, running checks and blockers. A `!` marks anything that needs attention.

| What the list shows | What it means |
| --- | --- |
| Draft | Work continues. Say what players will notice and list remaining work under `**Open:**`. Only quick checks run |
| Ready for review | The pictures and test results are in. Checks usually take about ten minutes |
| Auto-merge enabled | GitHub merges when required checks pass. The author fixes failures |
| Label `owner` | It waits for a word of the owner. The question stands under `## Decision for the owner` |
| Label `stuck` | It cannot go on. `**Open:**` begins with the reason |

Start one branch per topic from the latest `main`, named `AREA/topic`. Push after each step. Split work longer than a day into smaller changes. Keep unfinished features off. If you drop a change, close the request with a reason and delete its branch.

**From a branch of this repository**, write the description in `build/request.md` and the title in `build/request-title.txt` (otherwise the latest commit title). Read the diff and run `python3 tools/beyond.py pr look` to catch obvious personal details. Then `python3 tools/beyond.py pr push` sends the commits and description and opens a draft if needed. Once checks start and your proof is complete, `python3 tools/beyond.py pr ready` checks the description, marks the request ready and enables auto-merge for the commit you pushed. It never pushes. **From a fork**, leave auto-merge to a maintainer.

## An example

It is made up. The program above finds nothing missing in it.

```markdown
The lantern went out whenever Link walked through a door, so the next room was dark for a second. It stays lit now, also on the short way between two rooms. Fixes #99.

## What changed

- **Light in every doorway:** the lantern goes on burning while one room follows the other.
- **One shadow all the way:** Link's shadow no longer jumps to the wall behind him.

## Proof

Floor 4, from room 3 to room 4, 1280x960. Look at the floor around Link.

| Before | After |
| --- | --- |
| ![Link in a dark doorway](https://github.com/user-attachments/assets/11111111-2222-3333-4444-555555555555) | ![The same doorway, lit by his lantern](https://github.com/user-attachments/assets/66666666-7777-8888-9999-000000000000) |

## Checked

- [x] `python3 tools/beyond.py check`: all right, 0 wrong
- [x] Walked through every door of floors 1 to 4 with the lantern in hand

**Adventures and saves:** unchanged.

**Open:** I have no handheld, so nobody has seen it on one yet.

- [x] This is my own work. Nothing in it is generated art, comes from another player or editor for GameMaker games, from a decompiled game, or from Nintendo's files.
- [x] It comes under this project's licence, the GPL-3.0, so everybody may use and change it. The owner of the project may also publish it under other terms, for example to use a library that does not allow the GPL.
```

## Pictures

- **Before and after in one go:** `python3 tools/beyond.py shot village --at 6:2 --before` plays the same moment twice, with the program as it was before your changes and with yours. `build/pairs/village.png` shows both, the older one on the left. `film` makes a film in the same way, `build/pairs/NAME.mp4`. How one gets to any other moment of the game is in the key `stage` of [the guide](GUIDE.md).
- **Whole pictures as a player sees them:** 1280x960, also 1920x1080 where that differs, and 640x480 where it is about reading. Two or three that say it, with the command that makes them. A piece of a picture only below the whole one.
- **If several areas change**, include the comparison sheet from `python3 tools/beyond.py world --before`. Release pages use individual whole frames.
- **Where they go:** open the text on GitHub and drag the file into it. GitHub keeps pictures and films and writes their address for you. An address in a branch of your fork is fine, too, if it has the whole number of the commit in it and not the name of the branch.
- **Never** a picture of somebody else's game, a map of the tile sheet or a file of the original.

**Whoever can write to this repository** puts them on the branch `pr-media`, which has nothing else, and links them by commit, so that they never change:

```sh
git fetch origin pr-media && git worktree add --detach .build/pr-media FETCH_HEAD
mkdir -p .build/pr-media/prs/BRANCH && ffmpeg -v error -i build/pairs/pots.png -q:v 3 .build/pr-media/prs/BRANCH/pots.jpg   # a tenth of the size
git -C .build/pr-media add prs && git -C .build/pr-media commit -m "Pictures for BRANCH" && git -C .build/pr-media push origin HEAD:pr-media
git -C .build/pr-media rev-parse HEAD   # for ![What one sees](https://raw.githubusercontent.com/OWNER/REPOSITORY/COMMIT/prs/BRANCH/pots.jpg)
git worktree remove .build/pr-media
```

For motion, use a short GIF up to 5 MB or a row of frames from the clip.

## Commits

One line of plain English says what is better now, and below it, if needed, why. A commit names its author and no tools.

## Merging

- **A person reads every request, and that can take a few days.** No program answers you here. The owner looks at all of it, or has it looked at (skill `review-pr`): the text, the pictures, the code and the game itself. You hear what is good, what is still missing and why.
- **`CI gate` must pass before merge.** Green can include skipped jobs. It does not guarantee every package was built or that any Apple job ran. See [what GitHub checks](TESTING.md#what-github-checks). For a first contribution, we review the changes before starting checks.
- **You do not have to keep up with `main`.** Only if GitHub names a conflict, merge `main` into your branch once and solve it there. Never rebase and never force: whoever has read your commits finds them again.
- **It goes in with a merge commit,** so your commits keep your name. Players get it with the next release or pre-release, and what they notice is in its list ([changelog.d/](../changelog.d/README.md)).
- With write access, [enable auto-merge](../AGENTS.md#pull-requests-and-merging) once the request is complete.
