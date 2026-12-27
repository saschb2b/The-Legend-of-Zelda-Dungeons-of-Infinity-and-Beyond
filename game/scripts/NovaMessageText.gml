// What a message says (NovaMessage.gml): who speaks, the lines of its pages, and the words in them that stand out.

// ---- Who speaks

// Who has a box made keeps the script that it runs
function NovaMessage_SpeakerOf(box) {
    if (instance_exists(box.NovaSpeaker)) return box.NovaSpeaker;
    with (oNPC_OldLady) if (DB_Started) return id; // she has several
    var kinds = [oNPC, oPrisoner, oShop, oSign, oFairy_Health, oHeartGuy, oHungryGuy, oDeadGuy, oItem_Kinstone_Main, oClawMachine, oPopMachine];
    for (var i = 0; i < array_length(kinds); i++) {
        with (kinds[i]) if (DB_Script == box.Script) return id;
    }
    return noone;
}

// After MsgBox, whose box knows nobody
function NovaMessage_Speaks(speaker) { if (instance_exists(global.DB_Inst)) global.DB_Inst.NovaSpeaker = speaker; }

// "" for signs, machines and what the game itself says
function NovaMessage_NameOf(speaker, text) {
    if (!instance_exists(speaker)) return "";
    switch (object_get_name(speaker.object_index)) {
        case "oFrog": return "Frog";
        case "oVillager_ArcadeKid1": case "oVillager_ArcadeKid2": return "Kid";
        case "oVillager_ArcadeManager": return "Manager";
        case "oVillager_BarGirl": return "Barmaid";
        case "oVillager_Bartender": return "Bartender";
        case "oVillager_Brad": return "Brad";
        case "oVillager_ChessPlayer": return "Chess player";
        case "oVillager_Cowboy": return "Billy";
        case "oVillager_Creep": return "Stranger";
        case "oVillager_DesertMan": return "Treasure hunter";
        case "oVillager_Elder": return "Elder";
        case "oVillager_Farmer": return "Farmer";
        case "oVillager_Gambler": return "Gambler";
        case "oVillager_Guard": return "Guard";
        case "oVillager_King": return "King";
        case "oVillager_Librarian": return "Librarian";
        case "oVillager_MirrorLady": return "Lady";
        case "oVillager_Philosopher": return "Philosopher";
        case "oVillager_PubMan1": case "oVillager_PubMan2": return "Guest";
        case "oVillager_RedMan": return "Merv";
        case "oVillager_ShopKeeper_Foods": case "oVillager_ShopKeeper_Potions": return "Shopkeeper";
        case "oVillager_ShopKeeper_Treasures": return "Pete";
        case "oVillager_ShopKeeper_Weapons": return "Hank";
        case "oVillager_SleepingMan": return "Sleeper";
        case "oVillager_SwordMan": return "Swordsman";
        case "oVillager_TreasureBoy": return "Boy";
        case "oVillager_Treeman": return speaker.Transformed ? "Traveller" : "";
        case "oVillager_Woman": return "Woman";
        case "oVillager_Zelda": return "Zelda";
        case "oNPC_OldLady": return "Old lady";
        case "oFairy_Health": return "Fairy";
        case "oFairy_Queen": return string_pos("I wish", text) == 1 ? "" : "Fairy queen";
        case "oHeartGuy": return "Stranger";
        case "oHungryGuy": return "Hungry man";
        case "oTMNT_Don": return "Don";
        case "oTMNT_Mic": return "Mic";
        case "oZora": return "Zora";
        case "oBoss_Aghanim": return "Agahnim";
        case "oShop": case "oMiner_ShopKeeper": return "Shopkeeper";
        case "oPrisoner": return NovaMessage_PrisonerName(speaker.Index);
    }
    return "";
}

function NovaMessage_PrisonerName(index) {
    switch (index) {
        case Prisoner.Letter: return "Pezo";
        case Prisoner.Justin: return "Justin";
        case Prisoner.FortuneTeller: return "Fortune teller";
        case Prisoner.WetBandits: return "Harry";
        case Prisoner.Dead1: case Prisoner.Dead2: case Prisoner.Dead3: return "";
    }
    return "Prisoner";
}

