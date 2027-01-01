# Polish

How the game speaks Polish. Whoever changes `pl.po` reads this first, so that ten hands sound like one.

## Who says *ty*, who says *pan/pani*

- **Everybody says *ty* to Link**, including villagers, shopkeepers, prisoners, fairies and a dead king.
- **Signs, books, menus, options and messages use *ty* or impersonal forms** (infinitives, nouns, present tense). Only the call centre uses polite formal speech, avoiding gendered *pan/pani*.
- **No menu or UI message assumes the player's gender.** Polish past tense and adjectives mark gender, and the hero can be a girl, a monkey or a penguin. Use present tense (*Zdobywasz {item}!*), imperatives, infinitives or nouns.

## Tone

Short, dry, a little cheeky, as the English is. Jokes become Polish jokes of the same weight in the same place. Nothing explains or hints more than the English. Frogs say „kum”. The philosopher's thoughts and the bird's line are original Polish absurdities.

## Words of the series

The series has no official Polish version; these follow what Polish Zelda players use.

| | |
|---|---|
| rupee | rupia (`1 rupia`, `2 rupie`, `5 rupii`). The gem ruby is „rubin”, so there is no clash |
| Hyrule Castle | Zamek Hyrule |
| Master Sword | Miecz Mistrzowski |
| hookshot | hak z linką |
| boomerang | bumerang |
| Lon Lon Milk | mleko Lon Lon |
| Moon Pearl | Perła Księżyca |
| kinstone piece | kamień więzi (one puts two halves together: „połączyć”) |
| spin attack | atak wirowy |
| Wallmaster | Wallmaster |
| heart container | pojemnik serca |
| health potion, magic potion | eliksir życia, eliksir magii |
| Triforce shield, mirror shield | Tarcza Triforce, Lustrzana Tarcza |
| power gloves | Rękawice Mocy |
| medallion | medalion (e.g. Medalion Bombos) |
| Cucco | cucco |
| Lanmola, Moldorm, Agahnim, Zora, Sarlacc | the same (declined naturally in Polish where needed) |

## Words of this game

| | |
|---|---|
| player (who has a save) | profil |
| records | rekordy |
| floor | piętro |
| bag | torba (slots: miejsca w torbie) |
| bag of bombs, food, gems/treasure, pendants | torba na bomby, na jedzenie, na skarby, na amulety |
| rod | różdżka |
| pendant, ring, orb | amulet, pierścień, kula |
| wishing stone, wishing pond | kamień życzeń, staw życzeń |
| magic refill | fiolka magii |
| dwarven mining town | Kopalnie Krasnoludów |
| charger, on the map | ładowanie |
| spare key, master key | zapasowy klucz, klucz główny |
| health, magic | życie (or zdrowie), magia |
| Pendant of Health, of Revival, Ring of Health | Amulet Zdrowia, Amulet Wskrzeszenia, Pierścień Serc |
| curse, fairy, boss, dungeon | klątwa, wróżka, boss, loch |
| arcade machine | automat |
| Save Tent | namiot zapisu |
| button, key (of a keyboard) | przycisk, klawisz |
| action button | przycisk akcji |
| equip, drop | Załóż, Wyrzuć |
| save, lost save | zapisz (never „napisz”); a save is lost („przepadnie”), never „ends” |
| Quit to title | Ekran tytułowy (never bare „tytuł”) |
| D-pad, stick, controller | krzyżak, gałka, pad (or kontroler) |
| update, download | aktualizacja, pobierz |
| flat view, HD-2D view | widok klasyczny, widok HD-2D |
| On, Off | Wł., Wył. (Tak / Nie for yes-no questions) |
| Automatic | Auto |
| Low, Medium, High, Best | Niska, Średnia, Wysoka, Najwyższa |
| Second Quest, Master Quest, Game Over, Benchmark | Druga Wyprawa, Master Quest, Game Over, Benchmark |

The drinks of the machines keep their names, and so do Pezo, Merv, Billy, Brad and Don. The names of trades are translated: Kelnerka, Barman, Bibliotekarz, Kierownik, Sklepikarz.

## Signs

- Polish quotation marks „…” (and «…» inside if needed). The name of a choice in the middle of a sentence stands in „…”: „Auto” dopasowuje się do urządzenia.
- Where `{quality}` or `{name}` stands in a sentence, frame it so every value agrees grammatically (`Jakość „{quality}”`, `z graczem {name}`).
- The decimal sign is the comma.
- Diacritics also on capitals: Ą Ć Ę Ł Ń Ó Ś Ź Ż.
- Sentence case in menus, buttons and rows, never English Title Case.
- Three plural forms: `[0]` for 1 (`1 rupia`), `[1]` for 2–4, 22–24… (`2 rupie`), `[2]` for 0, 5–21, 25–31… (`5 rupii`). Where no number precedes a plural (`items.orb.*`, `items.food.*`), forms `[1]` and `[2]` use the standalone plural (`Kule Ognia` / `kule ognia`).
- After „Zdobywasz” (`items.got`), every `….got` stands in the accusative case (biernik), lowercase unless a proper name: „eliksir życia”, „*łuk*”, „Miecz Mistrzowski”.

## Where there is little room

One short imperative or noun on buttons and foot hints: Wybierz, Wróć, Info. The verb above an interactive thing is a single short imperative: Podnieś, Rzuć, Rozmawiaj, Otwórz. A line in the bag has about 24 letters, a row of the options about 18. Use `\-` only when a long word cannot be shortened and must break in a tight spot.
