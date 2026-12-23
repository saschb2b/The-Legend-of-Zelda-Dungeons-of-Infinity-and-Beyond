// "New adventure": character, bonus and challenges. These are functions of oMenu.

function NovaSetup_Empty() {
    return {character: 0, bonus: StartingGear.None, challenges: NovaChallenges_None(), custom: undefined};
}

function NovaSetup_Key(player) { return "Player" + string(player); }

// Each player's last setup is remembered as 14 plain numbers, because an ini file cannot hold the quotes of JSON
function NovaSetup_Save() {
    var text = string(Draft.character) + "," + string(Draft.bonus);
    for (var i = 0; i < NovaChallengeCount; i++) text += "," + string(Draft.challenges[i]);
    ini_open("nova-menu.ini");
    ini_write_string("Setup", NovaSetup_Key(global.UserIndex), text);
    ini_close();
}

function NovaSetup_Forget(player) {
    ini_open("nova-menu.ini");
    ini_key_delete("Setup", NovaSetup_Key(player));
    ini_close();
}

// Without a remembered setup the saved run has the character
function NovaSetup_Load(player) {
    var draft = NovaSetup_Empty();
    ini_open("nova-menu.ini");
    var parts = string_split(ini_read_string("Setup", NovaSetup_Key(player), ""), ",");
    ini_close();
    var valid = array_length(parts) == 2 + NovaChallengeCount;
    for (var i = 0; valid && i < array_length(parts); i++) valid = parts[i] != "" && string_digits(parts[i]) == parts[i];
    if (valid) {
        draft.character = clamp(real(parts[0]), 0, LinkCharacters - 1);
        draft.bonus = clamp(real(parts[1]), 0, GearItems - 1);
        for (var i = 0; i < NovaChallengeCount; i++) draft.challenges[i] = clamp(real(parts[2 + i]), 0, i < ChallengeOptionCount ? 3 : 1);
    } else draft.character = NovaSave_Summary(player).character;
    return draft;
}

// player: an empty place from the list of players, or -1 for the current player
function NovaSetup_Open(player = -1) {
    SetupParent = Page;
    SetupPlayer = global.UserIndex;
    if (player >= 0) global.UserIndex = player;
    Draft = NovaSetup_Load(global.UserIndex);
    NovaMenu_Go("setup", 3);
}

function NovaSetup_Begin() {
    if (global.Users[global.UserIndex].Name == "") {
        global.Users[global.UserIndex] = new User_Create();
        global.Users[global.UserIndex].Name = "Link";
        DungeonSeq_Init(global.UserIndex);
        User_Save();
    }
    NovaMenu_RememberPlayer();
    NovaSetup_Save();
    NovaPlayed_Mark();
    global.LinkCharacterIndex = Draft.character;
    global.StartingGear = Draft.bonus;
    NovaChallenges_Apply(Draft.challenges);
    global.Continue = false;
    global.SaveLevel = false;
    Menu_StartGame();
}

function NovaSetup_Cycle(delta) {
    switch (Focus) {
        case 0: Draft.character = (Draft.character + delta + LinkCharacters) mod LinkCharacters; break;
        case 1: Draft.bonus = (Draft.bonus + delta + GearItems) mod GearItems; break;
        case 2: NovaSetup_CyclePreset(delta); break;
    }
}

// The player's own mix stays reachable, as one more entry after the presets
function NovaSetup_CyclePreset(delta) {
    var presets = array_length(global.NovaPresets);
    var current = NovaChallenges_Preset(Draft.challenges);
    if (current < 0) {
        Draft.custom = NovaChallenges_Copy(Draft.challenges);
        current = presets;
    }
    var count = presets + (is_array(Draft.custom) ? 1 : 0);
    current = (current + delta + count) mod count;
    Draft.challenges = NovaChallenges_Copy(current < presets ? global.NovaPresets[current].values : Draft.custom);
}

// Another character, never the same one again
function NovaSetup_Random() {
    var pick = irandom(LinkCharacters - 2);
    Draft.character = pick >= Draft.character ? pick + 1 : pick;
    audio_play_sound(Sound_Text, 1, false);
    input_clear_momentary(true);
}

function NovaSetup_Layout() {
    return {preview_x: 40, preview_y: 20, preview_w: 112, preview_h: 118, column: 194, selector: 160,
        bonus_y: 20, challenges_y: 62, begin_y: 132, begin_h: 22};
}

function NovaSetup_Help() {
    switch (Focus) {
        case 0: return "Your hero's look for this adventure. Random picks another.";
        case 1: return global.NovaBonuses[Draft.bonus].help;
        case 2:
            var preset = NovaChallenges_Preset(Draft.challenges);
            return preset < 0 ? "Your own mix of challenges. Customize changes each one." : global.NovaPresets[preset].help;
    }
    return is_struct(global.Users[global.UserIndex].SaveData) ? "Starts on floor 1. You confirm before your saved adventure is replaced." : "Starts on floor 1.";
}

