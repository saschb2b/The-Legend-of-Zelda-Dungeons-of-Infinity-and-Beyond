---
name: look
description: Change how this game looks, moves or reads, from rooms, light, water, plants and figures to hearts, messages, menus and the title. Use it for every wish like "X should be more beautiful", "X is too small" or "floor 7 needs something of its own", for going on with the look in general, and before judging pictures of the game.
---

# Work on the look

A first version that works is where the work begins. Keep notes in `build/notes.md`: what you saw, chose and threw away.

## 1. See it before you read code

- Open the yardstick at full size: `python3 tools/beyond.py shot yardstick --shots 420`. What you make has to come from the same hand.
- `python3 tools/guide.py picture real world judge stage places cost` and the key of the topic, which `start` names, with the picture in it. For hearts, messages, hints and pages also `interface decisions`.
- Look at the thing in the game: `find` for its rooms, `shot` and `film` for every state of it, then the same with `--quality 0`. Compare with the flat view what a player has to know: `tell` measures it.
- Now the code: the files that the topic names, its section in the documents of the engine, and `git log -5 -- FILE`, which often says why it is as it is.

## 2. Take stock

- List what disturbs, the worst first, in the words of a player. The wish is one line of it, and often not the worst. The weakest thing in a picture comes before the best one.
- Choose three or four scenes that show it best and keep their commands. They are the *before*, and the pictures of the pull request.
- No thing was named, only "go on"? Film the way of a player at 640x480: title, menu, the storm, the wall, the first rooms, a fight, a shop, a death. The first thing that disturbs is the work, then what `world` says sticks out.

## 3. Rounds

- Say in one sentence what a player will notice afterwards. If you cannot, the idea is not good yet.
- Largest gain first. Try quickly, look, throw away. Numbers and shapes are found by looking, not by thinking.
- After each round open the pictures at full size and answer the questions of `judge`: three sizes, `--before`, a film with its strip.
- Plan at least three rounds. Stop when the top of the list is gone, not when it works.
- Qualities 3 and 4 show all of it, 1 and 2 the same shape in a simpler light. Then the neighbours: other floors, dark rooms, wide and upright screens.
- Is it seen in more than one area? Then `world --before`. One world, and each area a place of its own: what jumps out of its area steps back, also if it is the best thing in it.

## 4. Somebody else looks

If you can start an agent, give a fresh one the pictures at full size, a strip and `docs/DIRECTION.md`, and ask only: "What disturbs, the worst first?" Do not say what is new. Otherwise open everything once more at the end and answer that yourself. What comes out is the next round, or stands under **Open**.

## 5. Finish

- `cost` where it is most expensive, then `check` in the background.
- A rule that a program can test gets a small test (`tests`). How it works and how one adds to it goes into the document of the engine.
- `docs/DIRECTION.md` changes only when a floor has got something of its own, or when the owner has decided something.
- The pull request (skill `pr-description`) shows before and after, with the sheet of `world --before` for what more than one area has, and names under **Open** where the work is weakest.
