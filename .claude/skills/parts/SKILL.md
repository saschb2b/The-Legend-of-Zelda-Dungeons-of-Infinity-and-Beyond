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
git -C .build/look/water sparse-checkout set --no-cone '/*' '!/platforms/'   # clean room, if it writes in engine/
```

## A brief has

What the owner wants, in their words. What is known to be weak, the worst first, with the commands that show it. What was refused. Which files are its own and who works beside it. Its share of the cost. What finished means. And how it ends: a report below 60 lines with what is better, what was decided, what ran with which result, where it is weakest and what the owner has to decide, and pictures in `build/show/`.

## A part, after every finished step

```sh
git add FILES && git commit -m "What is better now"
git merge look                                    # both intentions live on. If in doubt look at the pictures
python3 tools/beyond.py check --base look
git push . HEAD:look                              # refused if somebody was faster: merge again
```

Several times a day: small merges hurt nobody. The common branch always builds, passes and looks right. Never rebase or force. Nothing goes to GitHub.

## Review

- A report is not a proof. Open the pictures at full size, and make your own, also at places that it does not name: another floor, 640x480, quality 1, a film.
- Read the diff for files that are not its own, and for anything that changes the game.
- Remarks name the place, the step and what disturbs, the worst first. Say which commit you have accepted.

## The next pull request

1. **The common branch has to know `main`.** In a checkout of it: `git fetch origin && python3 tools/beyond.py check diff --base origin/main`. If `main` has gone on, merge it. If the last portion went out as new commits, nearly everything is in conflict: carry over the files that `check` calls new, and once it calls none new, `git merge -s ours origin/main` is exact.
2. `git log --no-merges --format='%h %s' origin/main..look` says what is there. Group it by what a player notices.
3. `world --base origin/main` lays every changed room beside itself, and all areas on one sheet. `tell` with the same base names what one sees worse. Look at each room yourself and film what moves: no number finds all. Nothing may be worse than on `main` or stand out from its area. What does goes back to its part, or you mend it or take it out: one commit each, in the common branch.
4. A portion is the common branch as it is at a good moment: `git worktree add .build/ship -b NAME look`. There `check --base origin/main` has to be right.
5. Then `pull` in the guide. Say what is open and who has accepted what.
6. After the merge do the first step again at once, and tell the parts.