// ---- Lines

// The lines of a text without breaks of its own. A page ends with a sentence if one ends in its last line, and what follows begins the next page, in
// both views. `room` is how many lines the first page has left
function NovaMessage_BreakLines(text, font, width, room = 3) {
    var lines = [];
    while (true) {
        var rest = SplitSentenceToArray(text, font, width);
        if (array_length(rest) <= room) return array_concat(lines, rest);
        rest[room - 1] = string_copy(rest[room - 1], 1, NovaMessage_SentenceEnd(rest[room - 1]));
        for (var i = 0; i < room; i++) {
            array_push(lines, rest[i]);
            text = string_delete(text, 1, string_length(rest[i]) + 1);
        }
        room = 3;
    }
}

// Where the last sentence in a line ends, or the line if none does
function NovaMessage_SentenceEnd(line) {
    var length = string_length(line);
    for (var i = length; i > 0; i--) if ((i == length || string_char_at(line, i + 1) == " ") && string_pos(string_char_at(line, i), ".!?") > 0) return i;
    return length;
}

// A question stands together with its answers: if only its last line would come to their page, the one before goes there too, and so it does where a
// text would end with a page for a single word. What the author has set apart by an empty line stays so. Both views break their pages after three
function NovaMessage_KeepTogether(lines, asks) {
    var last = array_length(lines) - 1;
    if (last < 3 || last mod 3 != 0 || lines[last - 1] == "") return;
    if (asks || string_pos(" ", lines[last]) == 0) array_insert(lines, last - 1, "");
}

function NovaMessage_ReadRows(message, box) {
    // The game breaks lines at spaces and at \\, never in a word
    var lines = [];
    var all_lines = "";
    for (var i = 0; i < array_length(box.DialogueArray); i++) {
        lines[i] = string_replace_all(box.DialogueArray[i], chr(8217), "'");
        all_lines += (i > 0 ? "\n" : "") + lines[i];
    }
    var name = NovaMessage_NameOf(message.speaker, all_lines);
    var count = array_length(lines);
    var pages = max(1, ceil(count / 3));
    // "(Zelda) …" at the start of a page changes who speaks
    message.names = [];
    for (var page = 0; page < pages; page++) {
        var line = lines[page * 3];
        var close = string_pos(") ", line);
        if (string_char_at(line, 1) == "(" && close > 2 && close < 12 && string_pos(" ", line) == close + 1) {
            name = string_copy(line, 2, close - 2);
            lines[page * 3] = string_delete(line, 1, close + 1);
        }
        // The old lady has Link read out what a prisoner wrote
        if (name == "Old lady" && string_char_at(line, 1) == "'") name = "Pezo's letter";
        message.names[page] = name;
    }
    all_lines = "";
    for (var i = 0; i < count; i++) all_lines += (i > 0 ? "\n" : "") + lines[i];
    // Letters that are a twentieth smaller look the same
    var marked = NovaMessage_LiftButtons(string_split(NovaMessage_Mark(all_lines), "\n"), NovaMessageLine * 1.05, box.NovaTitle ? 1 : 0);

    message.rows = [];
    message.per_page = 3;
    for (var i = 0; i < count; i++) {
        var title = box.NovaTitle && i == 0;
        var runs = NovaUI_SplitRuns(title ? lines[i] : marked[i]);
        var width = NovaUI_RunsWidth(runs, 1);
        // The name of a key may be longer than the word that stood there
        var size = min(1, NovaMessageLine / max(width, 1));
        message.rows[i] = {runs: runs, width: width * size, size: size, colour: title ? NovaGold : NovaCream, middle: false, line: i, price: undefined, shown: 0};
    }
    message.most_rows = 1;
    for (var page = 0; page < pages; page++) message.most_rows = max(message.most_rows, NovaMessage_RowsOf(message, page).count);
    // Speech begins at the left, a sign or a short word of the game itself stands in the middle
    if (box.CenterText || (name == "" && (pages == 1 || message.most_rows == 1) && !box.NovaTitle)) for (var i = 0; i < count; i++) message.rows[i].middle = true;
}

