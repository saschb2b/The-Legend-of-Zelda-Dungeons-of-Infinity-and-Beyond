// "New adventure": character, bonus and challenges. These are functions of oMenu.

function NovaSetup_Empty() {
    return {character: 0, bonus: StartingGear.None, challenges: NovaChallenges_None(), custom: undefined, explorer: false,
        randomizer: NovaRandom_Off(), randomizer_custom: undefined, last_seed: 0};
}

function NovaSetup_Key(player) { return "Player" + string(player); }

// Each player's last setup is remembered as 14 plain numbers, because an ini file cannot hold the quotes of JSON
function NovaSetup_Save() {
    var text = string(Draft.character < LinkCharacters ? Draft.character : LinkCharacter.Link) + "," + string(Draft.bonus);
    for (var i = 0; i < NovaChallengeCount; i++) text += "," + string(Draft.challenges[i]);
    var r = Draft.randomizer;
    var rtext = string(r.seed) + "," + string(r.enemies ? 1 : 0) + "," + string(r.bosses ? 1 : 0) + "," + string(r.items ? 1 : 0);
    ini_open("nova-menu.ini");
    NovaCustom_Remember(global.UserIndex, Draft.character);
    ini_write_real("Explorer", NovaSetup_Key(global.UserIndex), Draft.explorer);
    ini_write_string("Setup", NovaSetup_Key(global.UserIndex), text);
    if (NovaRandom_Any(r)) ini_write_string("Randomizer", NovaSetup_Key(global.UserIndex), rtext);
    else ini_key_delete("Randomizer", NovaSetup_Key(global.UserIndex));
    ini_close();
}

function NovaSetup_Forget(player) {
    ini_open("nova-menu.ini");
    NovaCustom_Remember(player, -1);
    ini_key_delete("Explorer", NovaSetup_Key(player));
    ini_key_delete("Setup", NovaSetup_Key(player));
    ini_key_delete("Randomizer", NovaSetup_Key(player));
    ini_close();
}

// Without a remembered setup the saved run has the character
function NovaSetup_Load(player) {
    var draft = NovaSetup_Empty();
    ini_open("nova-menu.ini");
    var chosen = NovaCustom_Find(ini_read_string("Looks", NovaSetup_Key(player), ""));
    var explorer = ini_read_real("Explorer", NovaSetup_Key(player), 0);
    var parts = string_split(ini_read_string("Setup", NovaSetup_Key(player), ""), ",");
    var rparts = string_split(ini_read_string("Randomizer", NovaSetup_Key(player), ""), ",");
    ini_close();
    var valid = array_length(parts) == 2 + NovaChallengeCount;
    for (var i = 0; valid && i < array_length(parts); i++) valid = parts[i] != "" && string_digits(parts[i]) == parts[i];
    if (valid) {
        draft.character = chosen >= 0 ? chosen : clamp(real(parts[0]), 0, LinkCharacters - 1);
        draft.bonus = clamp(real(parts[1]), 0, GearItems - 1);
        for (var i = 0; i < NovaChallengeCount; i++) draft.challenges[i] = clamp(real(parts[2 + i]), 0, i < ChallengeOptionCount ? 3 : 1);
        draft.explorer = explorer == 1 && NovaChallenges_Level(draft.challenges) == 0;
    } else draft.character = NovaSave_Summary(player).character;
    var rvalid = array_length(rparts) == 4;
    for (var i = 0; rvalid && i < 4; i++) rvalid = rparts[i] != "" && string_digits(rparts[i]) == rparts[i];
    if (rvalid) {
        draft.randomizer = {
            seed: clamp(floor(real(rparts[0])), 0, NovaRandom_SeedMax),
            enemies: real(rparts[1]) == 1,
            bosses: real(rparts[2]) == 1,
            items: real(rparts[3]) == 1
        };
        if (draft.randomizer.seed > 0) draft.last_seed = draft.randomizer.seed;
        if (NovaRandom_Mode(draft.randomizer) == 2) draft.randomizer_custom = NovaRandom_Copy(draft.randomizer);
    }
    return draft;
}

// player: an empty place from the list of players, or -1 for the current player
function NovaSetup_Open(player = -1) {
    SetupParent = Page;
    SetupPlayer = global.UserIndex;
    if (player >= 0) global.UserIndex = player;
    Draft = NovaSetup_Load(global.UserIndex);
    NovaMenu_Go("setup", 4);
}