function NovaSetup_Footer() {
    var prompts = [];
    if (Focus == 0) array_push(prompts, {binding: NovaBinding("item"), label: "Random"});
    if (Focus < 3) array_push(prompts, NovaHint_Change());
    array_push(prompts, NovaHint_Select(Focus == 2 ? "Customize" : "Begin", "Continue"));
    return NovaMenu_FooterRow(prompts);
}

function NovaSetup_Draw() {
    NovaMenu_Frame("New adventure");
    var layout = NovaSetup_Layout();
    var column = layout.column;

    // The character
    var left = layout.preview_x;
    var top = layout.preview_y;
    var center = left + layout.preview_w / 2;
    var name_y = top + layout.preview_h + 6;
    draw_set_color(c_black);
    draw_set_alpha(0.22);
    draw_rectangle(left, top, left + layout.preview_w, top + layout.preview_h, false);
    draw_set_color(c_white);
    draw_set_alpha(Focus == 0 ? 0.6 : 0.25);
    draw_rectangle(left, top, left + layout.preview_w, top + layout.preview_h, true);
    draw_set_color(c_black);
    draw_set_alpha(0.3);
    draw_ellipse(center - 18, top + 98, center + 18, top + 106, false);
    draw_set_color(c_white);
    draw_set_alpha(1);
    NovaCharacter_Draw(Draft.character, center - 24, top + 30 - (current_time div 400) mod 2, 3);
    var name = NovaCharacter_Name(Draft.character);
    NovaMenu_Text(name, center, name_y, Focus == 0, 0.9, fa_center);
    var half = NovaMenu_TextWidth(name) * 0.45 + 12;
    draw_set_alpha(Focus == 0 ? 1 : 0.35);
    NovaMenu_Arrow(center - half, name_y + 7, -1);
    NovaMenu_Arrow(center + half, name_y + 7, 1);
    draw_set_alpha(0.6);
    NovaMenu_Text(string(Draft.character + 1) + " / " + string(LinkCharacters), center, name_y + 18, false, 0.6, fa_center);
    draw_set_alpha(1);
    if (Focus == 0) NovaMenu_Selector(left - 22, name_y - 1);

    // The bonus
    NovaSetup_DrawHeading("BONUS", layout.bonus_y, 1, layout.bonus_y + 13);
    if (Draft.bonus != StartingGear.None) NovaMenu_Icon(global.GearSprites[Draft.bonus * 4], global.GearSprites[Draft.bonus * 4 + 1], column, layout.bonus_y + 12, 16);
    NovaMenu_Text(global.NovaBonuses[Draft.bonus].label, column + (Draft.bonus != StartingGear.None ? 22 : 0), layout.bonus_y + 13, Focus == 1, 0.85);

    // The challenges: name of the mix, how hard it is, and pictures of what is changed
    var preset = NovaChallenges_Preset(Draft.challenges);
    var level = NovaChallenges_Level(Draft.challenges);
    NovaSetup_DrawHeading("CHALLENGES", layout.challenges_y, 2, layout.challenges_y + 12);
    NovaMenu_Text(NovaChallenges_Label(preset), column, layout.challenges_y + 12, Focus == 2, 0.85, fa_left, preset == 0 || Focus == 2 ? c_white : NovaGold);
    for (var s = 0; s < 10; s++) {
        var full = s < ceil(level / 3);
        draw_set_alpha(full ? 1 : 0.2);
        draw_set_color(full ? NovaGold : c_white);
        draw_rectangle(column + s * 8, layout.challenges_y + 32, column + s * 8 + 5, layout.challenges_y + 37, false);
    }
    draw_set_alpha(0.75);
    NovaMenu_Text("Level " + string(level), column + 86, layout.challenges_y + 29, false, 0.6);
    draw_set_alpha(1);
    var icon_x = column;
    for (var i = 0; i < NovaChallengeCount; i++) {
        if (Draft.challenges[i] == 0) continue;
        NovaMenu_Icon(global.NovaChallenges[i].icon, global.NovaChallenges[i].frame, icon_x, layout.challenges_y + 44, 12);
        icon_x += 14;
    }
    if (level == 0) {
        draw_set_alpha(0.45);
        NovaMenu_Text("No extra challenges", column, layout.challenges_y + 45, false, 0.6);
    }

    // Beginning is the strongest thing on the page
    var bottom = layout.begin_y + layout.begin_h;
    draw_set_alpha(Focus == 3 ? 0.2 : 0.08);
    draw_rectangle(column - 8, layout.begin_y, 358, bottom, false);
    draw_set_color(Focus == 3 ? NovaGold : c_white);
    draw_set_alpha(Focus == 3 ? 1 : 0.35);
    draw_rectangle(column - 8, layout.begin_y, 358, bottom, true);
    draw_set_color(c_white);
    draw_set_alpha(1);
    NovaMenu_Text("Begin adventure", (column - 8 + 358) / 2, layout.begin_y + 4, Focus == 3, 0.95, fa_center);
    if (Focus == 3) NovaMenu_Selector(layout.selector, layout.begin_y + 3);

    NovaMenu_Help(NovaSetup_Help());
    NovaMenu_Footer(NovaSetup_Footer());
}

