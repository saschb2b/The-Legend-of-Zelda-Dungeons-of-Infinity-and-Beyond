# Hebrew

How the game speaks Hebrew. Whoever changes [he.po](he.po) reads this first. The file is complete, but the game cannot show it yet: it has no Hebrew letters and writes from left to right only. Until then its head says `X-In-The-Game: no`.

## Who speaks how

- **Menus, options and messages of the game never tell whether the player is a man or a woman.** Without vowel points many words serve both: `קיבלת`, `השגת`, `שלך`, `אותך`, `לך`. Where a verb would tell, take the infinitive (`לשחק`), a noun (`בחירה`) or `יש ל…`, `אפשר ל…`, `כדאי ל…`. Beware of `עליך`, `אחריך` and `בלעדיך`: a woman would read `עלייך`. No `אתה`, no `לחץ`, no slashes as in `בחר/י`.
- **People speak to Link as to a boy,** as they do in the series: `אתה`, `תביא לי`. Where it costs nothing, a sentence without gender is better, since the hero can be a girl or a penguin.
- **Signs** use `יש ל…` or `נא ל…`.
- **A button over a thing, a row and an answer are infinitives:** `לפתוח`, `להרים`, `לקנות`. A hint at the foot of a page is a noun: `בחירה`, `חזרה`, `ביטול`.
- **The dead king and the fairy queen** speak a higher Hebrew, but one that everybody understands. Agahnim boasts in plain words.
- **Everybody else speaks as people do today:** short, blunt and a little cheeky. `איך בא לי`, `מה נסגר איתך` and `יא פראייר` are at home here. Two short sentences are better than one long one, and a sentence that sounds translated is written anew.

A joke has to be funny in Hebrew. It may become another joke at the same place, and a twist at the end is worth more than being close to the English. What is written on a tombstone rhymes where the English does. Fred, who baked bread, is called `חיים` here, because it has to rhyme and because he is dead. The philosopher and the bird have lines of our own.

## Words of the series

There is no official Hebrew version, so these are ours.

| | |
| --- | --- |
| Link, Zelda, Agahnim, Hyrule | לינק, זלדה, אגאהנים, היירול |
| Lanmola, Moldorm, Zora, Sarlacc | לנמולה, מולדורם, זורה, סארלאק |
| rupee | רופי, the same for one and for many |
| Master Sword, Master Quest, Second Quest | חרב המאסטר, מסע המאסטר, המסע השני |
| hookshot, boomerang | אנקול, בומרנג |
| Triforce Shield, Mirror Shield | מגן הטרייפורס, מגן המראה |
| Moon Pearl, Bombos Medallion | פנינת הירח, מדליון בומבוס |
| Lon Lon Milk | חלב לון לון |
| kinstone | אבן זוג, plural אבני זוג. A play on `בן זוג`, a partner: it looks for its other half. To fuse is `לחבר` |
| heart container | מכל לב |
| spin attack | מתקפת סחרור |
| Wall Master | יד הקיר |
| cucco | קוקו |

## Words of this game

| | |
| --- | --- |
| Rebel Village, Catacombs, Dwarven Mining Town | כפר המורדים, קטקומבות, מכרות הגמדים |
| dungeon, floor, boss, curse | צינוק, קומה, בוס, קללה |
| adventure, quest | הרפתקה, מסע |
| player who has a save | פרופיל. Whoever plays is שחקן |
| records | שיאים |
| bag, inventory slot | תיק, מקום בתיק |
| bag of bombs, treasure, food, pendants | שק |
| pendant, ring, rod, tunic, cape | תליון, טבעת, שרביט, טוניקה, גלימה |
| orb | גולה. `כדור אש` is a fireball |
| health, magic, magic meter | חיים, קסם, מד הקסם |
| attack, defense | התקפה, הגנה |
| wishing stone, wishing pond | אבן משאלות, בריכת משאלות |
| spare key, master key | מפתח רזרבי, מפתח מאסטר |
| Save Tent | אוהל שמירה |
| flat view, HD-2D view | תצוגה שטוחה, תצוגת HD-2D |
| controller, button, key of a keyboard | בקר, כפתור, מקש |
| D-pad, stick | צלב, מקל |
| On, Off | כן, לא |

The names of people are written by their sound: `פזו`, `דוריס`, `מרוו`. The drinks, the names on the old machines and the credits stay in Latin letters.

## Signs

- No vowel points. Full spelling: `צוהריים`, `ליבי`.
- The hyphen is the plain `-`, also in `תלת-ממדי` and before a Latin word or a number: `ב-GitHub`, `ל-3`. Quotation marks are `"` and `'`, and the apostrophe serves as a geresh: `צ'יפס`.
- A prefix belongs into the gold together with its word: `*המכתב*`.
- With one, the number is a word behind the noun: `לב אחד`. So `msgstr[0]` has no `{count}` there, and the tool mentions it.
- `{@action}` is `כפתור הפעולה` in the flat view, which has its article already. Nothing stands before the @.

## From right to left

The file has every text in the order in which one reads and types it, without any invisible marks. Whoever teaches the game to write from right to left finds these cases in it:

- **Latin words and numbers** in the middle of a sentence run from left to right: `ב-Music/Castle`, `W, A, S, D`, `128 × 448`.
- **A sign stays with its number:** `הגנה +1` shows a plus and then a one, seen from the left, and `50%` its sign on the right.
- **Brackets and arrows turn around.** On two signs an arrow points to the right. It is written `<-` at the beginning of its line, so that it points to the right when it is turned.
- **The numbers on the treasure map** are a riddle. They have to be seen in the same order as in English.
