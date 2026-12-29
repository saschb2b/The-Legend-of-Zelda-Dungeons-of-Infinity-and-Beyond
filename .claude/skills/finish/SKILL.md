---
name: finish
description: Set the scope and freeze for a release, land finished work and prove the combined game. Use it when the owner wants a version out or finished requests are piling up.
---

# Finishing a version

Agree on the **minimum** before promising a date. It is the shortest list of things a player must be able to do for the version to keep its promise. Give each one a test and somebody to run it. Include a working start, a safe update and the ability to continue older adventures. A smaller release still needs [the whole proof](../../../docs/TESTING.md#before-a-state-is-cut).

**Land finished work first.** Start nothing new while a finished request waits. Ask the owner before dropping anything they asked for. Show a picture or rough cut as soon as it helps them judge the result. Keep decisions they have already made.

## Set the clock

Tell everybody the version, minimum, remaining candidates, local date, time zone and three deadlines. This example assumes a release before noon tomorrow.

| When | What changes |
| --- | --- |
| Today at 12:00 | Stop starting work. Finish open requests, settle conflicts, prepare the page and rehearse the package checks. |
| Today at 18:00 | Freeze the list and the exact head commit of each ready, proved request. |
| Tomorrow before 12:00 | Publish as soon as the checks pass. Revise the estimate if they will run longer. |

Use the agreed dates for this version. For a same-day release set all three times today. Until the freeze check `python3 tools/beyond.py requests` every fifteen minutes. Give each failure to its author. A request still in draft, missing proof or waiting for a decision at the freeze goes first on the next list. Keep later requests in draft.

**Nobody may add to the frozen list, including the release lead.** Only recorded heads may finish merging. After them, only the release request goes into `main` until publication. If the minimum is missing or the game can crash, lose a save or put friends in different games, stop the cut. Agree a new scope and freeze before trying again. Never move a tag. If a mistake hurts nobody, put it on the next list and ship. A test failure needs an explanation and a passing replay.

## Use the time before the last merge

- Follow [the release procedure](../../../docs/TESTING.md#before-a-state-is-cut) to try the combined game early. Check all systems once most changes are in. Write the page and take whole pictures while the checks run.
- Leave machines free for the last packages, their start tests and the assembly of the files. Finish long play early or start it after the files if it is an additional check. Never stop somebody else's work.
- Keep the minimum, frozen heads, comparison with `main`, outstanding checks and next command in the release request. Another checkout should be able to continue without private notes.
- Use the [release skill](../release/SKILL.md) for the cut and publication. Reopen the queue when the release is public.

## What has cost us hours

- Two requests edited the same line of a list. Give each item a line of its own.
- A push and a change to ready overlapped and cancelled the full checks. Finish the push first and confirm that the gate runs.
- A warning appeared only with a package compiler. Test those compilers early.
- A busy computer made a good connection look slow. Repeat the measurement on an idle one.
- A test dismissed as “always red” hid a real Mac fault. Reproduce each failure and explain it.
- A clock counts time spent waiting for other programs. Measure a graphics driver's work with CPU time on the drawing thread.
