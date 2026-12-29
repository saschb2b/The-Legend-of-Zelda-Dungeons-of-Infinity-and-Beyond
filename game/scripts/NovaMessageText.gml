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
function NovaMessage_NameOf(speaker, key) {
    if (!instance_exists(speaker)) return "";
    switch (object_get_name(speaker.object_index)) {
        case "oFrog": return Say("play.names.frog");
        case "oVillager_ArcadeKid1": case "oVillager_ArcadeKid2": return Say("play.names.kid");
        case "oVillager_ArcadeManager": return Say("play.names.manager");
        case "oVillager_BarGirl": return Say("play.names.barmaid");
        case "oVillager_Bartender": return Say("play.names.bartender");
        case "oVillager_Brad": return Say("play.names.brad");
        case "oVillager_ChessPlayer": return Say("play.names.chess_player");
        case "oVillager_Cowboy": return Say("play.names.billy");
        case "oVillager_Creep": return Say("play.names.stranger");
        case "oVillager_DesertMan": return Say("play.names.treasure_hunter");
        case "oVillager_Elder": return Say("play.names.elder");
        case "oVillager_Farmer": return Say("play.names.farmer");
        case "oVillager_Gambler": return Say("play.names.gambler");
        case "oVillager_Guard": return Say("play.names.guard");
        case "oVillager_King": return Say("play.names.king");
        case "oVillager_Librarian": return Say("play.names.librarian");
        case "oVillager_MirrorLady": return Say("play.names.lady");
        case "oVillager_Philosopher": return Say("play.names.philosopher");
        case "oVillager_PubMan1": case "oVillager_PubMan2": return Say("play.names.guest");
        case "oVillager_RedMan": return Say("play.names.merv");
        case "oVillager_ShopKeeper_Foods": case "oVillager_ShopKeeper_Potions": return Say("play.names.shopkeeper");
        case "oVillager_ShopKeeper_Treasures": return Say("play.names.pete");
        case "oVillager_ShopKeeper_Weapons": return Say("play.names.hank");
        case "oVillager_SleepingMan": return Say("play.names.sleeper");
        case "oVillager_SwordMan": return Say("play.names.swordsman");
        case "oVillager_TreasureBoy": return Say("play.names.boy");
        case "oVillager_Treeman": return speaker.Transformed ? Say("play.names.traveller") : "";
        case "oVillager_Woman": return Say("play.names.woman");
        case "oVillager_Zelda": return Say("play.names.zelda");
        case "oNPC_OldLady": return Say("play.names.old_lady");
        case "oFairy_Health": return Say("play.names.fairy");
        case "oFairy_Queen": return key == "dungeon.fairy_queen.wish" ? "" : Say("play.names.fairy_queen");
        case "oHeartGuy": return Say("play.names.stranger");
        case "oHungryGuy": return Say("play.names.hungry_man");
        case "oTMNT_Don": return Say("play.names.don");
        case "oTMNT_Mic": return Say("play.names.mic");
        case "oZora": return Say("play.names.zora");
        case "oBoss_Aghanim": return Say("play.names.agahnim");
        case "oShop": case "oMiner_ShopKeeper": return Say("play.names.shopkeeper");
        case "oPrisoner": return NovaMessage_PrisonerName(speaker.Index);
    }
    return "";
}

function NovaMessage_PrisonerName(index) {
    switch (index) {
        case Prisoner.Letter: return Say("play.names.pezo");
        case Prisoner.Justin: return Say("play.names.justin");
        case Prisoner.FortuneTeller: return Say("play.names.fortune_teller");
        case Prisoner.WetBandits: return Say("play.names.harry");
        case Prisoner.Dead1: case Prisoner.Dead2: case Prisoner.Dead3: return "";
    }
    return Say("play.names.prisoner");
}

// ---- Lines