// The rows of its script that the game can still come to, and first the one where it is. oDialogueBox/Step_2 says where each of them leads
function NovaMessage_RowsAhead(box) {
    var script = box.Script, ahead = [box.ScriptPos];
    for (var i = 0; i < array_length(ahead); i++) {
        var row = ahead[i], first = 2, last = 2;
        switch (script[# 0, row]) {
            case DBScriptCode.End: last = 0; break;
            case DBScriptCode.Error: first = 1; last = 1; break;
            case DBScriptCode.IfGoto:
            case DBScriptCode.Dialogue_YesNo: last = 3; break;
            case DBScriptCode.Dialogue_Buy:
            case DBScriptCode.Dialogue_ChessEnd: last = 4; break;
        }
        for (var column = first; column <= last; column++) {
            var next = script[# column, row];
            if (!array_contains(ahead, next)) array_push(ahead, next);
        }
    }
    return ahead;
}

function NovaMessage_CanAsk(box) {
    var ahead = NovaMessage_RowsAhead(box);
    for (var i = 0; i < array_length(ahead); i++) {
        switch (box.Script[# 0, ahead[i]]) {
            case DBScriptCode.Dialogue_YesNo:
            case DBScriptCode.Dialogue_Buy:
            case DBScriptCode.Dialogue_ChessEnd: return true;
        }
    }
    return false;
}

// So many lines the fullest page of a text will have that has not been said yet, broken as the game does it. What a script only makes up when
// it comes to it may need all three
function NovaMessage_LinesOf(text, box) {
    if (!is_string(text)) return 3;
    if (string_pos("\\", text) > 0) return min(3, string_count("\\", text) + 1);
    var title = string_pos("^", text), font = draw_get_font();
    var lines = array_length(SplitSentenceToArray(string_delete(text, 1, title), global.Font_Blue, box.SurfaceW)) + (title > 0 ? 1 : 0);
    draw_set_font(font);
    return min(3, lines);
}

// From the first line of a page to its last one, without the empty ones around them
function NovaMessage_RowsOf(text, page) {
    var first = -1;
    var count = 0;
    for (var i = page * text.per_page; i < min((page + 1) * text.per_page, array_length(text.rows)); i++) {
        if (text.rows[i].width == 0) continue;
        if (first < 0) first = i;
        count = i + 1 - first;
    }
    return {first: first, count: count};
}

// ---- Answers

// The one on which a question begins. "Buy" and "Yes" are what the player has come for. Only the strangers who want Link's hearts or his magic for good
// ask for something that nobody has offered. There it is "No". After "Info" the mark is still on that
function NovaMessage_FirstAnswer(box) {
    if (box.ScriptCode == DBScriptCode.Dialogue_Buy && box.InputChoice == 2) return 2;
    with (oHeartGuy) if (DB_Script == box.Script) return 1;
    return 0;
}

// ---- Words that stand out

// Names of items and what the people of the village look for
function NovaMessage_KeyWords() {
    static words = undefined;
    if (words != undefined) return words;
    words = ["magic mushroom", "mushroom", "magic powder", "magic cape", "medallion", "mirror", "moon pearl", "wishing stone",
        "master key", "treasure room key", "spare key", "keys", "key", "kinstones", "kinstone", "2 gems", "3 gems", "gems",
        "hookshot", "boomerang", "bombs", "bomb bag", "spread bow", "bow", "arrows", "arrow quiver", "oil lamp", "lamp", "compass",
        "power gloves", "leather gloves", "heart container", "heart containers", "inventory slot", "inventory slots", "coupon",
        "master sword", "diet book", "gem bag", "food bag", "pendant bag", "treasure chest", "letter", "pendant of immunity",
        "spin attack", "lanmola's lair", "curse", "cursed", "effect:", "task:", "torches"];
    // The longer of two that begin alike comes first
    array_sort(words, function(a, b) { return string_length(b) - string_length(a); });
    return words;
}

// Puts {…} around them. Lines are divided by \n, and a name may go on in the next one
function NovaMessage_Mark(text) {
    var plain = " " + string_replace_all(string_lower(text), "\n", " ") + " ";
    var found = [];
    var words = NovaMessage_KeyWords();
    for (var i = 0; i < array_length(words); i++) {
        var word = words[i];
        var at = string_pos(word, plain);
        while (at > 0) {
            var to = at + string_length(word);
            if (!NovaMessage_IsLetter(string_char_at(plain, at - 1)) && !NovaMessage_IsLetter(string_char_at(plain, to))) NovaMessage_AddMark(found, at - 1, to - 1);
            at = string_pos_ext(word, plain, to);
        }
    }
    // 50 rupees
    var at = string_pos(" rupee", plain);
    while (at > 0) {
        var from = at;
        while (from > 1 && NovaMessage_IsDigit(string_char_at(plain, from - 1))) from--;
        if (from < at) NovaMessage_AddMark(found, from - 1, at + (string_char_at(plain, at + 6) == "s" ? 6 : 5));
        at = string_pos_ext(" rupee", plain, at + 6);
    }
    // The buttons themselves instead of their names
    NovaMessage_MarkButton(found, text, plain, "action");
    NovaMessage_MarkButton(found, text, plain, "sword");

    array_sort(found, function(a, b) { return a.from - b.from; });
    var result = "";
    var done = 1;
    for (var i = 0; i < array_length(found); i++) {
        var mark = found[i];
        if (mark.from < done) continue;
        result += string_copy(text, done, mark.from - done);
        result += mark.instead != "" ? mark.instead : "{" + string_replace_all(string_copy(text, mark.from, mark.to - mark.from), "\n", "}\n{") + "}";
        done = mark.to;
    }
    return result + string_delete(text, 1, done - 1);
}

// One sees that it is a button, so the word goes, and so does "the" before it. Where a line ended within these words the next one begins with the
// picture
function NovaMessage_MarkButton(found, text, plain, verb) {
    var words = " " + verb + " button";
    var at = string_pos(words, plain);
    while (at > 0) {
        var to = at + string_length(words) - 1;
        var from = at > 4 && string_copy(plain, at - 4, 4) == " the" ? at - 4 : at;
        var ends = string_pos("\n", string_copy(text, from, to - from)) > 0;
        if (ends && string_char_at(text, from - 1) == " ") from--;
        array_push(found, {from: from, to: to, instead: (ends ? "\n" : "") + "{@" + verb + "}"});
        at = string_pos_ext(words, plain, to);
    }
}

// A button belongs to the words before it, "pressing" and the picture. So it goes up to the end of their line if that has room, with what stands right
// behind it, and a line in which it was alone is empty then. `first` is the first line that may take one
function NovaMessage_LiftButtons(lines, room, first = 0) {
    var count = array_length(lines);
    for (var i = first + 1; i < count; i++) {
        var line = lines[i], before = lines[i - 1];
        if (i mod 3 == 0 || before == "" || string_pos("{@", line) != 1) continue;
        var length = string_pos(" ", line + " ") - 1, last = i == count - 1 || i mod 3 == 2 || lines[i + 1] == "";
        if (length == string_length(line) && !last) continue; // an empty line between two others
        var longer = before + " " + string_copy(line, 1, length);
        if (NovaUI_RunsWidth(NovaUI_SplitRuns(longer), 1) > room) continue;
        lines[i - 1] = longer;
        lines[i] = string_delete(line, 1, length + 1);
    }
    return lines;
}

function NovaMessage_AddMark(found, from, to) {
    for (var i = 0; i < array_length(found); i++) if (from < found[i].to && to > found[i].from) return;
    array_push(found, {from: from, to: to, instead: ""});
}

function NovaMessage_IsLetter(character) { return character != "" && string_lower(character) != string_upper(character); }
function NovaMessage_IsDigit(character) { return character != "" && string_pos(character, "0123456789") > 0; }