function NovaSetup_Begin() {
    if (global.NovaOpenGame != undefined) NovaOpen_Prepare();
    if (global.Users[global.UserIndex].Name == "") {
        var before = global.Users[SetupPlayer].Prefs, chosen = [Pref.SFX, Pref.Music, Pref.CRT, Pref.ItemMsg];
        global.Users[global.UserIndex] = new User_Create();
        global.Users[global.UserIndex].Name = "Link";
        // The options and the buttons are those of the player before, or what somebody chose before their first adventure
        for (var i = 0; i < array_length(chosen); i++) global.Users[global.UserIndex].Prefs[chosen[i]] = before[chosen[i]];
        NovaButtons_SetByPlace(global.NovaButtonsByPlace);
        DungeonSeq_Init(global.UserIndex);
        User_Save();
    }
    NovaMenu_RememberPlayer();
    NovaSetup_Save();
    NovaPlayed_Mark();
    NovaCustom_Choose(Draft.character);
    global.LinkCharacterIndex = Draft.character < LinkCharacters ? Draft.character : LinkCharacter.Link;
    global.StartingGear = Draft.bonus;
    global.NovaExplorer = Draft.explorer;
    NovaChallenges_Apply(Draft.challenges);
    NovaRandom_Apply(Draft.randomizer);
    global.Continue = false;
    global.SaveLevel = false;
    NovaTell_Adventure(Draft);
    NovaMenu_Leave(Menu_StartGame, true);
}

function NovaSetup_Cycle(delta) {
    switch (Focus) {
        case 0: Draft.character = (Draft.character + delta + NovaCustom_Count()) mod NovaCustom_Count(); break;
        case 1: Draft.bonus = (Draft.bonus + delta + GearItems) mod GearItems; break;
        case 2: NovaSetup_CyclePreset(delta); break;
        case 3: NovaSetup_CycleRandomizer(delta); break;
    }
}

function NovaSetup_CycleRandomizer(delta) {
    var order = [0, 1];
    var current = NovaRandom_Mode(Draft.randomizer);
    if (current == 2) Draft.randomizer_custom = NovaRandom_Copy(Draft.randomizer);
    if (is_struct(Draft.randomizer_custom)) array_push(order, 2);
    var count = array_length(order);
    current = order[(array_get_index(order, current) + delta + count) mod count];
    if (current == 0) Draft.randomizer = NovaRandom_Off();
    else if (current == 1) Draft.randomizer = NovaRandom_Standard();
    else Draft.randomizer = NovaRandom_Copy(Draft.randomizer_custom);
}

// The player's own mix stays reachable, as one more entry after the presets
function NovaSetup_CyclePreset(delta) {
    var order = [NovaExplorerPreset, 0, 1, 2];
    var current = NovaChallenges_Preset(Draft.challenges, Draft.explorer);
    if (current < 0) {
        Draft.custom = NovaChallenges_Copy(Draft.challenges);
    }
    if (is_array(Draft.custom)) array_push(order, -1);
    var count = array_length(order);
    current = order[(array_get_index(order, current) + delta + count) mod count];
    Draft.explorer = current == NovaExplorerPreset;
    Draft.challenges = NovaChallenges_Copy(current < 0 ? Draft.custom : global.NovaPresets[current].values);
}

// Another character, never the same one again
function NovaSetup_Random() {
    var pick = irandom(NovaCustom_Count() - 2);
    Draft.character = pick >= Draft.character ? pick + 1 : pick;
    audio_play_sound(Sound_Text, 1, false);
    input_clear_momentary(true);
}

