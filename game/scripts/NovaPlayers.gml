// The list of players, the page of one player, and changing a name. These are functions of oMenu.

// The players that exist, and after them one free place
function NovaPlayers_Rows() {
    var rows = [];
    var free = -1;
    for (var i = 0; i < global.MaxUsers; i++) {
        if (global.Users[i].Name != "") array_push(rows, i);
        else if (free == -1) free = i;
    }
    if (free != -1) array_push(rows, free);
    return rows;
}

function NovaPlayers_Focused() { return NovaPlayers_Rows()[Focus]; }

function NovaPlayers_RowOf(player) {
    var rows = NovaPlayers_Rows();
    for (var i = 0; i < array_length(rows); i++) if (rows[i] == player) return i;
    return 0;
}

function NovaPlayers_Confirm() {
    var player = NovaPlayers_Focused();
    if (global.Users[player].Name == "") NovaSetup_Open(player);
    else {
        NovaMenu_SelectPlayer(player);
        NovaMenu_Go("home", 0);
    }
}

function NovaPlayers_Layout() {
    var menu = NovaMenu_Layout();
    return {x: menu.left, y: 14, width: menu.width, height: 60, step: 69, visible: 3};
}

function NovaPlayers_DrawCard(player, py, focused, alpha) {
    var layout = NovaPlayers_Layout();
    var left = layout.x;
    var right = layout.x + layout.width;
    NovaUI_Glass(focused ? NovaGlass.Panel : NovaGlass.Plain, left, py, layout.width, layout.height, alpha);
    if (global.Users[player].Name == "") {
        NovaUI_Text(200, py + 20, Say("menus.players.new"), 1.25, focused ? c_white : NovaQuiet, 0.5, alpha);
        return;
    }
    var summary = NovaSave_Summary(player);
    var column = left + 82;
    if (summary.saved) NovaPostcard_Draw(player, summary, left + 6, py + 6, 64, 48, alpha);
    else {
        summary.character = NovaSetup_Load(player).character;
        NovaPostcard_DrawRoom(player, summary, left + 6, py + 6, 64, 48, alpha * 0.75);
    }
    var end_x = NovaUI_Text(column, py + 4, summary.name, 1.25, focused ? c_white : NovaCream, 0, alpha);
    if (player == global.UserIndex) NovaUI_Fill(end_x + 7, py + 11, 6, 6, NovaGold, alpha, 3);
    var played = NovaPlayed_Text(player);
    NovaUI_Text(right - 12, py + 7, played, 0.85, NovaQuiet, 1, alpha);
    if (!summary.saved) {
        NovaUI_Text(column, py + 25, Say("menus.players.no_adventure"), 0.95, NovaQuiet, 0, alpha);
        return;
    }
    NovaUI_Text(column, py + 25, NovaFloor_Name(summary.floor), 0.95, NovaGold, 0, alpha);
    NovaUI_Text(right - 12, py + 24, NovaPlayTime(summary.time), 0.95, NovaCream, 1, alpha);
    NovaUI_Hearts(column - 1, py + 43, summary.health, summary.hearts, 10, summary.hearts > 14 ? 8.6 : 9.6, 20, alpha);
    if (summary.level > 0) NovaUI_Text(right - 12, py + 40, Say("menus.level", {number: summary.level}), 0.9, NovaGold, 1, alpha);
}

function NovaPlayers_Draw() {
    var layout = NovaPlayers_Layout(), step = layout.step, apart = step - layout.height;
    var rows = NovaPlayers_Rows(), count = array_length(rows);
    // The chosen one and its neighbours are seen
    var list = PlayersList;
    NovaList_Move(list, layout.x, layout.y, layout.width, layout.visible * step - apart, count * step - apart, Focus * step, layout.height, step, step);
    NovaMenu_Heading(Say("menus.players.who"));
    for (var i = 0; i < count; i++) {
        var py = list.y + i * step - list.shown;
        // Cards that leave the page at its upper or lower end fade away
        var out = max(list.y - py, py - (list.y + (layout.visible - 1) * step));
        var alpha = 1 - clamp(out / 30, 0, 1);
        if (alpha > 0) NovaPlayers_DrawCard(rows[i], py, i == Focus, alpha);
        if (alpha > 0.5 && list.hears) NovaTap_Card(i, layout.x, py, layout.width, layout.height);
    }
    NovaList_DrawMore(list, 200, 4.5);
    NovaList_Cursor(list, layout.x, Focus * step, layout.width, layout.height);
    var prompts = global.Users[NovaPlayers_Focused()].Name == "" ? [NovaHint_Select(Say("menus.hint.create"))] : [NovaHint_Item(Say("menus.hint.edit")), NovaHint_Select()];
    NovaMenu_Hints(prompts);
}

