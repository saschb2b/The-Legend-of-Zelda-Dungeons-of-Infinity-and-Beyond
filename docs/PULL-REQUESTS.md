# Pull requests

Every pull request here has the same shape, whether the owner writes it, an agent or somebody who has never been here before. Whoever reads it sees within a minute what a player gets from it and what shows that it works.

On GitHub [the template](../.github/PULL_REQUEST_TEMPLATE.md) is there as soon as you open one. Before that a small program can read your text. It says what is still missing, with lines to copy, and tells nobody but you:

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
   | A file of the view, but nothing looks different | `**Looks the same:**` and why, with numbers or the lines of a test |
   | Only words in documents, or a translation | The heading can go |

5. **`## Checked`** has a ticked line for everything that really ran, with what came out.
6. **`**Adventures and saves:**`** unchanged, or what happens to those of older versions.
7. **`**Open:**`** what is left or could not be tried. If rules, balance or controls change, `## Decision for the owner` asks one question about it.
8. **The two last lines** are promises, and you tick both: it is your own work, and we may publish it under these terms. Leave their words as they are. Why we ask is in [CONTRIBUTING.md](../CONTRIBUTING.md#what-never-goes-in).

80 to 220 words read well, and 300 are the limit. Pictures, addresses and code do not count. How it works inside belongs into the commits and into the documents: link to them. Only the request of a release may be longer.

## From the first commit to the merge

**A request is there as soon as the work has begun, not when it is done.** So [the list](https://github.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/pulls) says at any moment what is worked on, what waits for whom, and what has a problem.

| What the list shows | What it means |
| --- | --- |
| Draft | Somebody works on it. The title and the first sentences say what a player will notice, `**Open:**` what is still missing. GitHub only runs quick checks |
| Ready for review | It is finished: the pictures are there, and what ran is ticked. The checks run, for about ten minutes |
| Armed | It merges by itself as soon as `CI gate` is green. Whoever opened it mends a red check |
| Label `owner` | It waits for a word of the owner. The question stands under `## Decision for the owner` |
| Label `stuck` | It cannot go on. `**Open:**` begins with the reason |

One branch for one topic, called `AREA/topic`, from the newest `main`. Push after every step. A day is a good length: what takes longer goes in piece by piece, and what is not whole yet stays switched off. What nobody wants any more is closed with one sentence why, and its branch is deleted.

**From a branch of this repository**, write the description in `build/request.md` and the title in `build/request-title.txt` (otherwise the latest commit title). Read the diff and run `python3 tools/beyond.py pr look` to catch obvious personal details. Then `python3 tools/beyond.py pr push` sends the commits and description and opens a draft if needed. After the checks have started and your proof is complete, `python3 tools/beyond.py pr ready` checks the description, marks the request ready and arms that commit. It never pushes.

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
- **What more than one area has** needs the sheet of `python3 tools/beyond.py world --before` as well.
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

A film goes there as a GIF of at most 5 MB or as its strip.

## Commits

One line of plain English says what is better now, and below it, if needed, why. A commit names its author and no tools.

## Merging

- **A person reads every request, and that can take a few days.** No program answers you here. The owner looks at all of it, or has it looked at (skill `review-pr`): the text, the pictures, the code and the game itself. You hear what is good, what is still missing and why.
- **`CI gate` builds and tests,** and nothing gets into `main` without it. A draft has only the quick checks, the others begin when you mark it as ready. The packages of all systems are made at night and for a release, not for every request. For your first pull request here it only begins when we have looked at your changes and started it.
- **You do not have to keep up with `main`.** Only if GitHub names a conflict, merge `main` into your branch once and solve it there. Never rebase and never force: whoever has read your commits finds them again.
- **It goes in with a merge commit,** so your commits keep your name. Players get it with the next release or pre-release, and what they notice is in its list ([changelog.d/](../changelog.d/README.md)).
- **Who can write to this repository** arms the request when everything is there: [AGENTS.md](../AGENTS.md#pull-requests-and-merging). From a fork that is not possible, and you do not need it. We do it.