// `light` is the place of the light around a row. The two lines of help have room above the hints, or above the buttons of a touch screen.
// On the glass of a phone each row is as high as a finger, if that leaves enough of the stage, and the help stands beside the button. `part` is the size
// of the heroes
function NovaSetup_Layout() {
    var layout = {stage_y: 12, stage_h: 82, part: (82 - 18) / (98 - 18), value_center: 206,
        gear: {y: 96, height: 23, text: 100, light: 98.5, light_h: 19},
        challenges: {y: 119, height: 34, text: 120, light: 119, light_h: 32},
        randomizer: {y: 153, height: 24, text: 157, light: 155, light_h: 19},
        button: {x: 100, y: 180, width: 200, height: 20},
        help: {x: 200, y: 213, width: 340, align: 0.5}};
    var bottom = NovaMenu_Bottom(), row = min(NovaMenu_Finger(), (bottom - 88) / 4);
    if (row <= 24) return layout;
    layout.stage_h = bottom - 22 - 4 * row;
    // The name keeps its full height, even on an upright phone. Only the stage above it shrinks.
    layout.part = (layout.stage_h - 18) / (98 - 18);
    var top = 17 + layout.stage_h;
    layout.gear = {y: top, height: row, text: top + row / 2 - 8, light: top + 3, light_h: row - 5};
    layout.challenges = {y: top + row, height: row, text: max(top + row + 1, top + 1.5 * row - 17.5), light: top + row + 1.5, light_h: row - 3};
    layout.randomizer = {y: top + 2 * row, height: row, text: top + 2.5 * row - 8, light: top + 2 * row + 2, light_h: row - 5};
    layout.button = {x: 215, y: bottom - row, width: 160, height: row};
    layout.help = {x: 31, y: bottom - row / 2, width: 178, align: 0};
    return layout;
}

function NovaSetup_Help() {
    switch (Focus) {
        case 0: return Say("menus.setup.help.hero");
        case 1: return global.NovaBonuses[Draft.bonus].help;
        case 2:
            var preset = NovaChallenges_Preset(Draft.challenges, Draft.explorer);
            return preset < 0 ? Say("menus.setup.help.challenges") : global.NovaPresets[preset].help;
        case 3:
            var mode = NovaRandom_Mode(Draft.randomizer);
            if (mode == 0) return Say("menus.setup.help.randomizer.off");
            return mode == 1 ? Say("menus.setup.help.randomizer.on") : Say("menus.setup.help.randomizer.custom");
    }
    return is_struct(NovaSave_Of(global.UserIndex)) ? Say("menus.setup.help.replaces") : Say("menus.setup.help.begins");
}

// How many places this one stands from the light, on the shorter way around
function NovaSetup_HeroBeside(character) {
    var beside = character - HeroPlace;
    var count = NovaCustom_Count();
    return beside - round(beside / count) * count;
}

// Where somebody stands who is so many places from it. `near` is 1 in the light, `out` counts from the first place beside it, and y from the middle of the stage
function NovaSetup_HeroPlace(beside, part = 1) {
    var distance = abs(beside), near = 1 - NovaUI_Ease(distance), out = max(0, distance - 1), y = lerp(out * out - 11, 8, near);
    return {x: 200 + sign(beside) * (distance < 1 ? distance * 45 : 45 + out * 33), y: y * part, scale: lerp(1.45 + out * 0.05, 2.4, near) * part,
        mirror: (17 - y - distance * 1.5) * part, near: near, out: out, alpha: clamp((4.5 - distance) * 2, 0, 1)};
}

