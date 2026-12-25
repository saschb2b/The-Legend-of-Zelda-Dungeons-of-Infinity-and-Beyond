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
        NovaButtons_SetByPlace(global.NovaButtonsByPlace); // like the other buttons, they are those of the player before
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
    NovaTell_Adventure(Draft);
    NovaMenu_Leave(Menu_StartGame, true);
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

// The two lines of help have room above the hints, or above the buttons of a touch screen
function NovaSetup_Layout() {
    return {stage_y: 12, stage_h: 98, rows_y: 113, gear_h: 22, rows_h: 63, value_center: 206, begin_x: 100, begin_y: 180, begin_w: 200, begin_h: 20, help_y: 201.5};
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

// The nine heroes on a round stage: the chosen one steps into the light and turns once, the others wait in an arc behind
function NovaSetup_DrawHeroes() {
    var layout = NovaSetup_Layout();
    var menu = NovaMenu_Layout();
    var top = layout.stage_y;
    var middle_y = top + 59;
    if (HeroShown != Draft.character) {
        HeroShown = Draft.character;
        HeroTurn = current_time;
    }
    // The shorter way around
    var passed = current_time - HeroTime;
    HeroTime = current_time;
    var way = Draft.character - HeroPlace;
    way -= round(way / LinkCharacters) * LinkCharacters;
    if (passed > 250) way = 0;
    HeroPlace = passed > 250 ? Draft.character : HeroPlace + way * (1 - power(0.74, passed * 0.06));

    NovaUI_Panel(menu.left, top, menu.width, layout.stage_h);
    // A cool light behind the row, so that dark ones stand out as well
    NovaSoft_Draw(NovaSoft.Pool, menu.left + 2, top + 2, menu.width - 4, 78, #7C70BC, 0.42);
    NovaStage_Draw(200, middle_y, 330, 38, 4, 0, 8, 115);
    NovaStage_Beam(200, top + 1, middle_y + 13, 130);
    for (var mirrored = 1; mirrored >= 0; mirrored--) {
        for (var far = LinkCharacters div 2; far >= 0; far--) {
            for (var i = 0; i < LinkCharacters; i++) {
                var beside = i - HeroPlace;
                beside -= round(beside / LinkCharacters) * LinkCharacters;
                if (round(abs(beside)) == far) NovaSetup_DrawHero(i, beside, middle_y, mirrored);
            }
        }
    }
    var name = NovaCharacter_Name(Draft.character);
    var width = NovaUI_HeadingWidth(name, 13);
    NovaUI_Heading(200, top + 84, name, 13, 0.5);
    if (Focus == 0) NovaMenu_Arrows(200 - width / 2 - 12, 200 + width / 2 + 12, top + 88.5);
    NovaUI_Text(menu.right - 14, top + 81, string(Draft.character + 1) + " / " + string(LinkCharacters), 0.85, NovaQuiet, 1);
    NovaTap_Heroes(menu.left, top, menu.width, layout.stage_h);
}

// `beside` is how many places this one stands from the light
function NovaSetup_DrawHero(character, beside, middle_y, mirrored) {
    var distance = abs(beside);
    var near = 1 - NovaUI_Ease(distance);
    var out = max(0, distance - 1);
    var alpha = clamp((4.5 - distance) * 2, 0, 1);
    var px = 200 + sign(beside) * (distance < 1 ? distance * 45 : 45 + out * 33);
    var py = lerp(middle_y - 11 + out * out * 1.0, middle_y + 8, near);
    var scale = lerp(1.45 + out * 0.05, 2.4, near);
    var colour = merge_color(merge_color(#C2B8D2, #A89DBC, clamp(out / 3, 0, 1)), c_white, near);
    if (mirrored) NovaFigure_Mirror(character, NovaSetup_Pose(character), px, py, scale, middle_y + 17 - py - distance * 1.5, alpha * 0.3, colour);
    else {
        NovaStage_Shade(px, py - 0.5, 21 * scale, alpha * 0.7, 0.3);
        NovaFigure_Draw(character, NovaSetup_Pose(character), px, py, scale, alpha, colour, 0.35);
    }
}

// Once around when chosen, then on the spot while the player looks for a hero
function NovaSetup_Pose(character) {
    if (character != Draft.character) return NovaPose.Down;
    var turned = floor((current_time - HeroTurn) / 80);
    if (turned < 4) return [NovaPose.Right, NovaPose.Up, NovaPose.Left, NovaPose.Down][turned];
    return Focus == 0 ? NovaFigure_Walking() : NovaPose.Down;
}

// Ten steps from the standard adventure to the hardest one
function NovaSetup_DrawLevel(px, py, level, step = 7) {
    for (var i = 0; i < 10; i++) NovaUI_Fill(px + i * step, py, 5.4, 5.4, i < ceil(level / 3) ? NovaGold : #4A4060, 1, 2.7, 0.1);
}

function NovaSetup_DrawRows() {
    var layout = NovaSetup_Layout();
    var menu = NovaMenu_Layout();
    var left = menu.left + 16;
    var right = menu.right - 16;
    var center = layout.value_center;
    NovaUI_Panel(menu.left, layout.rows_y, menu.width, layout.rows_h);

    var py = layout.rows_y + 6;
    var focused = Focus == 1;
    NovaUI_Text(left, py, "Starting gear", 1.05, focused ? c_white : NovaQuiet);
    var label = global.NovaBonuses[Draft.bonus].label;
    NovaUI_Text(center, py, label, 1.05, focused ? NovaGold : NovaCream, 0.5);
    if (focused) NovaMenu_Arrows(center - 56, center + 56, py + 8);
    if (Draft.bonus != StartingGear.None) NovaUI_Icon(global.GearSprites[Draft.bonus * 4], global.GearSprites[Draft.bonus * 4 + 1], right - 21, py - 2, 20);

    py += layout.gear_h;
    focused = Focus == 2;
    var preset = NovaChallenges_Preset(Draft.challenges);
    var level = NovaChallenges_Level(Draft.challenges);
    NovaUI_Text(left, py, "Challenges", 1.05, focused ? c_white : NovaQuiet);
    NovaUI_Text(center, py, NovaChallenges_Label(preset), 1.05, focused || level > 0 ? NovaGold : NovaCream, 0.5);
    if (focused) NovaMenu_Arrows(center - 56, center + 56, py + 8);
    NovaUI_Text(right, py, "Level " + string(level), 0.95, level > 0 ? NovaGold : NovaQuiet, 1);
    py += 18;
    if (level == 0) NovaUI_Text(center, py, "No extra challenges", 0.85, NovaQuiet, 0.5, 0.8);
    else {
        var changed = 0;
        for (var i = 0; i < NovaChallengeCount; i++) changed += Draft.challenges[i] != 0;
        var step = min(16, 164 / max(1, changed));
        var px = min(center - changed * step / 2, right - 84 - changed * step); // off the level
        for (var i = 0; i < NovaChallengeCount; i++) {
            if (Draft.challenges[i] == 0) continue;
            NovaUI_Icon(global.NovaChallenges[i].icon, global.NovaChallenges[i].frame, px + 1, py, 14);
            px += step;
        }
    }
    NovaSetup_DrawLevel(right - 68.4, py + 4, level);
    NovaTap_Setting(1, menu.left, layout.rows_y, menu.width, 5 + layout.gear_h, center, 56);
    // Their name opens the page that has each of them
    if (NovaTap_Setting(2, menu.left, layout.rows_y + 5 + layout.gear_h, menu.width, 36, center, 56)) NovaTap_Confirm();
}

function NovaSetup_Draw() {
    var layout = NovaSetup_Layout();
    var menu = NovaMenu_Layout();
    NovaMenu_Heading("New adventure");
    NovaSetup_DrawHeroes();
    NovaSetup_DrawRows();
    NovaUI_Button(layout.begin_x, layout.begin_y, layout.begin_w, layout.begin_h, "Begin adventure", Focus == 3, 1.2);
    NovaTap_Row(3, layout.begin_x, layout.begin_y - 3, layout.begin_w, layout.begin_h + 6);
    switch (Focus) {
        case 0: NovaMenu_Cursor(menu.left + 5, layout.stage_y + 5, menu.width - 10, layout.stage_h - 10); break;
        case 1: NovaMenu_Cursor(menu.left + 6, layout.rows_y + 3.5, menu.width - 12, 20); break;
        case 2: NovaMenu_Cursor(menu.left + 6, layout.rows_y + 26, menu.width - 12, 34); break;
        case 3: NovaMenu_Cursor(layout.begin_x, layout.begin_y, layout.begin_w, layout.begin_h); break;
    }
    var lines = NovaUI_Lines(NovaSetup_Help(), 340, 0.88);
    var help_y = layout.help_y + (array_length(lines) == 1 ? 5 : 0);
    for (var i = 0; i < array_length(lines); i++) NovaUI_Text(200, help_y + i * 12, lines[i], 0.88, NovaCream, 0.5);

    var prompts = [];
    if (Focus == 0) array_push(prompts, NovaHint_Item("Random"));
    array_push(prompts, NovaHint_Select(Focus == 2 ? "Customize" : "Begin"));
    NovaMenu_Hints(prompts);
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
    if (NovaPage_Pressed("item")) {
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

function NovaSetup_DrawChallenges() {
    NovaMenu_Heading(["New adventure", "Challenges"]);
    var layout = NovaOptions_Layout();
    NovaMenu_Tabs(["Survival", "Dungeon", "Restrictions"], ChallengePage, layout.tabs_y);
    var rows = global.NovaChallengePages[ChallengePage];
    var top = layout.list_y + 5;
    var height = 25;
    NovaUI_Panel(layout.list_x, layout.list_y, layout.list_w, layout.list_h);
    for (var i = 0; i < array_length(rows); i++) {
        var challenge = global.NovaChallenges[rows[i]];
        var value = Draft.challenges[rows[i]];
        var focused = i == Focus;
        var middle = top + (i + 0.5) * height;
        NovaUI_Icon(challenge.icon, challenge.frame, layout.row_x + 5, middle - 8, 16, value != 0 || focused ? 1 : 0.6);
        NovaUI_Row(layout.row_x + 27, top + i * height, 90, height, challenge.label, focused, "", 1.05);
        NovaUI_Text(layout.value_center + 4, middle - 7.5, challenge.values[value], 1, value != 0 || focused ? NovaGold : NovaQuiet, 0.5);
        if (focused) NovaMenu_Arrows(layout.value_center - 29, layout.value_right - 1, middle);
        // Besides the colour, so nobody has to tell colours apart
        else if (value != 0) NovaUI_Fill(layout.value_right - 3, middle - 2.2, 4.4, 4.4, NovaGold, 1, 2.2);
        NovaTap_Setting(i, layout.row_x, top + i * height, layout.row_w, height, layout.value_center + 3, 32);
    }
    NovaMenu_Cursor(layout.row_x, top + Focus * height + 1, layout.row_w, height - 2, Dialog ? 0.4 : 1);

    // The chosen one large, and how hard all of them are together
    var picture = global.NovaChallenges[rows[Focus]];
    var level = NovaChallenges_Level(Draft.challenges);
    NovaUI_Panel(layout.picture_x, layout.list_y, layout.picture_w, layout.list_h);
    var stage = NovaOptions_DrawStage(layout.picture_x + 5, layout.list_y + 5, layout.picture_w - 10, 82);
    var chosen = Draft.challenges[rows[Focus]];
    var large = max(1, floor(40 / max(sprite_get_width(picture.icon), sprite_get_height(picture.icon)) * 4) / 4);
    NovaOptions_DrawThing(picture.icon, picture.frame, stage.x, stage.y, large, chosen != 0 ? c_white : #8A7F98);
    NovaUI_Text(stage.x, layout.list_y + 90, NovaChallenges_Label(NovaChallenges_Preset(Draft.challenges)), 1, level > 0 ? NovaGold : NovaCream, 0.5);
    NovaSetup_DrawLevel(stage.x - 34.2, layout.list_y + 108, level);
    NovaUI_Text(stage.x, layout.list_y + 115, "Level " + string(level), 0.85, NovaQuiet, 0.5);

    NovaMenu_HelpPanel(picture.label, picture.help);
    if (Dialog) NovaMenu_Dialog("Restore standard challenges?", "Every challenge returns to Hero's Path.", DialogFocus);
    NovaMenu_Hints([Dialog ? NovaHint_Select() : NovaHint_Item("Defaults")]);
}