// The small heading of a row, and the marks of the row when it has the focus
function NovaSetup_DrawHeading(label, py, row, text_y) {
    var layout = NovaSetup_Layout();
    draw_set_alpha(0.55);
    NovaMenu_Text(label, layout.column, py, false, 0.55);
    draw_set_alpha(1);
    if (Focus != row) return;
    NovaMenu_Selector(layout.selector, text_y - 1);
    NovaMenu_Arrow(layout.column - 6, text_y + 7, -1);
    NovaMenu_Arrow(356, text_y + 7, 1);
}

// The page that changes each challenge, in three tabs

global.NovaChallengePages = [[0, 1, 2, 4, 5], [3, 6, 7, 8], [9, 10, 11]];

function NovaSetup_ChallengeStep(close) {
    if (Dialog) {
        var answer = NovaMenu_DialogStep(DialogFocus, close);
        DialogFocus = answer.focus;
        if (answer.result == "confirm") Draft.challenges = NovaChallenges_None();
        if (answer.result != "") Dialog = false;
        return true;
    }
    if (input_check_pressed("item")) {
        NovaMenu_Ask();
        return true;
    }
    return false;
}

function NovaSetup_CycleChallenge(delta) {
    var index = global.NovaChallengePages[ChallengePage][Focus];
    var count = array_length(global.NovaChallenges[index].values);
    Draft.challenges[index] = (Draft.challenges[index] + delta + count) mod count;
}

function NovaSetup_ChallengeFooter() {
    if (Dialog) return NovaMenu_FooterRow([NovaHint_Select()], "Back");
    return NovaMenu_FooterRow([NovaHint_Change(), {binding: NovaBinding("item"), label: "Defaults"}], "Back");
}

function NovaSetup_DrawChallenges() {
    NovaMenu_Frame(["New adventure", "Challenges"]);
    NovaOptions_DrawTabs({tabs: ["Survival", "Dungeon", "Restrictions"], tab: ChallengePage, page: "list"});
    var layout = NovaOptions_Layout();
    var rows = global.NovaChallengePages[ChallengePage];
    for (var i = 0; i < array_length(rows); i++) {
        var challenge = global.NovaChallenges[rows[i]];
        var value = Draft.challenges[rows[i]];
        var py = layout.rows_y + i * 24;
        var focused = i == Focus && !Dialog;
        var color = value != 0 && !focused ? NovaGold : c_white;
        NovaMenu_Icon(challenge.icon, challenge.frame, 58, py + 1, 12, value != 0 || focused ? 1 : 0.6);
        NovaMenu_Text(challenge.label, 76, py, focused, 0.85, fa_left, color);
        NovaMenu_Text(challenge.values[value], layout.value_center, py + 1, focused, 0.8, fa_center, color);
        if (focused) {
            NovaMenu_Selector(36, py);
            NovaMenu_Arrow(layout.arrow_left, py + 7, -1);
            NovaMenu_Arrow(layout.arrow_right, py + 7, 1);
        }
        if (value != 0) {
            // Besides the colour, so nobody has to tell colours apart
            draw_set_color(NovaGold);
            draw_circle(348, py + 7, 2, false);
            draw_set_color(c_white);
        }
    }
    var level = NovaChallenges_Level(Draft.challenges);
    draw_set_alpha(0.75);
    NovaMenu_Text(NovaChallenges_Label(NovaChallenges_Preset(Draft.challenges)) + "  Level " + string(level), 358, NovaMenu_Layout().header_y + 6, false, 0.7, fa_right, level > 0 ? NovaGold : c_white);
    draw_set_alpha(1);
    NovaMenu_Help(global.NovaChallenges[rows[Focus]].help);
    if (Dialog) NovaMenu_Dialog("Restore standard challenges?", "Every challenge returns to Hero's Path.", DialogFocus);
    NovaMenu_Footer(NovaSetup_ChallengeFooter());
}
