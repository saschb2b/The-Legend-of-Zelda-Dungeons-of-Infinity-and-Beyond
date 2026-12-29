---
name: release
description: Bring a version of the game to its players, from a finished state to the files, the website and the release on GitHub. Use it for every release and pre-release, to write the page that players read and take its pictures, and when a release got stuck halfway.
---

# From a state of the game to a version

`python3 tools/beyond.py release STEP VERSION` does the work, `release --help` lists the steps. The reasons are in [docs/TESTING.md](../../../docs/TESTING.md#release-procedure). Before: skill `finish`.

## Who decides

- **The owner:** that a version comes out, its number, and whatever is public beyond these steps. `v3.0.0` has their word since 29 December 2026.
- **You:** which state is cut, what the page says first, whether a picture is good enough.

Nothing leaves this PC without `--publish`. First read what the step says without it.

## The order

```sh
python3 tools/beyond.py release plan 3.1.0-beta.1       # again, until nothing is missing
python3 tools/beyond.py release check 3.1.0-beta.1      # --publish: an hour on GitHub, while you write
python3 tools/beyond.py release pictures 3.1.0-beta.1
python3 tools/beyond.py release cut 3.1.0-beta.1        # --publish: the pull request. Arm it like any other
python3 tools/beyond.py release tag,files,try 3.1.0-beta.1 --publish    # once it is merged, in the background
python3 tools/beyond.py release publish 3.1.0-beta.1    # --publish: now players have it
python3 tools/beyond.py release back 3.1.0-beta.1       # on the branch that it was cut from
```

## Is the state good enough?

[This list](../../../docs/TESTING.md#before-a-state-is-cut) has run on exactly the commit that is cut: every check, each changed room beside itself as it was, adventures of all earlier versions, hours of play on GitHub. **If something is wrong, the state is not cut:** mend it, or take out what brought the mistake, and run that again.

## What you write

- **The page,** `.build/release/VERSION/page.md`, for somebody who plays, in the form of [the overview](../../../docs/releases/overview.md): a title of a few words, one paragraph, and five to twelve highlights that one would try first, with a picture each. *Not in it yet* is honest: is each line of the last page still so?
- **The plan** beside it: the scenes of the pictures, some words for each commit, and what the pull request says. *Checked* names only what ran on this very state.

A picture shows one thing, at its best moment, with Link near it. What needs motion is a film of three seconds. Play it with `shot` until it is right, then put its options into the plan.

## What you look at yourself

1. **Every picture of the page** at full size, beside its words. Is it what a player sees, and what the sentence says?
2. **The commit of the release:** the changelog says nothing twice, the highlights come first.
3. **The page without its pictures,** as the game shows it under **Updates**.
4. **What `try` leaves** in `tried/`: title, forest, the windows of Setup, the phone. What it left out somebody else tries, or the page says that nobody has.
5. **The home page as a visitor,** as wide as a PC and as a phone: the version, the button of each system, the game in the browser.
6. **The release on GitHub:** title, pictures, links, all files.
7. **One real start:** the file for this PC from the home page, opened as a player does, with sound, into an older adventure.

Then tell the owner what is out, what ran, and what nobody could try.

## When it gets stuck

- Every step can run again. All that it said is in `logs/`.
- A mistake in the pull request is mended in the state, the page or the plan, then `cut` again.
- GitHub had no Mac, or a package did not start there: step 6 of the procedure.
- After the tag no file changes. Mistakes wait for the next version. Words are corrected on `main`, then `publish` again.
