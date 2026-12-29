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

Follow [docs/PULL-REQUESTS.md](../../../docs/PULL-REQUESTS.md#from-the-first-commit-to-the-merge) from the first commit. The open requests are the shared list. Push each step and get approval for visual changes. Once you have proof, enable auto-merge immediately. Fix failed checks until the pull request merges.

```sh
git fetch origin && git worktree add .build/look/water -b water/pools origin/main
git add FILES && git commit -m "What is better now" && git push -u origin HEAD
gh pr create --draft --title "What a player will notice" --body-file DRAFT.md
python3 tools/beyond.py fresh merge && python3 tools/beyond.py check
gh pr ready && gh pr merge --auto --merge --match-head-commit $(git rev-parse HEAD)
```

## Always on the newest state

- **`main` is the one state:** `fresh merge` before each picture and each proof. Only a proof stands still, while two states are compared.
- **Whatever one sees is made on it,** "before" too, with the line of `python3 tools/beyond.py fresh stamp` below.
- **Before you begin:** `gh pr list --search WORD` and `git log --oneline origin/main -- FILE` say whether somebody has it already.
- **Two requests meet in a file:** the first that is ready goes in, the other merges `main` and keeps what both wanted.
- **On longer work**, bring in the latest changes at least daily, even for tools and tests. If an interface has to change, keep the old call working until its users have moved or agree on the change with them first.
- **Before you stop**, check the branches and requests. Leave three lines for whoever continues. What is finished but waiting to merge? Where is the unfinished part? What did you promise that still has no work behind it?

## Review

- A report is no proof. Open the pictures at full size, and make your own at places that it does not name: another floor, 640x480, quality 1, a film.
- Read the diff for files that are not its own, and for anything that changes the game.
- Remarks stand in the request, the worst first, with place and commit.

## The whole

- **GitHub checks each request alone.** What breaks only together shows in the checks of `main`. Whoever merged last mends it before anything else.
- **Once a day and before a release** all of `main` is played: `same`, `tour`, `tell`, and every room with `world --base TAG` ([docs/TESTING.md](../../../docs/TESTING.md)).
- **Every hour**, run `python3 tools/beyond.py requests`. Look for ready requests without auto-merge, drafts older than a day and failed checks. Before a version: skill `finish`.
