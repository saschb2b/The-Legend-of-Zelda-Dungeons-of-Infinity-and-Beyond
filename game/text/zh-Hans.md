# Simplified Chinese

How the game speaks Simplified Chinese (`zh-Hans`, mainland China). Whoever changes `zh-Hans.po` reads this first, so that ten hands sound like one.

## Who says *nǐ*, who says *nín*

- **People say *nǐ* (你) to the hero**, including shopkeepers, villagers, prisoners, fairies, and a dead king.
- **Formal notices say *nín* (您):** signs, official notices, and the call centre. Catacomb gravestones stay informal and cheeky (*nǐ* or direct address).
- **Menus, options, and game messages omit pronouns where natural:** “获得了生命药水！”, “拾取道具时显示提示信息。”. Casual gameplay prompts use *nǐ* (你); formal browser or device notices use *nín* (您).
- **The ending addresses the hero by name and uses *nǐ* (你).**
- **Nothing in a menu reveals the player's gender.** The hero can be a girl, a monkey, or a penguin. Use “勇者” or drop the subject.

## Tone

Short, dry, and a little cheeky, as the English is. Write natural mainland Chinese without translationese. A joke becomes a Chinese joke of equal punch at the same place. Never explain, warn, or hint more than the English does.

Frogs say “呱”. Avoid dated slang. For `{text}` entries (philosopher, bird), write original Chinese lines matching the note; never quote films, songs, or books.

## Words of the series

For the hero and the princess, use the names in [the translation file](zh-Hans.po) under `menus.setup.heroes.1` and `play.names`.

Use established Simplified Chinese names where available. Otherwise choose a name a child can understand at once.

| | |
|---|---|
| Hyrule Castle | 海拉鲁城堡 |
| rupee | 卢比 (distinct from ruby: 红宝石) |
| Master Sword, hookshot, boomerang | 大师之剑、钩索、回旋镖 |
| Lon Lon Milk, Moon Pearl | 隆隆牛奶、月光珍珠 (no Switch SC; clear to a child) |
| kinstone piece | 幸福碎片 (matching two: 拼合) |
| spin attack, Wallmaster | 回旋斩、天魔手 |
| heart container, heart piece | 心之容器、心之碎片 |
| Triforce, Triforce shield, mirror shield | 三角神力、三角神力盾、镜盾 |
| power gloves, magic powder | 力量手套、魔法粉 |
| Bombos medallion | 烈焰徽章 (no Switch SC; clear to a child) |
| cucco, fairy, Fairy Queen | 咕咕鸡、精灵、精灵女王 |
| Lanmola, Moldorm, Agahnim, Zora, Sarlacc | 拉内莫拉、莫尔德虫、阿格宁、卓拉、沙拉克 |

## Words of this game

| | |
|---|---|
| player (profile), save, records | 玩家、存档、记录 (never 存档 for a player; never 纪录) |
| floor, bag, inventory slot | 层 (第1层)、背包、背包格 |
| bag of bombs, food, treasure, pendants | 炸弹袋、食物袋、宝物袋、吊坠袋 |
| rod, pendant, ring, orb | 法杖、吊坠、戒指、宝珠 |
| wishing stone, wishing pond | 许愿石、许愿池 |
| spare key, master key | 备用钥匙、万能钥匙 |
| health, magic, Antidote Potion | 生命、魔力、解咒药水 |
| Pendant of Health, of Revival, Ring of Health | 治疗吊坠、复活吊坠、回血戒指 |
| curse, boss, dungeon | 诅咒、首领、迷宫 |
| arcade machine, Save Tent | 街机、存档帐篷 |
| D-pad, stick, controller | 十字键、摇杆、手柄 |
| flat view, HD-2D view, HD-2D blur | 经典视角、HD-2D视角、HD-2D景深 |
| On, Off, Coupon, Benchmark | 开、关、优惠券、性能测试 |
| Low, Medium, High, Best | 低、中、高、极高 |
| Second Quest, Master Quest, Game Over | 二周目、大师模式、游戏结束 |
| this copy of the game / from the start | 当前游戏 (never 副本) / 从头、重新 (never 重头) |

**People's names** are written in Chinese characters everywhere in dialogue and `play.names.*`: Brad 布拉德, Billy 比利, Harry 哈里, Marv 马尔夫, Hank 汉克, Pete 皮特, Merv 默夫, Pezo 佩佐, Doris 多丽丝, Justin 贾斯汀, Don 唐, Mic 米克, Josie 乔西, Fiona 菲奥娜, Error 错误; 13 sons: 马基、里基、丹尼、特里、迈基、戴维、蒂米、汤米、乔伊、罗比、约翰尼、布莱恩、威尔. Only brands, drinks, and real-world software credits stay in Latin letters.

## Signs

- Full-width Chinese punctuation: `，。！？：；、“”‘’……——·`.
- Page-opening speaker tags MUST use ASCII brackets + one ASCII space: `(布拉德) `, `(马尔夫) `.
- No spaces between Chinese and Latin letters or digits (`HD-2D视角`, `第1层`, `15%`), unless a UI separator needs one.
- `items.got` is “获得了{item}！”. With `nplurals=1`, `.got` keys omit singular classifiers like “一个”.
- Menu choices cited mid-sentence take Chinese quotes: “自动”会适配你的设备。Decimal separator is `.`.

## Where there is little room

Count ~12 px per Chinese character or full-width mark: a bag line fits ~12, an options row ~9, a narrow value ~4, `play.names.*` at most 5. Buttons use crisp 2-character words: 选择、返回、详情、举起、投掷、交谈、打开、离开、退格.
