---
name: parts
description: Work on this game with several agents at once. Use it before starting more than one agent, when you are one part of something larger, to review what a part reports, and to see what is open, what waits and what is stuck.
---

# Several agents at once

The coordinator cuts and reviews, the maker brings it in. A PC with 16 cores carried a dozen parts at most (December 2026).

## Cut

- **One topic, one owner, one checkout, one brief.** Topics that need the same files all the time are one topic.
- **Each file has one owner.** Others change little in it and bring that in soon. New things go into new files.
- **One part keeps the whole healthy:** the lighter qualities, the cost of all topics together, the tests, the documents.
- **The order of a player:** the first five minutes come first.

**A brief has** what the owner wants, in their words, what is weak, the worst first, with the commands that show it, what was refused, which files are its own, who works beside it, its share of the cost, and what finished means.

## Every piece is a pull request

From its first commit, in the shape of [docs/PULL-REQUESTS.md](../../../docs/PULL-REQUESTS.md#from-the-first-commit-to-the-merge). There is no other list of what is open. Three hundred branches once lay on one PC, with finished work forgotten on some.

```sh
git fetch origin && git worktree add .build/look/water -b water/pools origin/main   # AREA/topic
git add FILES && git commit -m "What is better now" && git push -u origin HEAD
gh pr create --draft --title "What a player will notice" --body-file DRAFT.md
python3 tools/beyond.py fresh merge && python3 tools/beyond.py check                # when it is finished
gh pr ready && gh pr merge --auto --merge --match-head-commit $(git rev-parse HEAD)
```

- **Draft:** you work on it. Push after every step. **Open** says what is still missing.
- **Ready and armed in one step,** by its maker, as soon as it is proved. A new look had a yes before. A red check is the maker's until it has merged.
- **Label `owner`** if only the owner can go on, with one question. **Label `stuck`** as soon as you know it, with the reason.
- **Small and soon.** What takes more than a day goes in piece by piece, switched off until it is whole.
- **What nobody wants any more** is closed with one sentence why, and its branch goes.

## Always on the newest state

- **`main` is the one state:** `fresh merge` before each picture and each proof. Only a proof stands still, while two states are compared.
- **Whatever one sees is made on it,** "before" too, with the line of `python3 tools/beyond.py fresh stamp` below.
- **Before you begin:** `gh pr list --search WORD` and `git log --oneline origin/main -- FILE` say whether somebody has it already.
- **Two requests meet in a file:** the first that is ready goes in, the other merges `main` and keeps what both wanted.

## Review

- A report is no proof. Open the pictures at full size, and make your own at places that it does not name: another floor, 640x480, quality 1, a film.
- Read the diff for files that are not its own, and for anything that changes the game.
- Remarks stand in the request, the worst first, with place and commit.

## The whole

- **GitHub checks each request alone.** What breaks only together shows in the checks of `main`. Whoever merged last mends it before anything else.
- **Once a day and before a release** all of `main` is played: `same`, `tour`, `tell`, and every room with `world --base TAG` ([docs/TESTING.md](../../../docs/TESTING.md)).
- **Every hour the list,** `python3 tools/beyond.py requests`: finished and not armed, a draft older than a day, a red check. Before a version: skill `finish`.
