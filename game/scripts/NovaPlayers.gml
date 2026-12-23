// The list of players, the page of one player, and changing a name. These are functions of oMenu.

// The characters in the order of LinkCharacter
global.NovaCharacterNames = ["Link", "Girl", "Monkey", "Frog", "Fox", "Penguin", "Rabbit", "Wolf", "Mouse"];
function NovaCharacter_Name(character) { return global.NovaCharacterNames[character]; }

// Body and head from the character's own sheet, 16x24 pixels
function NovaCharacter_Draw(character, px, py, scale, color = c_white) {
    var sheet = global.LinkCharacterSpr[character];
    draw_sprite_part_ext(sheet, 0, 48, 16, 16, 16, px, py + 8 * scale, scale, scale, color, 1);
    draw_sprite_part_ext(sheet, 0, 16, 0, 16, 16, px, py, scale, scale, color, 1);
}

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
    return {x: 52, right: 364, top: 16, height: 32, gap: 4, sprite_x: 58, name_x: 80, stats_x: 292, selector: 30, rule_y: 204, help_y: 208};
}

function NovaPlayers_Help() {
    var player = NovaPlayers_Focused();
    if (global.Users[player].Name == "") return "Create a player with their own saves, records and controls.";
    var summary = NovaSave_Summary(player);
    var played = NovaPlayed_Text(player);
    return (summary.saved ? "Resume on floor " + string(summary.floor) + "." : "Start a new adventure.") + (played == "" ? "" : " Last played " + played + ".");
}

function NovaPlayers_Footer() {
    if (global.Users[NovaPlayers_Focused()].Name == "") return NovaMenu_FooterRow([NovaHint_Select("Create", "Continue")]);
    return NovaMenu_FooterRow([{binding: NovaBinding("item"), label: "Details"}, NovaHint_Select("Select", "Continue")]);
}

function NovaPlayers_DrawCard(px, py, right, height, focused, dashed) {
    if (focused) {
        draw_set_alpha(0.14);
        draw_rectangle(px, py, right, py + height, false);
    }
    draw_set_color(focused ? NovaGold : c_white);
    draw_set_alpha(focused ? 1 : 0.22);
    if (dashed) {
        for (var dx = px; dx < right; dx += 8) {
            draw_line(dx, py, min(dx + 4, right), py);
            draw_line(dx, py + height, min(dx + 4, right), py + height);
        }
        for (var dy = py; dy < py + height; dy += 8) {
            draw_line(px, dy, px, min(dy + 4, py + height));
            draw_line(right, dy, right, min(dy + 4, py + height));
        }
    } else draw_rectangle(px, py, right, py + height, true);
    draw_set_color(c_white);
    draw_set_alpha(1);
}

function NovaPlayers_Draw() {
    NovaMenu_Frame("Players");
    var layout = NovaPlayers_Layout();
    var rows = NovaPlayers_Rows();
    for (var i = 0; i < array_length(rows); i++) {
        var player = rows[i];
        var py = layout.top + i * (layout.height + layout.gap);
        var focused = i == Focus;
        var empty = global.Users[player].Name == "";
        NovaPlayers_DrawCard(layout.x, py, layout.right, layout.height, focused, empty);
        if (focused) NovaMenu_Selector(layout.selector, py + 8);
        if (empty) {
            NovaMenu_Text("+  New player", (layout.x + layout.right) / 2, py + 9, focused, 0.85, fa_center);
            continue;
        }
        var summary = NovaSave_Summary(player);
        if (summary.saved) NovaCharacter_Draw(summary.character, layout.sprite_x, py + 4, 1);
        else NovaCharacter_Draw(NovaSetup_Load(player).character, layout.sprite_x, py + 4, 1, c_gray);
        NovaMenu_Text(summary.name, layout.name_x, py + 3, focused, 0.8);
        if (player == global.UserIndex) NovaMenu_Text("CURRENT", layout.name_x + NovaMenu_TextWidth(summary.name) * 0.8 + 8, py + 6, false, 0.5, fa_left, NovaGold);
        var line = summary.saved ? "Floor " + string(summary.floor) + "  " + NovaPlayTime(summary.time) : "No saved run";
        draw_set_alpha(summary.saved ? 0.9 : 0.55);
        NovaMenu_Text(line, layout.name_x, py + 18, false, 0.6);
        draw_set_alpha(1);
        if (summary.level > 0) NovaChallenges_Badge(layout.name_x + NovaMenu_TextWidth(line) * 0.6 + 8, py + 18, summary.level);
        // The hearts of the run, below them all wins and deaths
        if (summary.saved) {
            draw_sprite(sHUD_Heart, 4, layout.stats_x, py + 5);
            NovaMenu_Text(string(floor(summary.health)) + "/" + string(summary.hearts), layout.stats_x + 10, py + 3, false, 0.6);
        }
        NovaMenu_Icon(sHUD_Crystal, 0, layout.stats_x, py + 18, 9);
        NovaMenu_Text(string(NovaPlayer_Stat(player, Stat.GamesWon)), layout.stats_x + 11, py + 18, false, 0.6);
        draw_sprite(sHUD_Heart, 0, layout.stats_x + 36, py + 19);
        NovaMenu_Text(string(NovaPlayer_Stat(player, Stat.Deaths)), layout.stats_x + 46, py + 18, false, 0.6);
    }
    NovaMenu_Rule(layout.rule_y);
    NovaMenu_Text(NovaPlayers_Help(), 44, layout.help_y, false, 0.6);
    NovaMenu_Footer(NovaPlayers_Footer());
}

