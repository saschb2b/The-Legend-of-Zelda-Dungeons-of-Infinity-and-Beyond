---
name: parts
description: Work on this game with several agents at once. Use it before starting more than one agent, when you are one part of something larger, to review what a part reports, and to prepare the next pull request from what the parts have finished.
---

# Several agents at once

The coordinator cuts, reviews and brings to `main`. A PC with 16 cores carried a dozen parts at most (December 2026).

## Cut

- **One topic, one owner, one checkout, one brief.** Topics that need the same files all the time are one topic.
- **Each file has one owner.** Others change little in it and merge that soon. New things go into new files.
- **One part keeps the whole healthy:** the lighter qualities, the cost of all topics together, the tests, the documents as a whole.
- **The order of a player:** the first five minutes come first.

```sh
git branch look origin/main                       # the common branch
git config beyond.common look                     # `check` and `--before` compare with it
git worktree add .build/look/water -b look-water look
```

## A brief has

What the owner wants, in their words. What is weak, the worst first, with the commands that show it. What was refused. Which files are its own and who works beside it. Its share of the cost. What finished means. And the report: below 60 lines, what is better, what ran with which result, where it is weakest, what the owner has to decide, and pictures in `build/show/`.

## A part, after every finished step

```sh
git add FILES && git commit -m "What is better now"
python3 tools/beyond.py fresh merge               # both intentions live on
python3 tools/beyond.py check --base look
git push . HEAD:look                              # refused if somebody was faster: merge again
```

The common branch always builds, passes and looks right. Never rebase or force. Nothing goes to GitHub.

## Always on the newest state

- **What others have finished is here within the hour:** commit often, `fresh merge` before each build. Only a proof stands still, while two states are compared.
- **Whatever one sees is made on it,** "before" too, with the line of `python3 tools/beyond.py fresh stamp` below.
- **Has somebody remade it already?** `git log --oneline look -- FILE` before you begin.
- **One line with the commit** as soon as something is right.

## Review

- A report is no proof. Open the pictures at full size, and make your own at places that it does not name: another floor, 640x480, quality 1, a film.
- Read the diff for files that are not its own, and for anything that changes the game.
- Remarks name the place and what disturbs, the worst first. Say which commit you have accepted.

## The next pull request

1. **The common branch has to know `main`.** In a checkout of it: `git fetch origin && python3 tools/beyond.py check diff --base origin/main`. If `main` has gone on, merge it. If the last portion went there as new commits, carry over what `check` calls new, then `git merge -s ours origin/main` is exact.
2. `git log --no-merges --format='%h %s' origin/main..look` says what is there. Group it by what a player notices.
3. `world --base origin/main` lays every changed room beside itself, `tell` with the same base names what one sees worse. Look at each room yourself and film what moves. What is worse than on `main` goes back to its part, or you mend it.
4. A portion is the common branch at a good moment: `git worktree add .build/ship -b NAME look`. There `check --base origin/main` has to be right.
5. Then the skill `pr-description`, or `release` if players get it. Say what is open and who has accepted what.
6. After the merge do the first step again at once, and tell the parts.