// One player: the saved adventure, all records, and what can be done

global.NovaRecords = [
    {label: Say("menus.players.records.played"), stat: Stat.GamesPlayed, icon: sHUD_Map},
    {label: Say("menus.players.records.won"), stat: Stat.GamesWon, icon: sHUD_Crystal},
    {label: Say("menus.players.records.deaths"), stat: Stat.Deaths, icon: sHUD_Heart},
    {label: Say("menus.players.records.enemies"), stat: Stat.Monsters, icon: sHUD_Icon_Attack},
    {label: Say("menus.players.records.rupees"), stat: Stat.Rupees, icon: sHUD_Icon_Rupees},
    {label: Say("menus.players.records.treasures"), stat: Stat.Treasures, icon: sItem_Treasure},
    {label: Say("menus.players.records.best_time"), stat: Stat.BestTime, icon: -1},
    {label: Say("menus.explorer.wins"), stat: -1, icon: sHUD_Crystal}
];

function NovaPlayer_DrawRun(player, summary, x, y, width) {
    NovaUI_Panel(x, y, width, 74);
    if (!summary.saved) summary.character = NovaSetup_Load(player).character;
    if (summary.saved) NovaPostcard_Draw(player, summary, x + 7, y + 7, 80, 60);
    else NovaPostcard_DrawRoom(player, summary, x + 7, y + 7, 80, 60, 0.75);
    var left = x + 98;
    var right = x + width - 12;
    if (!summary.saved) {
        NovaUI_Text(left, y + 28, Say("menus.players.no_adventure"), 1, NovaQuiet);
        return;
    }
    NovaUI_Text(left, y + 6, NovaFloor_Name(summary.floor), 1.1, NovaGold);
    NovaUI_Text(right, y + 7, Say("menus.floor", {number: summary.floor}), 0.9, NovaQuiet, 1);
    NovaUI_Hearts(left - 1, y + 26, summary.health, summary.hearts, 10, 9.6, 20);
    var bonus = summary.bonus == StartingGear.None ? "" : "   " + global.NovaBonuses[summary.bonus].label;
    var told = NovaPlayTime(summary.time) + "   " + Say("menus.players.bosses", {number: summary.bosses}) + bonus;
    NovaUI_Text(left, y + 40, told, NovaUI_Fitting(told, right - left, 0.9), NovaCream);
    if (summary.preset == NovaExplorerPreset) NovaUI_Text(left, y + 55, NovaChallenges_Label(summary.preset), 0.9, NovaGold);
    else if (summary.level > 0) NovaUI_Text(left, y + 55, NovaChallenges_Label(summary.preset) + "   " + Say("menus.level", {number: summary.level}), 0.9, NovaGold);
}

function NovaPlayer_DrawRecords(player, x, y, width) {
    NovaUI_Panel(x, y, width, 74);
    var column = width / 2;
    for (var i = 0; i < array_length(global.NovaRecords); i++) {
        var record = global.NovaRecords[i];
        var px = x + 14 + (i mod 2) * column;
        var py = y + 7 + (i div 2) * 16;
        var value = record.stat < 0 ? NovaTrail_Wins(player) : NovaPlayer_Stat(player, record.stat);
        var best = record.stat == Stat.BestTime;
        if (record.icon != -1) NovaUI_Icon(record.icon, 0, px, py + 1, 11);
        var amount = best ? (value > 0 ? Time_Str(value) : "-") : string(value);
        var width = column - 50 - NovaUI_TextWidth(amount, 0.9);
        NovaUI_Text(px + 16, py, record.label, NovaUI_Fitting(record.label, width, 0.9), best && value > 0 ? NovaGold : NovaQuiet);
        NovaUI_Text(px + column - 28, py, amount, 0.9, best && value > 0 ? NovaGold : c_white, 1);
    }
}

