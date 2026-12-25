# Statistics: what we count, and what for

A number is counted because it answers a question on which somebody acts. Everything goes to the owner's own [Umami](https://umami.is), `umami.saschb2b.com`. It sets no cookies and keeps no address: address and system become one number that changes every month, and that number is all that holds the events of one visitor together.

| Website in Umami | ID | Host in the reports |
| --- | --- | --- |
| The page on GitHub | `a6d39055-3396-4ebc-8686-1779db6378f3` | `saschb2b.github.io` |

## The website

*Where do visitors come from, which button do they take, which download, and does whoever takes "Play in browser" get into the game?*

Every page has two scripts for this. [statistics.js](../web/statistics.js) comes before those of the page and only listens. Umami's own comes last, so nothing waits for it, and it sends nothing from any other address than `saschb2b.github.io`. The tag is the version: that of the newest release on the home page, that of the game on the pages where one plays.

| Event | When | What it says |
| --- | --- | --- |
| a view | A page is opened | |
| `go-play` | A link to the game in the browser | `from`, and `platform` if it is the button for one |
| `download` | A link to a file | `platform`, `file`, `version`, `from` |
| `go-download` | The button that leads to the page where the download for the Switch is made | `platform`, `from` |
| `outbound` | A link that leads elsewhere | `to`: `github`, `releases`, `issues`, `changelog`, `guide` or the name of the host. `from`, `platform` |
| `navigate` | A link to a part of the same page | `to`, `from` |
| `screenshot` | A picture is opened | `file`, `from` |
| `play-start` | A visitor starts the game, or an installed app starts it by itself | `kept`: whether the original is in this browser already. `app`: whether it was opened from the home screen |
| `play-loaded` | The original has arrived. Not told if it was there | `seconds` since the start |
| `play-open` | The first pictures of the game | `seconds` since the start |
| `play-failed` | No game came of it | `what`: `network`, `server` (PortMaster does not answer), `original` (it is not the file we know), `program` (one of our files is missing), `webgl`, `storage`, `stopped` (the program ended) or `other` |

- `from` is `nav`, `hero`, `footer` or the `id` of the section in which the link stands. `platform` is what the visitor has chosen beside it. Both are found by what a link points to and by where it stands, so a new page needs no marks for them.
- Umami lists every value that it has got. So times are one of 1, 2, 3, 5, 10, 20, 30, 60, 120, 300 and 600 seconds, rounded up.
- A page tells something of its own with `window.tellUmami?.('play-open', {seconds: 4})`. The question mark matters: whoever blocks the script plays all the same.
- We do not use Umami's marks for links (`data-umami-event`). With them each link waits for Umami's answer before it leads anywhere.

**In Umami:** *Funnel* with `go-play`, the path of `/play/`, `play-start` and `play-open` shows where people get lost. *Events*, tab *Properties*, shows `platform` of `download`, `to` of `outbound` and `what` of `play-failed`. *Overview* has where they come from. The filter `tag` compares two versions.

**To try it:** `python3 -m unittest tests.host.test_website` clicks through the home page in Chrome, with a stand-in for Umami. Nothing is sent from `localhost`.
