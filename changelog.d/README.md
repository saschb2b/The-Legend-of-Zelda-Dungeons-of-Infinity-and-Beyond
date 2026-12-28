# Entries of the next release

Whatever a player notices gets an entry, in the pull request that brings it. Each pull request writes a file of its own here and never into `CHANGELOG.md`: if all wrote there, each merge would put every other open pull request into a conflict.

- **Name:** `changelog.d/AREA/TOPIC.md`, the area where the player meets the change and the topic in a few words, for example `village/roofs.md`.
- **Area:** one of these folders. A release lists them in this order, each with its heading (`AREAS` in `tools/changelog.py`).

  | Folder | Heading | For |
  | --- | --- | --- |
  | `adventure` | The adventure | Rules, items, enemies, bosses, saving |
  | `village` | Rebel Village and its arcade | Shops, people, machines and mini-games |
  | `looks` | Looks and sound | Both views, light, weather, effects, sounds |
  | `interface` | Title, menus, map and status | Every page and every word on the screen |
  | `controls` | Controls, touch and vibration | Buttons, the touch screen, controllers |
  | `platforms` | Handhelds, PCs, phones and the browser | One system alone, speed, windows, turning a phone |
  | `updates` | Installing and updates | The first start, updates, saves of older versions |
  | `fixes` | Fixes | Something broken that works again, with nothing new to see |

- **Content:** as `CHANGELOG.md` shows it: `- **A sentence in bold that stands for itself.** One or two more for players.` Further lines of an entry begin with two spaces, a file may hold several entries and no empty line. The page of a release may show only the sentence in bold. Links begin at the root of the repository (`docs/PLATFORMS.md`).
- **Words:** for somebody who plays the game. No names of functions, no numbers of builds. What only we see (tests, tools, documents) has no entry.
- **Check:** `python3 tools/changelog.py check`, which the host tests run as well. `python3 tools/changelog.py` prints what the next release holds.
- **Release:** `python3 tools/beyond.py release cut VERSION` moves all of it into `CHANGELOG.md` and deletes the files. How the page for players is made from it is in [docs/releases/overview.md](../docs/releases/overview.md).

The scheme is that of [Open Work Work](https://github.com/saschb2b/open-work-work/blob/dev/changelog.d/README.md), as the owner wishes.
