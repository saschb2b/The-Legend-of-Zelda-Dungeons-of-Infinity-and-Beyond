# Translating the game

Every word that a player reads stands in one file for each language. Whoever wants the game in another language, or a better sentence in one that is there, changes that file and looks at it in the game a minute later. Nobody has to program, and nothing has to be built.

## A new language

1. **Get the file.** The [website](https://saschb2b.github.io/Dungeons-of-Infinity-and-Beyond/texts/) has `new.po` with all texts in English, and one file for each language that is there. Call yours like the language: `it.po`, `nl.po`, `pt-BR.po`.
2. **Fill in its head.** It asks for the name that the language has for itself ("Italiano"), your name for the credits, and how the language counts. For the last one copy the line of your language from [this list](https://docs.translatehouse.org/projects/localization-guide/en/latest/l10n/pluralforms.html).
3. **Translate.** [Poedit](https://poedit.net), Weblate and similar programs open the file, and so does every editor. Whatever you leave empty is English in the game, so begin wherever you like. `village.po` in `game/text/en` is the most fun.
4. **Look at it.** Make a folder `texts` [beside your saves](PLATFORMS.md#where-your-saves-lie), so in `savedata`, and put the file in there. Start the game and choose your language in **Options > Game**, in the first row. After every change choose another language there and then yours again: the game reads the file anew.
5. **Send it.** Open a pull request with the file in `game/text/`, or an [issue](https://github.com/saschb2b/Dungeons-of-Infinity-and-Beyond/issues) with the file attached. Half a language is welcome, too.

If something in the file cannot be used, that one text stays English, and `log.txt` in the game's folder says which line it is and why.

## What a text looks like

```
#. The guard at the entrance of the village
msgctxt "village.guard.welcome"
msgid "Welcome to the Rebel Village! No shenanigans or you'll be sent to the Sarlacc pit."
msgstr "Bienvenue au village rebelle ! Pas d'entourloupe, ou c'est la fosse du Sarlacc."
```

`#.` says where one reads it and what a joke plays on. `msgctxt` is its name, which stays. `msgid` is the English, `msgstr` is yours.

| In a text | |
| --- | --- |
| `{count}` `{item}` | Something that the game fills in. Put it where your language wants it. No others than the English has |
| `*magic mushroom*` | Stands out in gold. Mark the same thing |
| `{@action}` `{@sword}` | The picture of a button, or "action button" in the flat view. An article stands in front of the @, as in `{the @action}`: only the words have it, and in the case that your language needs there, `{dem @action}` |
| `\n` | The line ends here. All other lines break by themselves |
| `\n\n` | Here begins the next page of a message. A page holds three lines of whole sentences. Keep the final question to two lines to leave room for the answers |
| `\|` | People say what stands before it as the hero walks by, so put it behind a sentence or a comma. It is never seen |
| `(Brad) ` | At the beginning of a page: who says it. Use the spelling in `play.names` for the speaker and `menus.setup.heroes` for a playable hero |
| `^` | Ends a title |
| `\-` | A long word may break here where it has little space, as in the title on the map: `Schloss\-keller`. Everywhere else nobody sees it |
| `msgstr[0]` `msgstr[1]` | The forms for one and for many, by the rule in the head |

In Japanese, write without spaces between words. Between sentences after ！ or ？ put one Japanese space (U+3000). It takes half a cell in the pixel letters and a third in the smooth ones, and goes away at a line break. The game keeps small kana and closing punctuation with the sign before them, and keeps an opening bracket with the sign after it. A number, a Latin word, a button or a word in gold stays whole.

Buttons, rows and hints have little space, so look for the shorter word first. `python3 tools/beyond.py text it` measures every text and says which ones are too wide for their place. GitHub does the same with every pull request, and the page of its checks has the list.

## How it should sound

- **Translate what is meant.** A joke becomes a joke of the same weight at the same place, even if it is another one.
- **Say no more than the English does.** The game wants to be discovered. Where the English only hints, you only hint.
- **Keep names consistent** with the translation guide for your language and the words players see in the game.
- **Where the English is nothing but `{text}`,** somebody is quoted whose words we do not publish. Write something of your own there, as odd as its note says.
- Before you edit a translation, read its guide to tone, forms of address and names. Start a guide when you add a language.
  [Brazilian Portuguese](../game/text/pt-BR.md), [Dutch](../game/text/nl.md), [French](../game/text/fr.md), [German](../game/text/de.md), [Hebrew](../game/text/he.md),
  [Italian](../game/text/it.md), [Japanese](../game/text/ja.md), [Korean](../game/text/ko.md), [Polish](../game/text/pl.md), [Russian](../game/text/ru.md),
  [Simplified Chinese](../game/text/zh-Hans.md), [Spanish](../game/text/es.md), [Traditional Chinese](../game/text/zh-Hant.md) and [Turkish](../game/text/tr.md).
- The screens of the old machines, the names of the drinks and of people, and the logo stay as they are.

The game has all letters of the Latin alphabet with their accents, from Portuguese to Polish and Turkish. Another alphabet needs letters first: open an issue, and we draw them.

## With a copy of the repository

| | |
| --- | --- |
| `python3 tools/beyond.py text` | All languages: how much is there, what is missing, old or wrong |
| `… text it` | One language, with every text that somebody has to look at and its line |
| `… text new it` | Begins `game/text/it.po` |
| `… text update it` | Brings a file to today's English: new texts, their order and their notes. What has been translated stays |
| `… text find dragon` | Every text with this word, in all languages |

When an English sentence changes, its translations stay in the game and count as old until somebody has looked at them.

The Japanese, Korean and Chinese packs only include the characters used in their texts. If a translation needs a new character, [add its drawings](../engine/docs/TEXT.md#japanese-letters) and build again before trying the new file.

## The home page

Copy [site.en.json](../game/text/site.en.json) to `game/text/site.CODE.json`, with the same language code as the game. Keep the keys in order. Write the name of the language in that language, and its locale as in `fr_FR`. A heading needs fewer words than a paragraph. Try the longer buttons on a phone.

When you add a sentence to English, run `python3 -m unittest tests.platforms.test_site.SiteTest.test_home_pages`. It lists every file and key that still needs a translation. The page uses English for missing or blank texts until you fill them in.

Introduce Beyond by its own name. Describe what the hero is doing in pictures, including in the text read by screen readers. Use the same wording in search and share previews.

Keep `@@VERSION@@` and `@@LANGUAGES@@`. The latter becomes the list of languages in the game. The note beside the downloads disappears when the game's translation is enabled. Two stars mark the gold word in each caption or the link in the note without JavaScript. Keep the spaces that join the short phrases in the installation instructions.

When a heading changes, check its letters in the browser, including all eight choices in the downloads. The small fonts in [web/fonts](../web/fonts/) hold just what the headings use. Japanese uses Zen Antique, Korean and Chinese use Noto Serif CJK SemiBold for their region. Russian uses a subset of PT Serif Bold named Beyond Serif. Polish and Turkish add the letters missing from the Latin subset of Cinzel. Their licences lie beside the fonts.

`python3 -m unittest tests.platforms.test_site tests.host.test_website` checks the pages and their links. The root follows the browser's languages until a visitor chooses one. Each translated address always opens in its own language.
