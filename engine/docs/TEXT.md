# The words of the game

Every word that a player reads stands in `game/text`: English in `en/`, each other language in one file beside it, `fr.po`. Scripts and the program ask for a text by its key. A language needs no line of code and no build. For translators there is [TRANSLATING.md](../../docs/TRANSLATING.md), and `game/text/fr.md` says how the French of the game sounds.

## A new text

1. Put it into `game/text/en`, with a note. The first word of its key names the file: `play.curse.buy` stands in `play.po`.

   ```
   #. What lifts a curse from a treasure chest, in the message, in the bag and in the pause, on one line
   msgctxt "play.curse.buy"
   msgid "Buy {count} shop item"
   msgid_plural "Buy {count} shop items"
   ```

2. Ask for it.

   | | |
   | --- | --- |
   | `Say("play.curse.buy", {count: left})` | A text with its values. `count` also picks the form for one or for many |
   | `SayAll("village.gambler")` | All of `village.gambler.1`, `.2` …, as an array. In every language there are as many, so dice are thrown as before |
   | `Say(["items.orb.fire", "items.orb.ice"][index])` | One of several. Every key stands somewhere as it is, so everybody can find who says a text. None is put together from parts |
   | `texts.say(text::system_update_ready, {{value::version, "3.0"}})` | In C++. A `Sentence` is one that is said later, perhaps in another language |

The build stops, with file and line, if there is no such text, or if a value is missing or too much. `python3 tools/beyond.py text` lists what other languages lack. Whoever writes a new text brings its translations along: `tests/host/test_texts.py` fails while a language of the game lacks one. The game itself says such a text in English.

`Say` and `SayAll` are the only functions of ours that do not begin with `Nova`: they stand in a thousand lines.

**The note** says where one reads the text, who says it, how much room there is, and what a joke plays on. The translator sees nothing else.

**Whole sentences.** Never glue a text from pieces, and never take one apart: other languages have another order. "You got " and a name become `items.got`, "You got {item}!", and every thing has an entry for that place (`items.boomerang.got`: "a Boomerang", "einen Bumerang"). Where two whole texts stand one behind the other, `system.form.*` puts them together.

**Room for more.** A short word becomes twice as long in another language, a sentence by a third. Look for the shorter word first, then for a layout that has room.

## An English text changes

Change it in `game/text/en`. Nothing else. Its translations show the old English above them, so every tool knows that they are old. They stay in the game as long as their values fit, because one sentence that is slightly behind is better than an English one in the middle of a conversation.

| `python3 tools/beyond.py text` | |
| --- | --- |
| `keep KEY` | Only a comma was wrong: the translations are still right |
| `drop KEY` | The meaning is another one now: they go, and the game says it in English until somebody has translated it anew |
| `find WORDS` | Where a sentence stands, in all languages |
| `update` | Brings the files of all languages to the order and the notes of the English |

## What stands in a text

