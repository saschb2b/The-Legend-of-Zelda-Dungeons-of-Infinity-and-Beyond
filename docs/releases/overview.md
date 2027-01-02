# Release notes

Each release has a page here, `docs/releases/TAG.md`. It is the text of the release on GitHub, and the game shows it under **Updates**. `python3 tools/release_notes.py TAG` prints it as GitHub needs it, with pictures and links at the tag. A version without a page shows its section of `CHANGELOG.md`.

## How a page is written

`python3 tools/beyond.py release plan VERSION` drafts it out of the entries in `changelog.d/`, with a TODO for whatever it cannot know, and says what is still missing. Choose the 5 to 12 entries that a player would try first, and make one highlight of several about the same thing. `CHANGELOG.md` gets the same paragraph with the news and the same highlights from it. The parts of a page:

- **One picture of the game**, a title in one line (`<h2 align="center">`) and one paragraph: what is new for the player, nothing else. Below it one line on where bugs go.
- **`## ✨ Highlights`:** each a `###` with its sentence, a picture and its text.
- **`## 🧭 Everything else`:** a folded block for each area with the number of its entries, each entry in one line.
- **`## 🔧 Fixes`:** plain lines, not folded.
- **A pre-release** begins with one sentence that says so, and links to [Playing on your system](../PLATFORMS.md) and [Playing a pre-release](pre-releases.md) instead of repeating them. It ends with `## 🚧 Not in it yet`, what is missing and what is known to be wrong. Its page says what is new since the one before. The page of the release itself tells everything since the last release, because its players have seen nothing of what lies between.

Pictures are whole frames of the game as a player sees it, in `docs/images/TAG/` with a relative path. Look at each one at full size. The text beside it says what is really in it. Read the page once in the game as well: there it has no pictures, and the words have to do without them.

## The releases

- [Playing on your system](../PLATFORMS.md): files, first start, updates, saves.
- [Updating from a 3.0 beta](pre-releases.md)
- [3.4.0](v3.4.0.md): Keep your map and bags on a second Android screen and share keys in public games.
- [3.3.1](v3.3.1.md): Find a public game for up to 32 players, choose from nine more languages and keep names and invitations off your stream.
- [3.3.0](v3.3.0.md): Try Explorer's Path, give a friend rupees, throw a tower of players and play in Hebrew.
- [3.2.0](v3.2.0.md): Bring your own music and outfits, try clearer menus, see more of the room and play on Xbox Series X and S.
- [3.1.1](v3.1.1.md): Optional update reminders, readable guest menus and current screenshots on Windows.
- [3.1.0](v3.1.0.md): Play together on your home network, try two arcade games, strike with the right stick and time your run.
- [3.0.1](v3.0.1.md): Shop prices stay in view, the controls on an upright phone go back to their usual places, and the first start on Low is quicker.
- [3.0.0](v3.0.0.md): A new dungeon every run in HD-2D. Up to four can play together on one screen or over the internet.
- [3.0.0-beta.7](v3.0.0-beta.7.md): the right colours on Windows, and mends for two who play over the internet.
- [3.0.0-beta.6](v3.0.0-beta.6.md): Two friends in one adventure, over the internet or on one screen, dungeons that rise above their walls, an over-the-shoulder view, an old forest with fog, homes in Rebel Village, and four more languages.
- [3.0.0-beta.5](v3.0.0-beta.5.md): The castle as a hall in the storm, flames that burn, shadows that every fire throws, old trees with bark and roots, wood with a grain, and what the hero lifts is in his hands.
- [3.0.0-beta.4](v3.0.0-beta.4.md): a stick under the thumb, a lamp at the hero's belt, a quick way on after a death, and chests, doors and the pub made anew.
- [3.0.0-beta.3](v3.0.0-beta.3.md): water in every area, snow and fireworks, light that comes back, HDR, W A S D, and a game that waits for your controller.
- [3.0.0-beta.2](v3.0.0-beta.2.md): shadows and sunlight made anew, controllers by their letters, short hints, and the usual file for each system.
- [3.0.0-beta.1](v3.0.0-beta.1.md): the HD-2D view, version 1.2.1 of the original, an engine of our own and one file for each system.
- Up to 2.2.4 the text is in [CHANGELOG.md](../../CHANGELOG.md).