// The lines of the open text as the box of the game has them, three on a page, without the marks in it. Both views show them. "^" ends a title, which has its
// lines for itself. A function of oDialogueBox
function NovaMessage_Break() {
    var words = string_replace_all(NovaMarked, "|", ""), title = string_pos("^", words);
    NovaTitle = title == 0 ? 0 : array_length(NovaWords_Lines(string_copy(words, 1, title - 1), global.Font_Blue, SurfaceW));
    DialogueArray = NovaWords_Lines(string_replace(words, "^", "\n"), global.Font_Blue, SurfaceW, CenterText);
    NovaMessage_KeepTogether(DialogueArray, array_length(NovaAnswer_Words(ScriptCode)) > 0);
}

// In another language the open text goes on with the same page, or with its last one if it has fewer. An answer is always below the last one
function NovaMessage_BreakAgain() {
    if (!is_array(DialogueArray) || NovaMarked == "") return;
    var page = -SurfaceY div 48, asks = Status == DialogueBoxStatus.Input;
    NovaMessage_Break();
    var last = (array_length(DialogueArray) - 1) div 3;
    page = asks ? last : min(page, last);
    SurfaceY = -48 * page;
    LinesLeft = array_length(DialogueArray) - 3 * page;
    if (Status == DialogueBoxStatus.ShiftLine || (Status == DialogueBoxStatus.ShiftDelay && SurfaceShiftDelayLastState == DialogueBoxStatus.ShiftLine)) Status = DialogueBoxStatus.NextLineWait;
}

// The lines of a text without breaks of its own. A page ends with a sentence if one ends in its last line, and what follows begins the next page, in
// both views. `room` is how many lines the first page has left
function NovaMessage_BreakLines(text, font, width, room = 3) {
    var words = beyond_line_words(text);
    if (words != undefined) {
        draw_set_font(font);
        return NovaWords_Wrap(words, width, 1, room);
    }
    text = NovaWords_Plain(text);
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
    for (var i = length; i > 0; i--) {
        if (i < length && string_char_at(line, i + 1) != " ") continue;
        if (NovaWords_EndsSentence(string_copy(line, 1, i))) return i;
    }
    return length;
}

// A question stands together with its answers: if only its last line would come to their page, the one before goes there too, and so it does where a
// text would end with a page for a single word. What the author has set apart by an empty line stays so. Both views break their pages after three, but in the
// box of the flat view the answers take the third line
function NovaMessage_KeepTogether(lines, asks) {
    var last = array_length(lines) - 1;
    if (asks && last mod 3 == 2 && NovaMessage_IsFlat()) array_insert(lines, last - 1, "", "");
    if (last < 3 || last mod 3 != 0 || lines[last - 1] == "") return;
    if (asks || string_pos(" ", lines[last]) == 0) array_insert(lines, last - 1, "");
}

function NovaMessage_ReadRows(message, box) {
    var lines = [];
    for (var i = 0; i < array_length(box.DialogueArray); i++) lines[i] = string_replace_all(box.DialogueArray[i], chr(8217), "'");
    var key = beyond_key(box.NovaMarked), name = NovaMessage_NameOf(message.speaker, key), marked = NovaWords_Mark(lines, box.NovaMarked);
    // Letters that are a twentieth smaller look the same
    marked = NovaMessage_LiftButtons(marked, NovaMessageLine * 1.05, box.NovaTitle);
    var count = array_length(lines);
    var pages = max(1, ceil(count / 3));
    // "(Zelda) …" at the start of a page changes who speaks
    message.names = [];
    for (var page = 0; page < pages; page++) {
        var line = lines[page * 3];
        var close = string_pos(") ", line);
        if (string_char_at(line, 1) == "(" && close > 2 && close < 40) {
            name = string_copy(line, 2, close - 2);
            lines[page * 3] = string_delete(line, 1, close + 1);
            marked[page * 3] = string_delete(marked[page * 3], 1, close + 1);
        }
        // The old lady has Link read out what a prisoner wrote
        if (key == "village.old_lady.reads" && page > 0) name = Say("play.names.letter");
        message.names[page] = name;
    }

    message.rows = [];
    message.per_page = 3;
    for (var i = 0; i < count; i++) {
        var title = i < box.NovaTitle;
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
    text = string_replace_all(text, "|", "");
    var font = draw_get_font(), lines = array_length(NovaWords_Lines(string_replace(text, "^", "\n"), global.Font_Blue, box.SurfaceW));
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