// The heroes on a round stage: the chosen one steps into the light and turns once, the others wait in an arc behind
function NovaSetup_DrawHeroes() {
    var layout = NovaSetup_Layout();
    var menu = NovaMenu_Layout();
    var top = layout.stage_y, part = layout.part;
    var middle_y = top + 59 * part;
    if (HeroShown != Draft.character) {
        HeroShown = Draft.character;
        HeroTurn = current_time;
    }
    var passed = current_time - HeroTime;
    HeroTime = current_time;
    HeroPlace = passed > 250 ? Draft.character : HeroPlace + NovaSetup_HeroBeside(Draft.character) * (1 - power(0.74, passed * 0.06));

    NovaUI_Panel(menu.left, top, menu.width, layout.stage_h);
    // A cool light behind the row, so that dark ones stand out as well
    NovaSoft_Draw(NovaSoft.Pool, menu.left + 2, top + 2, menu.width - 4, 78 * part, #7C70BC, 0.42);
    NovaStage_Draw(200, middle_y, 330, 38 * part, 4, 0, 8 * part, 115);
    NovaStage_Beam(200, top + 1, middle_y + 13 * part, 130);
    var count = NovaCustom_Count();
    for (var mirrored = 1; mirrored >= 0; mirrored--) {
        for (var far = min(5, count div 2); far >= 0; far--) {
            for (var i = 0; i < count; i++) {
                var beside = NovaSetup_HeroBeside(i);
                if (round(abs(beside)) == far) NovaSetup_DrawHero(i, NovaSetup_HeroPlace(beside, part), middle_y, mirrored);
            }
        }
    }
    var name = NovaCustom_Name(Draft.character);
    var size = min(13, 194 / max(1, NovaUI_HeadingWidth(name, 1)));
    var width = NovaUI_HeadingWidth(name, size), name_y = top + layout.stage_h - 14;
    NovaUI_Heading(200, name_y, name, size, 0.5);
    if (Focus == 0) NovaMenu_Arrows(200 - width / 2 - 12, 200 + width / 2 + 12, name_y + 4.5);
    NovaUI_Text(menu.right - 20, name_y - 3, string(Draft.character + 1) + " / " + string(count), 0.85, NovaQuiet, 1);
    if (SetupList.hears) NovaTap_Heroes(menu.left, top, menu.width, layout.stage_h, 78 * part, width / 2 + 12);
}

function NovaSetup_DrawHero(character, place, middle_y, mirrored) {
    var py = middle_y + place.y;
    var colour = merge_color(merge_color(#C2B8D2, #A89DBC, clamp(place.out / 3, 0, 1)), c_white, place.near);
    if (mirrored) NovaFigure_Mirror(character, NovaSetup_Pose(character), place.x, py, place.scale, place.mirror, place.alpha * 0.3, colour);
    else {
        NovaStage_Shade(place.x, py - 0.5, 21 * place.scale, place.alpha * 0.7, 0.3);
        NovaFigure_Draw(character, NovaSetup_Pose(character), place.x, py, place.scale, place.alpha, colour, 0.35);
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
    var gear = layout.gear, challenges = layout.challenges, randomizer = layout.randomizer;
    NovaUI_Panel(menu.left, gear.y, menu.width, gear.height + challenges.height + randomizer.height);

    var py = gear.text;
    var focused = Focus == 1;
    var gear_name = Say("menus.setup.gear"), challenge_name = Say("menus.setup.challenges"), randomizer_name = Say("menus.setup.randomizer");
    var label_size = min(1.05, (center - left - 62) / max(1, NovaUI_TextWidth(gear_name), NovaUI_TextWidth(challenge_name), NovaUI_TextWidth(randomizer_name)));
    NovaUI_Text(left, py, gear_name, label_size, focused ? c_white : NovaQuiet);
    var label = global.NovaBonuses[Draft.bonus].label;
    NovaUI_Text(center, py, label, NovaUI_Fitting(label, 100, 1.05), focused ? NovaGold : NovaCream, 0.5);
    if (focused) NovaMenu_Arrows(center - 56, center + 56, py + 8);
    if (Draft.bonus != StartingGear.None) NovaUI_Icon(global.GearSprites[Draft.bonus * 4], global.GearSprites[Draft.bonus * 4 + 1], right - 21, py - 2, 18);

    py = challenges.text;
    focused = Focus == 2;
    var preset = NovaChallenges_Preset(Draft.challenges, Draft.explorer);
    var level = NovaChallenges_Level(Draft.challenges);
    NovaUI_Text(left, py, challenge_name, label_size, focused ? c_white : NovaQuiet);
    var preset_name = NovaChallenges_Label(preset), level_name = Say("menus.level", {number: level});
    NovaUI_Text(center, py, preset_name, NovaUI_Fitting(preset_name, 100, 1.05), focused || level > 0 ? NovaGold : NovaCream, 0.5);
    if (focused) NovaMenu_Arrows(center - 56, center + 56, py + 8);
    NovaUI_Text(right, py, level_name, NovaUI_Fitting(level_name, right - center - 62, 0.95), level > 0 ? NovaGold : NovaQuiet, 1);
    py += challenges.height < 35 ? 16.5 : 17.5;
    if (Draft.explorer) NovaUI_Text(center, py, Say("menus.explorer.retries"), 0.85, NovaCream, 0.5);
    else if (level == 0) NovaUI_Text(center, py, Say("menus.setup.no_challenges"), 0.85, NovaQuiet, 0.5, 0.8);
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
    if (!Draft.explorer) NovaSetup_DrawLevel(right - 68.4, py + 4, level);

    py = randomizer.text;
    focused = Focus == 3;
    var rcfg = Draft.randomizer;
    var rmode = NovaRandom_Mode(rcfg);
    var rlabel = NovaRandomPage_ModeLabel(rmode);
    NovaUI_Text(left, py, randomizer_name, label_size, focused ? c_white : NovaQuiet);
    NovaUI_Text(center, py, rlabel, NovaUI_Fitting(rlabel, 100, 1.05), focused || rmode > 0 ? NovaGold : NovaCream, 0.5);
    if (focused) NovaMenu_Arrows(center - 56, center + 56, py + 8);
    if (rcfg.seed > 0) {
        var code = NovaRandom_SeedCode(rcfg.seed);
        NovaUI_Text(right, py + 0.5, code, NovaUI_Fitting(code, right - center - 62, 0.9), NovaGold, 1);
    } else if (rmode > 0) {
        var ricons = [];
        if (rcfg.enemies) array_push(ricons, sHUD_Icon_Attack);
        if (rcfg.bosses) array_push(ricons, sHUD_DungeonIcons);
        if (rcfg.items) array_push(ricons, sItem_Treasure);
        var rx = right - array_length(ricons) * 16 + 2;
        for (var i = 0; i < array_length(ricons); i++) NovaUI_Icon(ricons[i], 0, rx + i * 16, py + 1, 13);
    }

    if (!SetupList.hears) return;
    NovaTap_Setting(1, menu.left, gear.y, menu.width, gear.height, center, 56);
    // Beside their value a second tap opens the page that has each of them
    if (NovaTap_Setting(2, menu.left, challenges.y, menu.width, challenges.height, center, 56)) NovaTap_Confirm();
    if (NovaTap_Setting(3, menu.left, randomizer.y, menu.width, randomizer.height, center, 56)) NovaTap_Confirm();
}

function NovaSetup_Draw() {
    var layout = NovaSetup_Layout();
    var menu = NovaMenu_Layout();
    var button = layout.button, help = layout.help;
    NovaMenu_Heading(Say("menus.home.new"));
    // Only to tell a tap from a swipe: all of the page can be seen, so nothing moves
    NovaList_Move(SetupList, menu.left, layout.stage_y, menu.width, button.y + button.height + 3 - layout.stage_y, 0, 0, 0);
    NovaSetup_DrawHeroes();
    NovaSetup_DrawRows();
    NovaUI_Button(button.x, button.y, button.width, button.height, Say("menus.setup.begin"), Focus == 4, 1.2);
    if (SetupList.hears) NovaTap_Row(4, button.x, button.y - 3, button.width, button.height + 6);
    switch (Focus) {
        case 0: NovaMenu_Cursor(menu.left + 5, layout.stage_y + 5, menu.width - 10, layout.stage_h - 10); break;
        case 1: NovaMenu_Cursor(menu.left + 6, layout.gear.light, menu.width - 12, layout.gear.light_h); break;
        case 2: NovaMenu_Cursor(menu.left + 6, layout.challenges.light, menu.width - 12, layout.challenges.light_h); break;
        case 3: NovaMenu_Cursor(menu.left + 6, layout.randomizer.light, menu.width - 12, layout.randomizer.light_h); break;
        case 4: NovaMenu_Cursor(button.x, button.y, button.width, button.height); break;
    }
    var block = NovaMenu_Block(NovaSetup_Help(), help.width, help.align == 0 ? button.height : 26, 0.88);
    NovaMenu_DrawBlock(block, help.x, help.y - block.height / 2, NovaCream, help.align);

    var prompts = [];
    if (Focus == 0) array_push(prompts, NovaHint_Item(Say("menus.hint.random")));
    var customize = (Focus == 2 && !Draft.explorer) || Focus == 3;
    array_push(prompts, NovaHint_Select(customize ? Say("menus.hint.customize") : Say("menus.hint.begin")));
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
    NovaMenu_Heading([Say("menus.home.new"), Say("menus.setup.challenges")]);
    var layout = NovaOptions_Layout(60), below = layout.list_y + layout.picture_h;
    NovaMenu_Tabs(SayAll("menus.setup.tabs"), ChallengePage, layout.tabs_y);
    NovaUI_Panel(layout.list_x, layout.list_y, layout.list_w, layout.list_h);
    NovaSetup_DrawChallengeRows(layout);

    // The chosen one large, and how hard all of them are together
    var rows = global.NovaChallengePages[ChallengePage];
    var picture = global.NovaChallenges[rows[Focus]];
    var level = NovaChallenges_Level(Draft.challenges);
    NovaUI_Panel(layout.picture_x, layout.list_y, layout.picture_w, layout.picture_h);
    var stage = NovaOptions_DrawStage(layout.picture_x + 5, layout.list_y + 5, layout.picture_w - 10, layout.picture_h - 52);
    var chosen = Draft.challenges[rows[Focus]];
    var large = max(1, floor(40 / max(sprite_get_width(picture.icon), sprite_get_height(picture.icon)) * 4) / 4);
    NovaOptions_DrawThing(picture.icon, picture.frame, stage.x, stage.y, large, chosen != 0 ? c_white : #8A7F98);
    var label = NovaChallenges_Label(NovaChallenges_Preset(Draft.challenges, Draft.explorer));
    NovaUI_Text(stage.x, below - 44, label, NovaUI_Fitting(label, layout.picture_w - 12), level > 0 ? NovaGold : NovaCream, 0.5);
    NovaSetup_DrawLevel(stage.x - 34.2, below - 26, level);
    NovaUI_Text(stage.x, below - 19, Say("menus.level", {number: level}), 0.85, NovaQuiet, 0.5);

    if (layout.tall) NovaMenu_HelpBeside(picture.label, picture.help, layout.picture_x, layout.help_y, layout.picture_w, layout.help_h);
    else NovaMenu_HelpPanel(picture.label, picture.help);
    if (Dialog) NovaMenu_Dialog(Say("menus.setup.restore"), Say("menus.setup.restore.detail"), DialogFocus);
    NovaMenu_Hints([Dialog ? NovaHint_Select() : NovaHint_Item(Say("options.hint.defaults"))]);
}

function NovaSetup_DrawChallengeRows(layout) {
    var ui = global.NovaUI, before = ui.alpha, list = ChallengeList;
    var rows = global.NovaChallengePages[ChallengePage], count = array_length(rows), height = max(25, NovaMenu_Finger()), edge = layout.tall ? 4 : 5;
    NovaList_Move(list, layout.list_x, layout.list_y + edge, layout.list_w, layout.list_h - edge - 4, count * height, Focus * height, height);
    for (var i = 0; i < count; i++) {
        var py = list.y + i * height - list.shown, middle = py + height / 2, seen = NovaList_Seen(list, py, height);
        if (seen <= 0) continue;
        var challenge = global.NovaChallenges[rows[i]];
        var value = Draft.challenges[rows[i]];
        var focused = i == Focus;
        ui.alpha = before * seen;
        NovaUI_Icon(challenge.icon, challenge.frame, layout.row_x + 5, middle - 8, 16, value != 0 || focused ? 1 : 0.6);
        NovaUI_Row(layout.row_x + 27, py, layout.value_center - 35 - (layout.row_x + 27), height, challenge.label, focused, "", NovaUI_Fitting(challenge.label, layout.value_center - 35 - (layout.row_x + 27), 1.05));
        var size = NovaUI_Fitting(challenge.values[value], 54);
        NovaUI_Text(layout.value_center + 4, middle - 7.5 * size, challenge.values[value], size, value != 0 || focused ? NovaGold : NovaQuiet, 0.5);
        if (focused) NovaMenu_Arrows(layout.value_center - 29, layout.value_right - 1, middle);
        // Besides the colour, so nobody has to tell colours apart
        else if (value != 0) NovaUI_Fill(layout.value_right - 3, middle - 2.2, 4.4, 4.4, NovaGold, 1, 2.2);
        ui.alpha = before;
        if (list.hears) NovaTap_Setting(i, layout.row_x, py, layout.row_w, height, layout.value_center + 3, 32);
    }
    NovaList_DrawMore(list, layout.list_x + layout.list_w / 2, 1);
    NovaList_Cursor(list, layout.row_x, Focus * height + 1, layout.row_w, height - 2, Dialog ? 0.4 : 1);
}
