// What the menus show about a player and their saved run.

function NovaSave_Summary(player) {
    var user = global.Users[player];
    var summary = {name: user.Name, saved: false, character: 0, floor: 0, health: 0, hearts: 0, time: 0, bosses: 0,
        bonus: StartingGear.None, level: 0, preset: 0, lamp: 0};
    if (user.Name == "" || !is_struct(user.SaveData)) return summary;
    var save = user.SaveData;
    summary.saved = true;
    summary.floor = NovaShape_IsNumber(save[$ "Level"]) ? max(0, floor(save.Level)) : 0;
    summary.time = NovaShape_IsNumber(save[$ "TimePlayed"]) ? save.TimePlayed : 0;
    if (!NovaSave_Complete(save)) return summary;
    summary.character = clamp(floor(save.LinkCharacterIndex), 0, LinkCharacters - 1);
    summary.bosses = save.BossesDefeated;
    summary.bonus = clamp(floor(save.BonusItem), 0, GearItems - 1);
    var values = NovaChallenges_Join(save.ChallengeOptions, save.Challenges);
    summary.level = NovaChallenges_Level(values);
    summary.preset = NovaChallenges_Preset(values);
    summary.lamp = save.Inventory.ItemData[ItemClass.Lamp].Index;
    summary.hearts = save.Inventory.ItemData[ItemClass.HeartPiece].Amount;
    summary.health = clamp(save.Inventory.ItemData[ItemClass.Heart].Amount, 0, summary.hearts);
    return summary;
}

// Whether this version can go on with it. What is in the file has been looked at once (NovaRepair), because the menus ask in every picture
function NovaSave_Complete(save) {
    if (!is_struct(save) || !is_struct(save[$ "Inventory"]) || !is_array(save[$ "ItemData"])) return false;
    for (var i = 0; i < array_length(global.NovaStrangeRuns); i++) if (global.NovaStrangeRuns[i] == save) return false;
    return true;
}

// Whether somebody who closes the game now loses a part of the adventure. Who has just saved, died or won does not
function NovaSave_Missing() {
    if (room != Room_Dungeon || !is_struct(global.Level) || NovaBench_Runs() || global.LinkDead || global.GameBeaten) return false;
    return !instance_exists(oSave) || oSave.Trouble != "";
}

// In a browser the page around the game asks then before it goes (platforms/browser/page.js)
global.NovaSaveSteps = time_source_create(time_source_global, 10, time_source_units_frames, function() { beyond_unsaved(NovaSave_Missing()); }, [], -1);
time_source_start(global.NovaSaveSteps);

function NovaPlayer_Stat(player, stat) {
    var stats = global.Users[player].Stats;
    return array_length(stats) > stat && is_numeric(stats[stat]) ? stats[stat] : 0;
}

// Microseconds as "1h 20m"
function NovaPlayTime(time) {
    var minutes = floor(max(0, time) / 60000000);
    if (minutes >= 60) return string(minutes div 60) + "h " + string(minutes mod 60) + "m";
    return string(max(minutes, time > 0 ? 1 : 0)) + "m";
}

// When each player played last, for the list of players
function NovaPlayed_Key(player) { return "Player" + string(player); }

function NovaPlayed_Mark() {
    ini_open("nova-menu.ini");
    ini_write_real("LastPlayed", NovaPlayed_Key(global.UserIndex), date_current_datetime());
    ini_close();
}

function NovaPlayed_Forget(player) {
    ini_open("nova-menu.ini");
    ini_key_delete("LastPlayed", NovaPlayed_Key(player));
    ini_close();
}

// "today", "yesterday", "5 days ago", or "" when it is unknown or the clock was wrong
function NovaPlayed_Text(player) {
    ini_open("nova-menu.ini");
    var played = ini_read_real("LastPlayed", NovaPlayed_Key(player), 0);
    ini_close();
    if (played <= 0) return "";
    var days = floor(date_current_datetime()) - floor(played);
    if (days < 0) return "";
    if (days == 0) return "today";
    if (days == 1) return "yesterday";
    return string(days) + " days ago";
}
