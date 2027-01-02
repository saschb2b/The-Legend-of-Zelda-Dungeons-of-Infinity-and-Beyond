# Traditional Chinese

How the game speaks Traditional Chinese (Taiwan usage, natural in Hong Kong as well). Whoever changes `zh-Hant.po` reads this first, so that ten hands sound like one.

## Who says *你*, who says *您*

- **People say *你* to the hero** (shopkeepers, prisoners, villagers, frogs, the princess, Brad, dead king). He is young, the village is small, and prisoners have bigger worries.
- **Only formal customer service uses *您*:** the call centre, which has never met him. Signs, books and gravestones use *你* or omit the pronoun.
- **Menus, options and messages omit the pronoun when natural**, or use *你*: 「獲得了{item}！」, 「撿到道具時顯示訊息。」
- **The ending addresses the hero by name and uses *你*.**
- **Gender-neutral throughout.** The hero can be a girl, a monkey or a penguin. Always use *你* (never *妳* for the player), avoid gendered pronouns for the hero, and use neutral nouns (「玩家檔案」).

## Tone

Short, dry, a little cheeky, as in English. Natural Taiwan wording (檔案、資訊、螢幕、搖桿、控制器、鏡頭、載入、預設、設定、品質、效能、紀錄) that reads naturally in Hong Kong too. Avoid literal calques (never 副本 for a copy of the game, never 臭蟲 for a bug, never 燈具 for the lantern).

Jokes become jokes of the same weight at the same place. Say no more than the English: hints stay hints. Frogs say 「呱」. The philosopher's thoughts and the bird's line are original absurd lines, never from films, songs or books.

## Words of the series

For the hero and the princess, use the names in [the translation file](zh-Hant.po) under `menus.setup.heroes.1` and `play.names`.

Use established Traditional Chinese names where available. Otherwise choose a name that sounds natural in Taiwan.

| | |
|---|---|
| Hyrule, Hyrule Castle | 海拉魯、海拉魯城堡 |
| rupee | 盧比 (ruby the gem is 紅寶石) |
| Master Sword, Triforce | 大師之劍、三角神力 |
| hookshot, boomerang | 鉤索、迴力鏢* (Taiwan standard) |
| Lon Lon Milk, Moon Pearl | 隆隆牛奶*、月之珍珠* |
| kinstone piece | 幸福碎片* (fusing: 拼合) |
| spin attack, Wallmaster | 迴旋斬、天魔手 |
| heart container, piece of heart | 心之容器、心之碎片 |
| Triforce shield, mirror shield | 三角神力盾、鏡盾 |
| power gloves, Bombos Medallion | 力量手套*、爆裂徽章* |
| Cucco, Fairy, Zora | 咕咕雞、妖精、卓拉 |
| Lanmola, Moldorm, Agahnim, Sarlacc | 拉內莫拉、巨霸長尾、阿格尼姆*、沙拉克* |

## Words of this game

| | |
|---|---|
| player (save), records, floor, dungeon | 玩家檔案/檔案、紀錄、層 (第X層)、迷宮 |
| bag, inventory slot, Equipment | 背包、背包格、裝備 |
| bomb, food, treasure, pendant bag | 炸彈袋、食物袋、寶物袋、墜飾袋 |
| rod, pendant, ring, orb | 法杖、墜飾、戒指、寶珠 |
| wishing stone, wishing pond | 許願石、許願池 |
| spare key, master key | 備用鑰匙、萬能鑰匙 |
| health, magic, magic refill, Antidote | 生命、魔力、魔力瓶、解咒藥水 |
| Pendant of Health, Revival; Ring of Health | 恢復墜飾、復活墜飾、愛心戒指 |
| curse, boss, tunic, camera | 詛咒、頭目、外衣、鏡頭 |
| arcade machine, Save Tent | 機台、存檔帳篷 |
| D-pad, stick, controller, action button | 十字鍵、搖桿、控制器、動作鍵 |
| flat view, HD-2D view | 經典視角、HD-2D視角 |
| On, Off; Low, Medium, High, Best | 開/關 (tight) or 開啟/關閉; 低/中/高/最高 |
| Coupon, Pre-release | 優惠券、預覽版 |
| Second Quest, Master Quest | 第二輪冒險、大師任務 |
| Game Over, Benchmark | Game Over、效能測試 |

**People's names** are transcribed into Traditional Chinese everywhere in-game (only real-world credits, brands and vending-machine drinks stay in Latin): Brad 布萊德, Billy 比利, Pezo 佩佐, Doris 朵莉絲, Hank 漢克, Pete 皮特, Merv 莫夫, Harry 哈利, Marv 馬夫, Don 唐恩, Mic 米克, Justin 賈斯汀, Josie 喬西, Fiona 費歐娜, Error 錯誤; the 13 sons: 馬基、瑞奇、丹尼、泰瑞、麥基、戴維、提米、湯米、喬伊、羅比、強尼、布萊恩、威爾.

## Signs

- Full-width punctuation `，。！？：；、……「」『』（）`; 「」 around setting names in a sentence.
- No spaces between Chinese and Latin letters or digits (`HD-2D視角`、`第1層`).
- Speaker tag at page start uses ASCII parentheses + one ASCII space: `(布萊德) `.
- Keep `*…*`, `|`, `^`, `{…}` and `\n\n` intact. Prefer common characters.
- After 「獲得了」 (`items.got`), `.got` entries take the bare item name (`*弓*`), or a natural measure word (`一罐{flavor}`).

## Where there is little room

Count ~12 px per Chinese character or full-width mark. Bag lines fit ~12 chars, option rows ~9 chars, `play.names.*` at most 5 chars. Buttons/hints use 2-char verbs or nouns: 選擇、返回、資訊、搬起、丟出、對話、開啟.
