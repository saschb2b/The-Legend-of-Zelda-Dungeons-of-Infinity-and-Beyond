# Turkish

How the game speaks Turkish. Whoever changes `tr.po` reads this first, so that ten hands sound like one.

The series has no official Turkish release, so names follow what Turkish players say: iconic proper nouns stay as they are, and descriptive names are natural Turkish.

## Who says *sen*, who says *siz*

- **People say *sen* to the hero**, including shopkeepers, prisoners, frogs and a dead king.
- **The call centre says *siz*:** polite customer-service Turkish. Formal notices use impersonal phrasing or *siz*; catacomb graves speak in *sen*.
- **Menus, options and game messages use *sen* or impersonal forms:** "{item} aldın!", "Bir eşya aldığında mesaj gösterir."
- **Buttons and prompts use the *sen* imperative or a short noun**, the same everywhere: Seç, Geri, Bilgi, Kuşan, Bırak, Konuş, Aç.
- **Gender-neutral:** Turkish has no grammatical gender; avoid gendered address like "adam" or "oğlum" (the hero can be a girl, monkey or penguin).

## Tone

Short, dry, a little cheeky. A joke becomes a Turkish joke of the same weight in the same place. Nothing explains, warns or hints more than the English.

Frogs say "vrak", cuccos say "gıdak". The philosopher's odd thoughts and the bird statue line are original Turkish lines, never quotations.

## Words of the series

| | |
|---|---|
| rupee | rupi (never "yakut", kept free for Ruby) |
| Hyrule Castle | Hyrule Kalesi |
| Master Sword | Usta Kılıç |
| hookshot, boomerang | kanca, bumerang |
| Lon Lon Milk, Moon Pearl | Lon Lon Sütü, Ay İncisi |
| kinstone piece | uğur taşı parçası (fuse: "birleştirmek") |
| spin attack, Wallmaster | döner saldırı, Duvar Eli |
| heart container | kalp kabı |
| Triforce / mirror shield | Triforce Kalkanı, Ayna Kalkanı |
| power gloves, medallion | Güç Eldiveni, Bombos Madalyonu |
| Lanmola, Moldorm, Agahnim, Zora, Sarlacc, Korok | the same |

## Words of this game

| | |
|---|---|
| player (save), records, floor | profil, rekorlar, kat |
| bag, slots, Gear tab | çanta, yuva, Ekipman |
| bomb / food / treasure / pendant bag | bomba / erzak / hazine / kolye çantası |
| rod, pendant, ring, orb | asa, kolye, yüzük, küre |
| charger, to charge a rod | Dolum, doldurmak (never "şarj") |
| crystal switch | kristal şalter (never "anahtar") |
| wishing stone, wishing pond | dilek taşı, dilek göleti |
| spare key, master key | yedek anahtar, ana anahtar |
| health, magic | can, büyü |
| Pendant of Health / Revival, Ring of Health | Şifa Kolyesi, Diriliş Kolyesi, Kalp Yüzüğü |
| curse, fairy, boss, dungeon | lanet, peri, boss, zindan |
| arcade, arcade machine, Save Tent | oyun salonu, oyun makinesi, Kayıt Çadırı |
| button (gamepad), key (keyboard) | düğme, tuş |
| D-pad, stick, controller | D-pad (touch: yön tuşu), analog, oyun kolu |
| update, download, Coupon | güncelleme, indirme, kupon |
| flat view, HD-2D view | klasik görünüm, HD-2D görünüm |
| On, Off, to save | Açık, Kapalı, kaydetmek (never "yazmak") |
| Low, Medium, High, Best | Düşük, Orta, Yüksek, En İyi |
| Second Quest, Master Quest, Game Over, Benchmark | İkinci Görev, Usta Görevi, Oyun Bitti, Performans Testi |

Machine drinks and Merv, Billy, Brad, Pete, Hank, Justin, Harry, Don and Mic keep their names. **Pezo is renamed Penzo** everywhere: *pezo* is vulgar Turkish slang for "pimp" and would ruin the saddest scene in the game. Trades are translated: Garson, Yönetici, Kütüphaneci.

## Signs

- **No plural after a number:** Write "1 rupi", "5 rupi", "3 kalp" — identical singular in `[0]` and `[1]`.
- **No suffixes on placeholders (`{item}`, `{name}`, `{action}`, `{folder}`, `{quality}`):** Phrase sentences without endings on placeholders ("{name} ile oyna.", "*{quality}* kalitede gösteriliyor.").
- **Button placeholders (`{@action}`, `{@sword}`):** `play.action_button` is "eylem" and `play.sword_button` is "kılıç", so sentences write "{@action} tuşuna" / "{@sword} tuşuna" — natural in flat view and beside the HD-2D icon.
- **Spelling, circumflexes & harmony:** Keep `İ/i` and `I/ı` right. Use circumflexes where meaning hangs on them (`hâlâ` vs `hala`, `pekâlâ`). Proper nouns take an apostrophe with spoken vowel harmony: **Hyrule'un** (pronounced *Hayrul*, never *Hyrule'ın*), Hyrule'a, Hyrule'da, Merv'in.
- **Quotes and decimals:** Use “ ” for quotes and choice names inside sentences; decimal sign is comma.
- **After "{item} aldın!" (`items.got`)**, every `….got` starts with a capital: adjective + `bir` + noun ("Yeşil bir *uğur taşı*", "Basit bir kılıç"), `Bir` + noun compound ("Bir ateş küresi"), or accusative for unique items ("*Usta Kılıç*'ı", "*Ay İncisi*'ni").

## Where there is little room

One word on buttons and footer hints: Seç, Geri, Bilgi. Action prompts above things are one imperative: Kaldır, At, Konuş, Aç. A bag line holds about 24 letters, an options row about 18.