function NovaPlayer_Draw() {
    var player = Edited;
    var menu = NovaMenu_Layout();
    var summary = NovaSave_Summary(player);
    NovaMenu_Heading([Say("menus.players"), summary.name]);
    NovaPlayer_DrawRun(player, summary, menu.left, menu.top, menu.width);
    NovaPlayer_DrawRecords(player, menu.left, menu.top + 80, menu.width);

    var actions = SayAll("menus.players.actions"), finger = max(32, NovaMenu_Finger());
    var width = (menu.width - 20) / 3, height = finger - 10;
    for (var i = 0; i < array_length(actions); i++) {
        var press = NovaTap_Button(i, menu.left + i * (width + 10) - 5, 167, width + 10, finger);
        NovaUI_Button(menu.left + i * (width + 10), 172, width, height, actions[i], i == Focus, 1.05, 1, press);
    }
    NovaMenu_Cursor(menu.left + Focus * (width + 10), 172, width, height, Dialog ? 0.4 : 1);
    var help = [Say("menus.players.help.play", {name: summary.name}), Say("menus.players.help.rename"), Say("menus.players.help.delete")];
    var block = NovaMenu_Block(help[Focus], menu.width, menu.hints_y - 187 - height, 0.9);
    NovaMenu_DrawBlock(block, 200, 177.5 + height, NovaCream, 0.5);
    if (Dialog) NovaMenu_Dialog(Say("menus.players.delete", {name: summary.name}), summary.saved ? Say("menus.players.delete.adventure", {number: summary.floor}) : Say("menus.players.delete.records"), DialogFocus, Say("menus.players.actions.3"));
    NovaMenu_Hints([NovaHint_Select()]);
}

// Answers true when the page has used the input
function NovaPlayer_Step(close) {
    if (Dialog) {
        var answer = NovaMenu_DialogStep(DialogFocus, close);
        DialogFocus = answer.focus;
        if (answer.result != "") Dialog = false;
        if (answer.result == "confirm") {
            NovaSetup_Forget(Edited);
            NovaPlayed_Forget(Edited);
            NovaKnown_Forget(Edited);
            NovaAssist_Forget(Edited);
            NovaButtons_Forget(Edited);
            NovaPostcard_Remove(Edited);
            global.UserIndex = Edited; // the author's function takes this one
            User_Delete();
            NovaMenu_RestorePlayer();
            NovaMenu_Go("players", 0);
        }
        return true;
    }
    var delta = NovaWay().x;
    if (delta == 0) return false;
    Focus = (Focus + delta + 3) mod 3;
    audio_play_sound(Sound_Text, 1, false);
    return true;
}

function NovaPlayer_Confirm() {
    switch (Focus) {
        case 0:
            NovaMenu_SelectPlayer(Edited);
            NovaMenu_Go("home", 0);
            break;
        case 1:
            TypedName = global.Users[Edited].Name;
            NameCell = 0;
            NameNotice = "";
            NovaMenu_Go("rename", 0);
            break;
        case 2: NovaMenu_Ask(); break;
    }
}

// Changing the name

#macro NovaLetters "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-., "
#macro NovaLetterCount 66 //then two more places: Erase letter and Save name

function NovaRename_Add(letter) {
    if (string_length(TypedName) < 8) TypedName += letter;
    NameNotice = "";
}

function NovaRename_Erase() { TypedName = string_delete(TypedName, string_length(TypedName), 1); }

// Whoever has a keyboard writes the name, and ENTER saves it then. The letters mean nothing else here. Answers whether one of their keys is down
function NovaRename_Types() {
    var typed = NovaKeys_Typed();
    if (typed == undefined) return false;
    if (typed == "") return true;
    if (typed == "\b") NovaRename_Erase();
    else if (string_pos(typed, NovaLetters) == 0) return true;
    else NovaRename_Add(typed);
    NameCell = NovaLetterCount + 1;
    audio_play_sound(Sound_Text, 1, false);
    return true;
}

// Answers true when the page has used the input
function NovaRename_Step() {
    // L erases and R adds a space, so names need fewer trips across the letters
    var erase = NovaPage_Pressed("nova_bag_previous");
    if (erase || NovaPage_Pressed("nova_bag_next")) {
        if (erase) NovaRename_Erase();
        else NovaRename_Add(" ");
        audio_play_sound(Sound_Text, 1, false);
        input_clear_momentary(true);
        return true;
    }
    var count = NovaLetterCount + 2;
    var way = NovaWay(true);
    NameCell = clamp((NameCell + way.x + count) mod count + way.y * 13, 0, count - 1);
    return false;
}

function NovaRename_Confirm() {
    if (NameCell < NovaLetterCount) NovaRename_Add(string_char_at(NovaLetters, NameCell + 1));
    else if (NameCell == NovaLetterCount) NovaRename_Erase();
    else if (string_trim(TypedName) == "") NameNotice = Say("menus.players.empty_name");
    else {
        global.Users[Edited].Name = TypedName;
        User_Save();
        NovaMenu_Go("player");
    }
}

