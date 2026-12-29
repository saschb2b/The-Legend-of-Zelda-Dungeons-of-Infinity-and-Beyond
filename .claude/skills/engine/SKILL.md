---
name: engine
description: Change the engine in engine/, C++. Use it for a function of GameMaker that is missing or wrong, for the script compiler, the world, drawing, sound, input, files, crashes and speed, and for every question of how GameMaker behaves. For the HD-2D view use the skill look as well.
---

# Work on the engine

1. **Clean room.** Everything here was written from recordings, GameMaker's manual and our own tests. Read no source of another player or editor for GameMaker games, and do not write down what you remember of one. `python3 tools/guide.py engine` names the files of this repository that hold such source.
   Keep searches inside your checkout and the data you have permission to use. A search from a parent directory can read other projects.
2. **Read little:** the row of that section that fits, and the document that it names. For a function `functions`, for something that goes wrong `mistakes`.
3. **What has to come out?** Find that before you write. First the recordings and what [LANGUAGE.md](../../../engine/docs/LANGUAGE.md) and [LIBRARY.md](../../../engine/docs/LIBRARY.md) learned from them, then the manual (manual.gamemaker.io). What neither says is marked *assumed* in the document, and named in the pull request.
4. **A test that fails first** (`tests`), then the smallest change in the file of its subject. Style is in [ARCHITECTURE.md](../../../engine/docs/ARCHITECTURE.md): short functions, no global variables, no exceptions, no warnings.
5. **It runs elsewhere, too:** GCC 10 and 32 bits, Windows, the browser, OpenGL ES 2, a processor that is 15 times slower. Only one part of that is tested here.
   When an effect watches an object, copy values it will need later into `sight.held` while the object exists. The game can remove it before the next picture. Test that moment too.
6. **The document of the folder** says in the same commit what is new, and when a number was measured.
7. `python3 tools/beyond.py check`. It begins with Clang, which refuses trifles that GCC takes.
