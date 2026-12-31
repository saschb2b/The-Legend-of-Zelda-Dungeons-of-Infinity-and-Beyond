// What a new adventure can be set up with, and how the menus name it.
// The menus hold the challenges as 12 numbers: the 9 of global.ChallengeOptions (0 to 3), then the 3 of global.Challenges (0 or 1).
#macro NovaChallengeCount 12

global.NovaBonuses = [ // in the order of StartingGear
    {label: Say("menus.gear.none"), help: Say("menus.gear.none.help")},
    {label: Say("menus.gear.rupees"), help: Say("menus.gear.rupees.help")},
    {label: Say("menus.gear.slot"), help: Say("menus.gear.slot.help")},
    {label: Say("menus.gear.heart"), help: Say("menus.gear.heart.help")},
    {label: Say("menus.gear.shield"), help: Say("menus.gear.shield.help")},
    {label: Say("menus.gear.rod"), help: Say("menus.gear.rod.help")},
    {label: Say("menus.gear.orbs"), help: Say("menus.gear.orbs.help")},
    {label: Say("menus.gear.antidote"), help: Say("menus.gear.antidote.help")}
];

global.NovaChallenges = [
    {label: Say("menus.challenges.start_hearts"), icon: sHUD_Heart, frame: 4, values: ["4", "3", "2", "1"], help: Say("menus.challenges.start_hearts.help")},
    {label: Say("menus.challenges.max_hearts"), icon: sItem_HeartPiece, frame: 0, values: ["16", "8", "6", "5"], help: Say("menus.challenges.max_hearts.help")},
    {label: Say("menus.challenges.max_defense"), icon: sHUD_Icon_Defense, frame: 0, values: SayAll("menus.challenges.max_defense"), help: Say("menus.challenges.max_defense.help")},
    {label: Say("menus.challenges.darkness"), icon: sHUD_Lamp, frame: 0, values: SayAll("menus.challenges.darkness"), help: Say("menus.challenges.darkness.help")},
    {label: Say("menus.challenges.start_slots"), icon: sItem_BagSlot, frame: 0, values: ["5", "4", "3", "2"], help: Say("menus.challenges.start_slots.help")},
    {label: Say("menus.challenges.max_rupees"), icon: sHUD_Icon_Rupees, frame: 0, values: SayAll("menus.challenges.max_rupees"), help: Say("menus.challenges.max_rupees.help")},
    {label: Say("menus.challenges.prices"), icon: sItem_Coupon, frame: 0, values: SayAll("menus.challenges.prices"), help: Say("menus.challenges.prices.help")},
    {label: Say("menus.challenges.enemies"), icon: sHUD_Icon_Attack, frame: 0, values: SayAll("menus.challenges.enemies"), help: Say("menus.challenges.enemies.help")},
    {label: Say("menus.challenges.curses"), icon: sItem_Medallion, frame: 0, values: SayAll("menus.challenges.curses"), help: Say("menus.challenges.curses.help")},
    {label: Say("menus.challenges.no_map"), icon: sHUD_Map, frame: 0, values: SayAll("options.toggle"), help: Say("menus.challenges.no_map.help")},
    {label: Say("menus.challenges.no_food"), icon: sItem_Food, frame: 0, values: SayAll("options.toggle"), help: Say("menus.challenges.no_food.help")},
    {label: Say("menus.challenges.wall_master"), icon: sEnemy_Wallmaster, frame: 0, values: SayAll("options.toggle"), help: Say("menus.challenges.wall_master.help")}
];

// Named after Zelda's harder second rounds
// The first three keep their old numbers. Explorer uses Hero's combat with a different rule for saving.
#macro NovaExplorerPreset 3
global.NovaExplorer = false;
global.NovaPresets = [
    {label: Say("menus.presets.hero"), help: Say("menus.presets.hero.help"), values: [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0]},
    {label: Say("menus.presets.second"), help: Say("menus.presets.second.help"), values: [1, 1, 0, 1, 0, 0, 1, 1, 1, 0, 0, 0]},
    {label: Say("menus.presets.master"), help: Say("menus.presets.master.help"), values: [2, 2, 1, 2, 1, 1, 2, 2, 2, 0, 0, 1]},
    {label: Say("menus.presets.explorer"), help: Say("menus.presets.explorer.help"), values: [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0]}
];

function NovaChallenges_None() { return array_create(NovaChallengeCount, 0); }

function NovaChallenges_Copy(values) {
    var copy = NovaChallenges_None();
    array_copy(copy, 0, values, 0, NovaChallengeCount);
    return copy;
}

// Between the menus' numbers and the arrays of the game or of a save
function NovaChallenges_Join(options, challenges) {
    var values = NovaChallenges_None();
    if (is_array(options)) for (var i = 0; i < min(ChallengeOptionCount, array_length(options)); i++) values[i] = clamp(floor(options[i]), 0, 3);
    if (is_array(challenges)) for (var i = 0; i < min(ChallengeCount, array_length(challenges)); i++) values[ChallengeOptionCount + i] = challenges[i] ? 1 : 0;
    return values;
}

function NovaChallenges_Apply(values) {
    global.ChallengeOptions = array_create(ChallengeOptionCount, 0);
    global.Challenges = array_create(ChallengeCount, false);
    for (var i = 0; i < ChallengeOptionCount; i++) global.ChallengeOptions[i] = values[i];
    for (var i = 0; i < ChallengeCount; i++) global.Challenges[i] = values[ChallengeOptionCount + i] == 1;
}

// How hard they are together
function NovaChallenges_Level(values) {
    var level = 0;
    for (var i = 0; i < NovaChallengeCount; i++) level += values[i];
    return level;
}

// The preset with these values, -1 for a mix of the player's own
function NovaChallenges_Preset(values, explorer = false) {
    if (explorer) return NovaExplorerPreset;
    for (var p = 0; p < array_length(global.NovaPresets); p++) if (array_equals(global.NovaPresets[p].values, values)) return p;
    return -1;
}

function NovaChallenges_Label(preset) { return preset < 0 ? Say("menus.presets.custom") : global.NovaPresets[preset].label; }

// The level of a run that was started with challenges
function NovaChallenges_Badge(px, py, level, size = 0.9, alpha = 1) {
    NovaUI_Icon(sHUD_Icon_Attack, 0, px - 1, py + 1, 11 * size, alpha);
    NovaUI_Text(px + 12 * size, py, Say("menus.level", {number: level}), size, NovaGold, 0, alpha);
}