// Each place lies where the way down from the letters leads: the space below A, Erase letter below B, Save name below all others.
// 66 letters cannot be as high as a finger, but on the glass of a phone they get all that the page has
function NovaRename_Cell(cell) {
    var place = cell - NovaLetterCount + 1;
    var row = place < 0 ? cell div 13 : 5;
    var column = place < 0 ? cell mod 13 : place;
    if (NovaTouch_There()) return {x: 27 + column * 26.6, y: 42 + row * 29.2, width: place == 2 ? 291.2 : 25.2, height: 27.6};
    return {x: 41 + column * 24.6, y: row == 5 ? 180 : 58 + row * 23.5, width: place == 2 ? 268.2 : 22, height: row == 5 ? 25 : 21.5};
}

// The signs of the two keys that write no letter, with their middle at (x, y)
function NovaRename_DrawErase(x, y, colour) {
    NovaUI_Arrow(x - 4, y, 8, 4, 1, colour);
    NovaUI_Fill(x - 2, y - 0.7, 8, 1.4, colour);
}

function NovaRename_DrawSpace(x, y, colour) {
    NovaUI_Fill(x - 6, y + 1.5, 12, 1.4, colour);
    for (var side = 0; side < 2; side++) NovaUI_Fill(x - 6 + side * 10.6, y - 1.9, 1.4, 4, colour);
}

// The letters as keys, and above them the name on eight places, between the two buttons that take a letter away and add a space
function NovaRename_Draw() {
    var menu = NovaMenu_Layout();
    NovaMenu_Heading([Say("menus.players"), NovaPrivacy_Profile(Edited), Say("menus.players.actions.2")]);
    NovaUI_Panel(menu.left, menu.top, menu.width, menu.height + (NovaTouch_There() ? 1 : 0));
    var line = NovaRename_Cell(0).y - (NovaTouch_There() ? 6 : 15);
    for (var i = 0; i < 8; i++) {
        var px = 200 + (i - 4) * 22;
        var next = i == string_length(TypedName);
        NovaUI_Fill(px + 2, line, 18, 1.4, next ? NovaGold : NovaQuiet, next ? 1 : 0.5);
        if (i >= string_length(TypedName)) continue;
        if (global.NovaStreamPrivacy) NovaUI_Fill(px + 7, line - 17, 8, 8, NovaCream, 1, 4);
        else NovaUI_Text(px + 11, line - 25, string_char_at(TypedName, i + 1), 1.6, c_white, 0.5);
    }
    if (NameNotice != "") NovaUI_Text(200, line - 20, NameNotice, 0.85, NovaKeyWord, 0.5); // there is no name then
    var erase = NovaPage_Binding("nova_bag_previous"), space = NovaPage_Binding("nova_bag_next"), size = NovaHint_Size();
    if (erase.__type == "key") {
        erase = input_binding_key(vk_backspace);
        space = input_binding_key(vk_space);
    }
    NovaUI_Glyph(erase, 82 - NovaUI_GlyphWidth(erase, size), line - 10, size);
    NovaRename_DrawErase(92, line - 10, NovaCream);
    NovaRename_DrawSpace(308, line - 10, NovaCream);
    NovaUI_Glyph(space, 318, line - 10, size);
    for (var i = 0; i <= NovaLetterCount; i++) {
        var cell = NovaRename_Cell(i);
        var colour = i == NameCell ? c_white : NovaCream;
        var middle = cell.x + cell.width / 2;
        NovaTap_Letter(i, cell);
        NovaUI_Glass(i == NameCell ? NovaGlass.Chosen : NovaGlass.Slot, cell.x, cell.y, cell.width, cell.height);
        if (i < NovaLetterCount - 1) NovaUI_Text(middle, cell.y + cell.height / 2 - 8.75, string_char_at(NovaLetters, i + 1), 1.15, colour, 0.5);
        else if (i == NovaLetterCount) NovaRename_DrawErase(middle, cell.y + cell.height / 2, colour);
        else NovaRename_DrawSpace(middle, cell.y + cell.height / 2, colour);
    }
    var save = NovaRename_Cell(NovaLetterCount + 1);
    NovaUI_Button(save.x, save.y, save.width, save.height, Say("menus.players.save_name"), NameCell == NovaLetterCount + 1, 1.1);
    NovaTap_Letter(NovaLetterCount + 1, save);
    var chosen = NovaRename_Cell(NameCell);
    NovaMenu_Cursor(chosen.x, chosen.y, chosen.width, chosen.height);
    NovaMenu_Hints([NovaHint_Select()]);
}
