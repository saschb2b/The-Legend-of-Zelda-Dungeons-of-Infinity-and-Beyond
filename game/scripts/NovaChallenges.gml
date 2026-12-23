// What a new adventure can be set up with, and how the menus name it.
// The menus hold the challenges as 12 numbers: the 9 of global.ChallengeOptions (0 to 3), then the 3 of global.Challenges (0 or 1).
#macro NovaChallengeCount 12

global.NovaBonuses = [ // in the order of StartingGear
    {label: "None", help: "Start with the standard gear."},
    {label: "100 Rupees", help: "Start with 100 rupees to spend in shops."},
    {label: "+1 Inventory slot", help: "Start with one more inventory slot."},
    {label: "+1 Heart", help: "Start with an extra heart container."},
    {label: "Wooden Shield", help: "Start with a Wooden Shield that blocks weak projectiles."},
    {label: "Rod of Stone", help: "Start with the Rod of Stone."},
    {label: "10 Fire Orbs", help: "Start with 10 Fire Orbs."},
    {label: "Antidote", help: "Start with an Antidote."}
];

global.NovaChallenges = [
    {label: "Start hearts", icon: sHUD_Heart, frame: 4, values: ["4", "3", "2", "1"], help: "Hearts at the start of the run. Standard: 4."},
    {label: "Max hearts", icon: sItem_HeartPiece, frame: 0, values: ["16", "8", "6", "5"], help: "The most heart containers you can hold. Standard: 16."},
    {label: "Max defense", icon: sHUD_Icon_Defense, frame: 0, values: ["Normal", "4", "3", "2"], help: "Caps how much armor protects you. Standard: no cap."},
    {label: "Darkness", icon: sHUD_Lamp, frame: 0, values: ["Normal", "More", "All dark", "No lights"], help: "More dark rooms. Higher settings force darkness and limit lights."},
    {label: "Start slots", icon: sItem_BagSlot, frame: 0, values: ["5", "4", "3", "2"], help: "Inventory slots at the start. Standard: 5."},
    {label: "Max rupees", icon: sHUD_Icon_Rupees, frame: 0, values: ["No limit", "400", "300", "200"], help: "The most rupees your wallet holds. Standard: no limit."},
    {label: "Shop prices", icon: sItem_Coupon, frame: 0, values: ["Normal", "1.5x", "2x", "2.5x"], help: "Multiplies shop prices. Standard: normal prices."},
    {label: "Enemies", icon: sHUD_Icon_Attack, frame: 0, values: ["Normal", "More", "Many", "Most"], help: "More enemies in each room. Standard: normal."},
    {label: "Curses", icon: sItem_Medallion, frame: 0, values: ["Normal", "2x", "4x", "6x"], help: "Multiplies the chance of curses. Standard: normal."},
    {label: "No map", icon: sHUD_Map, frame: 0, values: ["Off", "On"], help: "Dungeon maps are unavailable."},
    {label: "No food", icon: sItem_Food, frame: 0, values: ["Off", "On"], help: "No food appears, and food shops stay empty."},
    {label: "Wall Master", icon: sEnemy_Wallmaster, frame: 0, values: ["Off", "On"], help: "A Wall Master follows you through the dungeon and attacks."}
];

// Named after Zelda's harder second rounds
global.NovaPresets = [
    {label: "Hero's Path", help: "The standard adventure, with no extra challenges.", values: [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0]},
    {label: "Second Quest", help: "Fewer hearts, more enemies and curses, darker rooms and higher prices.", values: [1, 1, 0, 1, 0, 0, 1, 1, 1, 0, 0, 0]},
    {label: "Master Quest", help: "For veterans: few hearts, dark rooms, crowds of enemies and the Wall Master.", values: [2, 2, 1, 2, 1, 1, 2, 2, 2, 0, 0, 1]}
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
function NovaChallenges_Preset(values) {
    for (var p = 0; p < array_length(global.NovaPresets); p++) if (array_equals(global.NovaPresets[p].values, values)) return p;
    return -1;
}

function NovaChallenges_Label(preset) { return preset < 0 ? "Custom" : global.NovaPresets[preset].label; }

// The level of a run that was started with challenges
function NovaChallenges_Badge(px, py, level, size = 0.9, alpha = 1) {
    NovaUI_Icon(sHUD_Icon_Attack, 0, px - 1, py + 1, 11 * size, alpha);
    NovaUI_Text(px + 12 * size, py, "Level " + string(level), size, NovaGold, 0, alpha);
}