// One player: the saved run, all records, and what can be done

global.NovaRecords = [
    {label: "Games played", stat: Stat.GamesPlayed, icon: sHUD_Map},
    {label: "Games won", stat: Stat.GamesWon, icon: sHUD_Crystal},
    {label: "Deaths", stat: Stat.Deaths, icon: sHUD_Heart},
    {label: "Monsters defeated", stat: Stat.Monsters, icon: sHUD_Icon_Attack},
    {label: "Rupees collected", stat: Stat.Rupees, icon: sHUD_Icon_Rupees},
    {label: "Treasures opened", stat: Stat.Treasures, icon: sItem_Treasure},
    {label: "Best time", stat: Stat.BestTime, icon: -1}
];

function NovaPlayer_Layout() {
    return {sprite_x: 44, sprite_y: 20, info_x: 92, records_y: 86, record_h: 15, column_a: 44, column_b: 206, column_w: 150,
        actions_y: 160, action_x: [60, 150, 240]};
}

function NovaPlayer_Draw() {
    var player = global.UserIndex;
    var summary = NovaSave_Summary(player);
    NovaMenu_Frame(["Players", summary.name]);
    var layout = NovaPlayer_Layout();
    var left = layout.info_x;
    var top = layout.sprite_y;
    NovaCharacter_Draw(summary.saved ? summary.character : NovaSetup_Load(player).character, layout.sprite_x, top, 2);
    NovaMenu_Text(summary.name, left, top);
    if (summary.saved) {
        NovaMenu_Text("Floor " + string(summary.floor) + "   " + NovaPlayTime(summary.time) + "   Bosses " + string(summary.bosses), left, top + 18, false, 0.65);
        draw_sprite(sHUD_Heart, 4, left, top + 33);
        var bonus = summary.bonus == StartingGear.None ? "No bonus" : global.NovaBonuses[summary.bonus].label;
        NovaMenu_Text(string(floor(summary.health)) + "/" + string(summary.hearts) + "   " + bonus, left + 10, top + 31, false, 0.65);
        NovaMenu_Text(NovaChallenges_Label(summary.preset) + (summary.level > 0 ? "  Level " + string(summary.level) : ""), left, top + 44, false, 0.65, fa_left, summary.level > 0 ? NovaGold : c_white);
    } else {
        draw_set_alpha(0.6);
        NovaMenu_Text("No saved run", left, top + 18, false, 0.65);
        draw_set_alpha(1);
    }

    draw_set_alpha(0.55);
    NovaMenu_Text("RECORDS", layout.column_a, layout.records_y - 12, false, 0.55);
    draw_set_alpha(1);
    for (var i = 0; i < array_length(global.NovaRecords); i++) {
        var record = global.NovaRecords[i];
        var px = i mod 2 == 0 ? layout.column_a : layout.column_b;
        var py = layout.records_y + (i div 2) * layout.record_h;
        var value = NovaPlayer_Stat(player, record.stat);
        var text = string(value);
        var color = c_white;
        if (record.stat == Stat.BestTime) {
            text = value > 0 ? Time_Str(value) : "-";
            if (value > 0) color = NovaGold;
        }
        if (record.icon != -1) NovaMenu_Icon(record.icon, 0, px, py, 9);
        NovaMenu_Text(record.label, px + 13, py, false, 0.6, fa_left, color);
        NovaMenu_Text(text, px + layout.column_w, py, false, 0.6, fa_right, color);
    }

    var actions = ["Play", "Rename", "Delete player"];
    for (var i = 0; i < array_length(actions); i++) {
        var focused = i == Focus && !Dialog;
        NovaMenu_Text(actions[i], layout.action_x[i], layout.actions_y, focused, 0.85);
        if (focused) NovaMenu_Selector(layout.action_x[i] - 22, layout.actions_y);
    }
    var help = ["Return to the adventure menu as " + summary.name + ".", "Change this player's name.", "Erase this player's save and records after you confirm."];
    NovaMenu_Help(help[Focus]);
    if (Dialog) NovaMenu_Dialog("Delete " + summary.name + "?", summary.saved ? "The floor " + string(summary.floor) + " run and all records are erased." : "All of this player's records are erased.", DialogFocus, "Delete player");
    NovaMenu_Footer(NovaMenu_FooterRow([NovaHint_Select("Select", "Continue")], "Back"));
}