What a translator needs is in [TRANSLATING.md](../../docs/TRANSLATING.md#what-a-text-looks-like). Scripts see `*word*` as `{word}`, and `NovaWords.gml` reads it. `{@action}` stays, and becomes a button when it is drawn (`NovaUIText.gml`). In `{the @action}` the article belongs to the words of the flat view. In a value both are only signs.

**In a message** people say in passing what stands before `|`, or the first sentence if it is short enough (`NovaPassing_Begin`). A page has three lines, an empty line begins the next one, and all other lines break by themselves (`NovaWords_Lines`), 186 pixels of the game's letters wide in both views.

## What is no text

What the game compares, saves, sends or writes into its log has a name of its own and is never a word that somebody reads. `NovaKnown.gml` keeps "LIFT", the statistics send `hero=wolf`, and a tab of the options is called "Display" in every script.

| | |
| --- | --- |
| `beyond_key(text)` | "play.curse.buy", or "" for a text that does not come from `Say` |
| `beyond_value(text, "count")` | What it was said with |
| `beyond_in_english(text)` | The same in English and without its marks: for the log, and for the two sentences that the author keeps in the saves |
| `beyond_capitals(text)`, `beyond_plain(text)` | Capitals for all letters, and letters without their accents. Turkish keeps the dot in i → İ. Use ASCII case for internal names |
| `beyond_unshifted(text)` | A key typed without Shift, including I → ı and İ → i in Turkish |

A sentence of the author's data, what a villager says or what is written on a grave, is found by a checksum (`game/text/authors.txt`, `beyond_authors`), so it does not have to be changed there. What he quotes from others stands in his data only, and its text here is `{text}`.

`check` looks for words that somebody has written into a script again, or into a page of the program (`engine/tools/written_texts.py`). `written_texts.txt` lists those that may be there: the credits, the screens of the old machines, pages for ourselves. It only gets shorter.

## Another language in the middle of everything

A text from `Say` carries its origin behind its last letter: the number of its key and its values. When the player chooses another language, `beyond_speak` goes once through all variables, arrays, structs, lists, maps and grids and puts the same text in the new language in the place of each (`library/said.cpp`). So a shop, a bag and a conversation that are open change at once, and nobody has to think of it.

What somebody has *made* of a text, by cutting it into lines or painting it into a picture, has no origin any more. Whoever keeps such a thing makes it again in `NovaLanguage_Speak`. A `static` list of texts in a function changes with the rest.

**Which language.** The first one of these that is there: `--language`, what the player has chosen in the options, what the device asks for (`system_languages`, which may be for this app alone on Android and with Apple), English. `es-MX` finds `es`, and `pt-PT` finds `pt-BR` (`language/choice.h`). Most handhelds say their language in the environment like every Linux: ROCKNIX, Batocera, Knulli. muOS and ArkOS have it in files of their own (`system/handheld_language.cpp`). In scripted runs, with `--steps`, the device is not asked, so a test speaks English everywhere. The very first page already speaks it.

**Where a language comes from.** `tools/additions.py` packs the files into `beyond.pack`, without notes and English. A file in the folder `texts` beside the saves goes before that, so a translator needs no build.

**A language that is not ready** has one line more in the head of its file, `"X-In-The-Game: no\n"`. No build has it then, neither the game nor what stands around it. It stays in the repository and on the website, so its translators go on, and `text` goes on to say what it lacks.

## Letters

`engine/tools/letters.py` draws the letters that the original's fonts lack: all of Latin-1 and Latin Extended-A in the four colours of the dialogue font, in the small one, and in the serif of our headings. An accent is one drawing that is laid over many letters (`letters.txt`, `letters_small.txt`). It writes the pictures and `game/pictures/letters.txt`, which says what they show, and `font_add_letters` makes a font of them. Run `python3 engine/tools/letters.py` without arguments to redraw just `sNovaSans` for the room and Clear menus. Use the full Alegreya Sans Regular file listed below. The website subset lacks Polish and Turkish letters. When adding letters, update the picture count in `game/additions.txt`. The first page has letters of its own, from the same tool (`app/page_letters.cpp`).

### Japanese letters

Each build reads the texts of the game in `game/text/ja.po`, even while the language is being tried. `tools/letter_pages.py` takes just those signs from `game/pictures/letters_ja.png`, in the order of the file beside it. One grey row holds the ink and shade at 20 × 20 each, then the distances for headings and words in the world at 40 × 40 each. The four colours, the small letters and the first page use the same ink. Touch labels use the last of the three drawings. The same goes for `ko`, `zh-Hans`, `zh-Hant`, `ru` and `he`. Everybody gets the signs for the language list. The rest is read only when the player chooses that language. A sign may be written differently in another region. The local drawing comes first when the menu names have a drawing of it too.

The Russian capitals and small letters have eleven and eight rows of ink, as in the original. `tools/letters_ru.txt` supplies the strokes that differ from Latin. The right edge of the ink determines their advance, including in the headings and on touch buttons. Keep `LetterPages::advance` and `letter_pages.advance` together.

Ordinary builds need no font files. For new signs, put the fonts for that language under `build/fonts/`. The [Japanese licences](../../platforms/licenses/japanese-letters.txt) and [other notices](../../platforms/licenses/more-letters.txt) travel with the game.

| Font | File under `build/fonts/` |
| --- | --- |
| [Fusion Pixel 12](https://github.com/TakWolf/fusion-pixel-font/releases/download/2026.11.10/fusion-pixel-font-12px-monospaced-ttf-v2026.11.10.zip) | `fusion12/fusion-pixel-12px-monospaced-ja.ttf` |
| [Zen Antique](https://raw.githubusercontent.com/google/fonts/main/ofl/zenantique/ZenAntique-Regular.ttf) | `zenantique/ZenAntique-Regular.ttf` |
| [Zen Kaku Gothic New](https://raw.githubusercontent.com/google/fonts/main/ofl/zenkakugothicnew/ZenKakuGothicNew-Medium.ttf) | `zenkakugothicnew/ZenKakuGothicNew-Medium.ttf` |
| [AlegreyaSans-Regular](https://raw.githubusercontent.com/google/fonts/main/ofl/alegreyasans/AlegreyaSans-Regular.ttf) | `alegreyasans/AlegreyaSans-Regular.ttf` |
| [AlegreyaSans-Medium](https://raw.githubusercontent.com/google/fonts/main/ofl/alegreyasans/AlegreyaSans-Medium.ttf) | `alegreyasans/AlegreyaSans-Medium.ttf` |
| [NotoSansCJKkr-Medium](https://raw.githubusercontent.com/notofonts/noto-cjk/main/Sans/OTF/Korean/NotoSansCJKkr-Medium.otf) | `notosanskr/NotoSansCJKkr-Medium.otf` |
| [NotoSansCJKsc-Medium](https://raw.githubusercontent.com/notofonts/noto-cjk/main/Sans/OTF/SimplifiedChinese/NotoSansCJKsc-Medium.otf) | `notosanssc/NotoSansCJKsc-Medium.otf` |
| [NotoSansCJKtc-Medium](https://raw.githubusercontent.com/notofonts/noto-cjk/main/Sans/OTF/TraditionalChinese/NotoSansCJKtc-Medium.otf) | `notosanstc/NotoSansCJKtc-Medium.otf` |
| [NotoSerifCJKkr-SemiBold](https://raw.githubusercontent.com/notofonts/noto-cjk/main/Serif/OTF/Korean/NotoSerifCJKkr-SemiBold.otf) | `notoserifkr/NotoSerifCJKkr-SemiBold.otf` |
| [NotoSerifCJKsc-SemiBold](https://raw.githubusercontent.com/notofonts/noto-cjk/main/Serif/OTF/SimplifiedChinese/NotoSerifCJKsc-SemiBold.otf) | `notoserifsc/NotoSerifCJKsc-SemiBold.otf` |
| [NotoSerifCJKtc-SemiBold](https://raw.githubusercontent.com/notofonts/noto-cjk/main/Serif/OTF/TraditionalChinese/NotoSerifCJKtc-SemiBold.otf) | `notoseriftc/NotoSerifCJKtc-SemiBold.otf` |
| [PT_Serif-Web-Bold](https://raw.githubusercontent.com/google/fonts/main/ofl/ptserif/PT_Serif-Web-Bold.ttf) | `ptserif/PT_Serif-Web-Bold.ttf` |

From the same Fusion Pixel archive take the files ending in `-ko.ttf`, `-zh_hans.ttf` and `-zh_tw.ttf` for Korean, Simplified Chinese and Traditional Chinese respectively. Their Noto regions are KR, SC and TC. The file ending in `-latin.ttf` supplies any extra signs in Russian.

With Pillow installed, run `python3 engine/tools/letters.py --pages game/text/ja.po` and commit the two changed files in `game/pictures/` with the words. To draw them all again, move both files aside first. With the fonts at hand the packer can draw a missing sign for a trial build. A build without them names what is missing. The host tests check the saved drawings of every sign.

One command updates the four new sheets from the catalogues, including words that changed during proofreading.

```sh
python3 engine/tools/letters.py --pages game/text/ru.po game/text/ko.po game/text/zh-Hans.po game/text/zh-Hant.po
```

For another language with square signs, add its name to `NAMES` in `letter_pages.py` and its fonts to `make_rows` in `letters.py`, then make its drawings the same way.

### Hebrew

The 27 unpointed letters, including final forms, have our own drawings. The pixels for Classic are in `tools/letters_he.txt`. Clear and headings use the strokes in `tools/letters_he.py`. Like Cyrillic they are measured to the last stroke. To redraw a sheet, move both `letters_he` files out of `game/pictures` and run `python3 engine/tools/letters.py --pages game/text/he.po` with Pillow. No font files are needed.

Keep [the translation](../../game/text/he.md) in reading order. Break lines and choose plural forms before drawing them. `core/reading_order.cpp` handles lines with Hebrew letters. It keeps Latin phrases, paths and signed numbers together. The digits on the treasure map have lines of their own and stay in order. A line with no Hebrew stays as it was.

The first page, touch labels and ordinary drawing ask for this order themselves. Scripts use `beyond_visual_line` before splitting a line into gold words, buttons and kerned runs. `beyond_draw_letters` draws a run already in screen order. Each answer has its own run so its arrow and touch area stay with it. Speech starts at the right and appears towards the left. Short notices still stand in the middle.

For a quick check, use `shot sword --at 1:4 --language he --do "215 call NovaUI_Say sword" --shots 265` and again with `--quality 0`. Try `map`, `warning` and `grave` in place of `sword` to check the number sequence and both arrows.

### Where lines end

The game breaks a line at a space, or between signs in kana, Han or Hangul. `core/line_words.h` holds the table for the game and for `tools/measure.py`. A row gives a kind of sign, the kinds that may follow it on a new line, and its signs. The first matching row counts. Write a range with a hyphen between its two ends.

`line_words` gives the pieces of one paragraph. It keeps a real space at the beginning of the next piece, so joining them gives the original text. Drop that space only at the beginning of a new line. The first page and the drawing of text ask it directly. Scripts ask `beyond_line_words(text)`, which gives `undefined` when the old split at spaces suffices. A button or a word in gold stays whole, with a following particle if there is one. A word too wide for a line stays whole too, so that the tools can name it.

With Hangul, `line_end` prefers the last space that fits. Only when a word itself is longer than the line can it break between syllables. With Han alone the last permitted break wins, leaving three signs for the final line when possible. A closing sign such as 。 or 」 stays with the preceding word and an opening sign like 「 with the following one.

With kana, `line_end` prefers punctuation, a space and the change from hiragana to the next word. An お or ご stays with its noun, and 切り替え stays in one piece. If no such break fills half a line, any permitted break will do. Leave at least three signs for the last line when possible. The scripts measure their own coloured words and buttons, then ask `beyond_line_end` which break to use.

The box of a message keeps one pixel free on a line it breaks itself. Each sentence stays together. If another sentence would overflow, the rest of the page stays empty. In the flat view a question leaves the third line for the answers. Run `python3 -m unittest discover -s tests/host -p test_texts.py -k whole_sentences` to check all languages. A failure gives the language, key, page and words around the break. This includes item descriptions and the combinations of curse effects and tasks. Words said in passing use the same breaks, but balance the two lines above a head.

A space before `!` in French is narrow, and no line ends there. Translators write a plain one, and `text update` makes the right one of it.

## Longer words

German needs a third more letters than English, and a word goes on in the next line only on the title of the map, where its text has a `\-`. In this order:

1. **A shorter word.** `game/text/en/space.txt` says how much space a text has where it stands, and `text` which translation needs more, and how much. Nobody has to start the game for that. Whoever moves something on a page looks into this file, too.
2. **Smaller letters.** `NovaUI_Fitting(text, width, size)` gives the size at which a text fits. Buttons, tabs, the names of rows and of things use it. English fits everywhere, so it always has its full size.
3. **More space.** A question grows with its lines, and a list goes on on the next page. What people say needs nothing: it gets one page more.

## Looking at it

| | |
| --- | --- |
| `beyond.py tour --language fr --pictures` | All pages in French, and what is cut off or lies over something else |
| `beyond.py tour --language xx` | In the made-up language: every vowel has an accent, every text is as long as a translation may be there, and all stand between « and ». Whatever is not so stands in no file |
| `beyond.py tour --language xx --change` | The game speaks English and changes for each picture, as somebody would who chooses the language there |
| `beyond.py shot NAME --language some/it.po …` | One scene in the language of a file |

## Outside of the game

| | |
| --- | --- |
| Before the original is there: the first page, updates, what goes wrong | The same texts (`start.*`, `system.*`), from the program |
| The page around the game in a browser | `browser.*`: `platforms/build.py` writes them into `words.js` |
| The entry in the list of apps, Setup on Windows | `setup.*`: the same tool writes them in all languages |
| Two words in pictures of the original, "SOLD OUT" and "LIFE" | `NovaSign.gml`. In other languages the word stands on the same board |
| PAUSE, BAG and STATUS on the glass of a phone | `TouchPicture::name`, with letters of their own ([SYSTEM.md](SYSTEM.md)) |

**English stays** what no player reads as part of the game: the log, error reports, names of files, `scene.py`. And the logo, the screens of the old machines, the names of the drinks and of people, and the notes to a release.

## Its parts

| | |
| --- | --- |
| `compiler/texts.py` | Makes the English words a part of the program: a table, `language/keys.h` for C++, and `texts.json` for the compiler of the scripts |
| `compiler/words.py` | Checks `Say` and makes numbers of keys, so drawing a text costs no search |
| `language/` | Reads `.po` files, counts by the rule of each language, says texts, and chooses a language |
| `library/languages.*`, `library/said.*` | Finds the files, and the functions for scripts |
| `tools/po.py`, `tools/translations.py` | The files for tools, and the command `text` |
| `tools/seen_texts.py` | Judges what `tour` has seen |
