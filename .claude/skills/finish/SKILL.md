---
name: finish
description: Bring a version over the line on the day it is wanted. Stop adding, land what is finished, prove it once as a whole, release it. Use it when the owner says that a version comes out, when pull requests pile up, when finished work waits, or when a phase of betas drags on.
---

# Finishing a version

This is how every version ends. The owner after the last morning of 3.0.0: "I honestly like this more stricter push and forceful finishing." It means less waiting, never less proof: [what a state needs](../../../docs/TESTING.md#before-a-state-is-cut) stays as it is.

## The rules

1. **The word counts at once.** A version that the owner wants comes out the same day. No further beta, no days of trying. What players find becomes the next small version.
2. **A freeze with an hour, not a day.** Everybody hears in one message what of theirs goes in and what stays out. After it only what mends something goes in.
3. **Landing comes before beginning.** Nothing new starts while finished work waits.
4. **What is late waits,** first on the next list. Only the owner makes an exception. Then the release waits for that one thing only.
5. **Never cut a wish of the owner out of a version by yourself.** Ask first.
6. **The list every fifteen minutes:** `python3 tools/beyond.py requests`. Each line with a `!` gets somebody within minutes: its maker, or whoever joins what clashes.
7. **The machines belong to what is missing.** Long tests and builds for later stop.
8. **Side by side:** while the last requests go in, somebody writes the page, takes its pictures and rehearses the release up to `publish`.
9. **Show it early.** The owner sees a picture, a page or a rough cut as soon as it says something. What they have settled is not asked again.
10. **A time only with a basis,** and a new one as soon as the old one is wrong.
11. **Anybody can go on.** The request of the release says at any moment what is decided, what is in, what is missing and what comes next, with the commands.

## The order

| When | What |
| --- | --- |
| At the word | What is in, what is out, the hour of the freeze |
| Until the freeze | Everything goes in. `release check` once with most of it |
| At the freeze | `requests` for the last time. What is not armed is out |
| Right after it | The proof of the whole, all parts at the same time |
| The last piece | When it is in, only what it can reach is proved again |
| Then | The skill [`release`](../release/SKILL.md), from `cut` to `publish` |
| When it is out | The home page as a visitor, a few sentences to the owner, cleaning up, and what was late begins |

## When something is wrong in the last hour

- **It hurts a player** (no start, a crash, a lost save, friends who no longer play the same game): mend it, or take out the request that brought it.
- **It does not:** one line under *Not in it yet* or on the next list, and the version comes out.
- **Only the test is wrong:** somebody shows why. "Known" is no reason.

## What has cost us hours

- Two requests that change the same line of a list. Give each thing its own line.
- A request made ready in the moment of a push: its full checks were stopped. `requests` names it.
- A warning of the compiler for browsers and Android. So all systems build before the freeze.
- A busy PC that made a good connection look bad. Measure on a quiet one first.