// Answers true when the page has used the input
function NovaPlayer_Step(close) {
    if (Dialog) {
        var answer = NovaMenu_DialogStep(DialogFocus, close);
        DialogFocus = answer.focus;
        if (answer.result != "") Dialog = false;
        if (answer.result == "confirm") {
            NovaSetup_Forget(global.UserIndex);
            NovaPlayed_Forget(global.UserIndex);
            NovaAssist_Forget(global.UserIndex);
            User_Delete();
            NovaMenu_RestorePlayer();
            NovaMenu_Go("players", 0);
        }
        return true;
    }
    var delta = input_check_pressed("right") - input_check_pressed("left");
    if (delta == 0) return false;
    Focus = (Focus + delta + 3) mod 3;
    audio_play_sound(Sound_Text, 1, false);
    return true;
}

function NovaPlayer_Confirm() {
    switch (Focus) {
        case 0: NovaMenu_Go("home", 0); break;
        case 1:
            TypedName = global.Users[global.UserIndex].Name;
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

// Answers true when the page has used the input
function NovaRename_Step() {
    // L erases and R adds a space, so names need fewer trips across the letters
    var erase = input_check_pressed("nova_bag_previous");
    if (erase || input_check_pressed("nova_bag_next")) {
        if (erase) NovaRename_Erase();
        else NovaRename_Add(" ");
        audio_play_sound(Sound_Text, 1, false);
        input_clear_momentary(true);
        return true;
    }
    var count = NovaLetterCount + 2;
    if (input_check_pressed("right")) NameCell = (NameCell + 1) mod count;
    if (input_check_pressed("left")) NameCell = (NameCell + count - 1) mod count;
    if (input_check_pressed("down")) NameCell = min(count - 1, NameCell + 13);
    if (input_check_pressed("up")) NameCell = max(0, NameCell - 13);
    return false;
}

function NovaRename_Confirm() {
    if (NameCell < NovaLetterCount) NovaRename_Add(string_char_at(NovaLetters, NameCell + 1));
    else if (NameCell == NovaLetterCount) NovaRename_Erase();
    else if (string_trim(TypedName) == "") NameNotice = "Enter at least one letter.";
    else {
        global.Users[global.UserIndex].Name = TypedName;
        User_Save();
        NovaMenu_Go("player");
    }
}

function NovaRename_Footer() {
    return NovaMenu_FooterRow([{binding: NovaBinding("nova_bag_previous"), label: "Erase"}, {binding: NovaBinding("nova_bag_next"), label: "Space"},
        NovaHint_Select("Select", "Continue")], "Back");
}

function NovaRename_Draw() {
    NovaMenu_Frame(["Players", global.Users[global.UserIndex].Name, "Rename"]);
    NovaMenu_Text(TypedName + "_", 200, 22, false, 1.2, fa_center);
    draw_set_alpha(0.7);
    if (NameNotice != "") NovaMenu_Text(NameNotice, 200, 44, false, 0.6, fa_center, NovaGold);
    else NovaMenu_Text(string(string_length(TypedName)) + " / 8", 200, 44, false, 0.6, fa_center);
    draw_set_alpha(1);
    for (var i = 0; i < NovaLetterCount; i++) {
        var px = 53 + (i mod 13) * 24;
        var py = 65 + (i div 13) * 24;
        if (NameCell == i) NovaMenu_Selector(px - 12, py);
        NovaMenu_Text(string_char_at(NovaLetters, i + 1), px, py, NameCell == i);
    }
    NovaMenu_Text("Erase letter", 60, 201, NameCell == NovaLetterCount);
    NovaMenu_Text("Save name", 230, 201, NameCell == NovaLetterCount + 1);
    NovaMenu_Footer(NovaRename_Footer());
}
