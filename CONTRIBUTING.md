# Taking part

Thank you for wanting to help. You need not be a programmer for it: a good report from a handheld that we do not have is worth as much as a repair.

- **Something is wrong:** [tell us](https://github.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/issues/new?template=bug.yml). Two sentences and a picture are often enough.
- **You have an idea:** [write it down](https://github.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/issues/new?template=idea.yml), also if it is only half a one.
- **You want to change something yourself:** read on.

## What is welcome at once

Just open a pull request for one of these:

- **Something that is broken** works again.
- **Your device** plays better: a handheld, a phone, a controller, a screen of an odd shape.
- **Words** in the game, on the website or in these pages are clearer or right.
- **The game in your language.** All its words are in one file, which you can write without building anything, and half a language is welcome, too. [Translating the game](docs/TRANSLATING.md) leads you through it.
- **Tests** for something that had none.

## What needs a word before

Write [an idea](https://github.com/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/issues/new?template=idea.yml) first and wait for the answer, so that you do not work for nothing. The owner decides these:

- **How the game plays:** rules, balance, items, enemies, controls.
- **A new look** of something that is there already. [Change a model in Blender](docs/MODELS.md) shows how to try your idea in the game. [The direction](docs/DIRECTION.md) says where the looks go and what was refused.
- **A new system,** a new page or a large change of the engine.
- **A new dependency.** SDL2 and one small decoder for sound are the only ones, so that the game runs everywhere.

## What never goes in

This repository can only stay free for everybody if we know where every line and every picture in it comes from.

- **Nothing out of other players or editors for GameMaker games,** and nothing from memory if you have read their source. Our engine is written from what GameMaker's manual says and what we have measured.
- **Nothing out of a decompiled game** and none of Nintendo's files.
- **No generated pictures, sounds or music,** and none of somebody else, also if they are free to use. Ask before.
- **No files of the original game,** no saves of players, no names, addresses or passwords.

[AGENTS.md](AGENTS.md#what-always-holds) has all of it.

**The licence.** What you send comes under [this project's licence](LICENSE), the GPL-3.0, so everybody may use and change it. The owner of the project may also publish it under other terms, for example to use a library that does not allow the GPL. We ask for that because the terms of one part could otherwise keep the whole game from something good for it, and nobody could change them any more.

## From a fresh copy to a picture

The tools run on Linux with Python 3.11 or newer. We have not tried them on Windows or on a Mac. On Debian and Ubuntu:

```sh
sudo apt install git cmake ninja-build g++ ccache libsdl2-dev libegl-dev libgles-dev ffmpeg python3-pil
git clone https://github.com/YOU/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond.git    # your fork
cd The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond
python3 tools/beyond.py shot village --at 6:2
```

The last line gets the original game from PortMaster, builds the engine and leaves a picture of the village in `build/scenes/village/sheet.png`. That takes about ten minutes the first time and seconds afterwards.

```sh
python3 tools/beyond.py play 6:2      # the same place to walk around in
python3 tools/guide.py start          # which files and pages a wish is about
```

The scripts of the game are in [`game/`](game/README.md), the engine and the view are in [`engine/`](engine/README.md), and [the guide](docs/GUIDE.md) says how to get to any moment of the game.

## Before you send it

```sh
python3 tools/beyond.py shot village --at 6:2 --before     # before and after, side by side: build/pairs/village.png
python3 tools/beyond.py check                              # everything that your change needs, in the background it takes some minutes
python3 -m unittest discover                               # the tests of tools and pages
```

If a player notices your change, it gets a line in [`changelog.d/`](changelog.d/README.md).

## The pull request

It has one shape for everybody, and the form for it is there when you open one:

1. **One or two sentences:** what was wrong or missing, and what a player sees now.
2. **What changed,** in a few points.
3. **Proof:** pictures before and after for what one sees, numbers for speed, a few lines of a test for the rest.
4. **Checked:** what you have really run or tried.
5. **Adventures and saves, what is open,** and two lines to tick: it is your own work, and its licence.

[Pull requests](docs/PULL-REQUESTS.md) shows an example and how the pictures are made.

## What happens then

**A person reads every request, and that can take a few days.** No program answers you here. The owner looks at all of it, or has it looked at: the text, the pictures, the code and the game itself. You hear what is good, what is still missing and why. For your first pull request the tests on GitHub begin when we have looked at your changes. You need not do anything there for it to be merged. Your name stays with your commits, and players get it with the next release or pre-release.

## With an agent of your own

You are welcome to work with one. It reads [AGENTS.md](AGENTS.md) and uses the skills in `.claude/skills/`, which every agent can read as plain text. You have looked at the pictures yourself, you know what the change does, and you answer for it.
