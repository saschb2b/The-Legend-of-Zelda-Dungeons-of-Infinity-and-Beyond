// What the anonymous statistics hear of the game: where the player is, and what happens there. The table in docs/STATISTICS.md has every event, what
// it says and what it is good for. NovaStatistics.gml asks the player.
//
// All of this only looks, and nothing is told after a no or in a program that sends nothing. Nor does telling mean sending: how smoothly a place ran, how
// long the player was there, when all of it is sent, and that it waits on the device until somebody has answered, is the business of the program
// (engine/app/statistics.h).
//
//   NovaTell_Step()       in every step of the title, the menu and the game: finds out by itself where the player is, and what goes on there
//   NovaTell_Hurt(who)    right before something takes hearts: an object, or a word. The last one has ended the adventure
//   NovaTell_Forget()     somebody has said no
//   all others            once, where it happens
//
// Names are those of the game, never one that somebody has typed. Numbers that could tell one player from the others are told in steps.

NovaTell_Forget();
global.NovaTellFloors = ["forest", "castle", "basement", "prison", "catacombs", "sewers", "village", "lanmola", "ruins", "temple", "mines", "moldorm", "fortress", "agahnim"];

function NovaTell_On() { return (global.NovaStatistics ?? true) && beyond_statistics() && !NovaBench_Runs(); }

// A later Yes starts with no unfinished visit, purchase or game from before the No.
function NovaTell_Forget(started = false) {
    global.NovaTell = {place: "", started: started, hurt: "", arena: undefined, visits: array_create(NovaPartyMost, undefined)};
}

function NovaTell_Event(name, data, place = global.NovaTell.place) { beyond_tell(place, name, data); }

function NovaTell_Arrive(place) {
    if (place == global.NovaTell.place) return;
    global.NovaTell.place = place;
    beyond_tell(place);
}

// The device has one page and one measure of its pace. They follow the first hero. Each local hero has a turn in oGame, and can be
// looking at a different shop or playing a different machine without the others having left theirs.
function NovaTell_Step() {
    if (!NovaTell_On()) return;
    var tell = global.NovaTell, who = beyond_party_now();
    var plays = room == Room_Dungeon && is_struct(global.Level);
    if (who == 0) {
        for (var i = 1; i < NovaPartyMost; i++) {
            if (tell.visits[i] != undefined && (!plays || !NovaParty_Has(i) || beyond_party_apart())) NovaTell_Leave(i);
        }
    }
    if (!plays) {
        NovaTell_Leave(0);
        tell.arena = undefined;
        NovaTell_Arrive("/title");
        if (room == Room_Menu && !tell.started) NovaTell_Start();
        return;
    }
    if (who != 0 && beyond_party_apart()) return; // the other hero plays on another device
    var spot = global.Level.Index * 1000 + global.CurrentRoomIndex + (global.SaveLevel ? 0.5 : 0);
    var visit = tell.visits[who];
    if (visit == undefined || visit.spot != spot) {
        NovaTell_Leave(who);
        visit = NovaTell_Visit(spot);
        tell.visits[who] = visit;
        if (who == 0) {
            tell.arena = NovaTell_Arena();
            NovaTell_Arrive(visit.place);
        }
    }
    if (visit.shop != undefined) {
        var shop = visit.shop;
        shop.bought = max(shop.bought, (NovaTell_Sold() ?? 0) - shop.before);
    }
    if (who == 0 && tell.arena != undefined) NovaTell_Fight();
    NovaTell_Game(visit);
}

// ---- Words and numbers

// These are identifiers for the statistics in every language. Keep the ASCII case of the original names.
// "FootSoldier" and "Soldier_Simple" become "foot-soldier" and "soldier-simple"
function NovaTell_Word(name) {
    var word = "", before = "";
    for (var i = 1; i <= string_length(name); i++) {
        var letter = string_char_at(name, i);
        var plain = string_lettersdigits(letter);
        var begins = letter != string_lower(letter) && before != string_upper(before);
        if ((plain == "" || begins) && word != "" && string_char_at(word, string_length(word)) != "-") word += "-";
        word += string_lower(plain);
        before = letter;
    }
    return word;
}

// Who takes the hearts: "oEnemy_Rat" is "rat", "oBoss_Lanmola_Tail" is "lanmola-tail"
function NovaTell_Who(who) {
    if (is_string(who)) return who;
    var name = object_get_name(who);
    var kinds = ["oEnemy_", "oBoss_", "o"];
    for (var i = 0; i < 3; i++) if (string_pos(kinds[i], name) == 1) return NovaTell_Word(string_delete(name, 1, string_length(kinds[i])));
    return NovaTell_Word(name);
}

// The first of the steps that is not smaller, or the last one
function NovaTell_InSteps(number, steps) {
    var i = 0;
    while (i < array_length(steps) - 1 && steps[i] < number) i++;
    return steps[i];
}

function NovaTell_Time(seconds) { return NovaTell_InSteps(seconds, [1, 2, 3, 5, 10, 20, 30, 60, 120, 300, 600]); }

// Of the whole adventure, with all that was saved of it
function NovaTell_Minutes(time = Time_PlayingTotal()) { return NovaTell_InSteps(time / 60000000, [1, 2, 3, 5, 10, 20, 30, 60, 120, 300]); }

function NovaTell_Days(days) { return days < 0 ? "never" : (days == 0 ? "today" : (days == 1 ? "1" : (days <= 7 ? "2-7" : (days <= 30 ? "8-30" : "31+")))); }

function NovaTell_Count(count) { return count <= 1 ? string(count) : (count <= 5 ? "2-5" : (count <= 20 ? "6-20" : "21+")); }

function NovaTell_Preset(values) {
    if (global.NovaExplorer) return "explorer";
    var preset = NovaChallenges_Preset(values);
    return preset < 0 ? "own" : ["hero", "second", "master"][preset];
}

// Days since this player has begun or gone on with an adventure, -1 for never
function NovaTell_DaysSince(player) {
    ini_open("nova-menu.ini");
    var played = ini_read_real("LastPlayed", NovaPlayed_Key(player), 0);
    ini_close();
    return played > 0 ? max(0, floor(date_current_datetime()) - floor(played)) : -1;
}

// ---- Where

function NovaTell_Place() {
    if (global.SaveLevel) return "/tent";
    var index = global.Level.Index, here = global.CurrentRoomIndex;
    var village = TemplateCheck(here, RoomTemplateClass.Village, RoomTemplateClass_Village.House);
    if (village || TemplateCheck(here, RoomTemplateClass.Mines, RoomTemplateClass_Mines.House)) {
        var name = NovaTell_Word(global.Level.Rooms[here].TemplateName); // most of those where somebody lives have none
        return (village ? "/village/" : "/mines/") + (name == "" ? "house" : name);
    }
    return "/floor/" + (index < 10 ? "0" : "") + string(index) + "-" + global.NovaTellFloors[index];
}

// ---- What happens in the menu

// What the player's hands are on right now. The same gamepad can come as one in this start and as keys in the next, and somebody who has typed to get
// to the menu may take a gamepad for the game
function NovaTell_Control() {
    if (NovaTouch_There()) return global.NovaTouchWish.way == 1 ? "touch-stick" : "touch-pad";
    if (NovaPad_Expected() || input_profile_get() == "gamepad") return ["", "nintendo", "xbox", "playstation", "steam"][NovaPad_Family()];
    return NovaMouse_Clicks() ? "mouse" : "keys";
}

// Once in a start of the program, with the first menu: until then nobody has had to press anything
function NovaTell_Start() {
    global.NovaTell.started = true;
    var days = -1, adventures = 0;
    for (var i = 0; i < global.MaxUsers; i++) {
        var since = NovaTell_DaysSince(i);
        if (since >= 0) days = days < 0 ? since : min(days, since);
        adventures += NovaPlayer_Stat(i, Stat.GamesPlayed);
    }
    var device = beyond_device();
    NovaTell_Event("start", {
        days: NovaTell_Days(days),
        adventures: NovaTell_Count(adventures),
        before: device.last_end,
        seconds: NovaTell_Time(device.seconds),
        shaders: NovaTell_InSteps(device.shader_time, [0, 1, 2, 3, 5, 10, 20, 30, 60, 120, 300]),
        drawn: NovaTell_InSteps(device.picture_time, [0, 1, 2, 3, 5, 7, 10, 15, 20, 30, 50, 100]),
        control: NovaTell_Control(),
        picture: global.NovaHDView ? ["auto", "low", "medium", "high", "best"][global.NovaHDQuality] : "flat",
        blur: global.NovaHDBlur,
        vibration: global.NovaVibration,
        speaks: NovaTell_Speaks(),
        instead: NovaTell_Instead()
    });
}

// The language of the game. One that somebody has put into the folder `texts` has the name of their file, and that is nobody's business
function NovaTell_Speaks() {
    var there = beyond_languages();
    for (var i = 0; i < array_length(there); i++) if (there[i].ours && there[i].code == beyond_language()) return there[i].code;
    return "own";
}

// The language of the device, if the game speaks another one. "pt" and "pt-BR" are the same here
function NovaTell_Instead() {
    var device = os_get_language(), game = beyond_language();
    return device == "" || device == string_copy(game, 1, string_pos("-", game + "-") - 1) ? "none" : device;
}

function NovaTell_Adventure(draft) {
    if (!NovaTell_On()) return;
    var gear = ["none", "rupees", "slot", "heart", "shield", "rod", "orbs", "antidote"];
    NovaTell_Event("adventure", {hero: NovaTell_Word(global.NovaCharacterNames[draft.character < LinkCharacters ? draft.character : LinkCharacter.Link]), bonus: gear[draft.bonus],
        challenges: NovaTell_Preset(draft.challenges), level: NovaChallenges_Level(draft.challenges), control: NovaTell_Control()});
}

function NovaTell_Continue() {
    if (!NovaTell_On()) return;
    var run = NovaSave_Summary(global.UserIndex);
    NovaTell_Event("continue", {days: NovaTell_Days(NovaTell_DaysSince(global.UserIndex)), floor: run.floor, from: NovaTrail_Has(global.UserIndex) ? "room" : run.of_stairs ? "stairs" : "tent"});
}

// ---- What happens in an adventure

function NovaTell_Hurt(who) { if (NovaTell_On()) global.NovaTell.hurt = who; }

// The counters on the tables last the whole floor. Take their sum on entry, once for everybody in this room.
function NovaTell_Sold() {
    var sold = undefined;
    with (oShop) if (RoomIndex == global.CurrentRoomIndex) sold = (sold ?? 0) + ItemsSold;
    return sold;
}

function NovaTell_Visit(spot) {
    var visit = {spot: spot, place: NovaTell_Place(), shop: undefined, machine: noone, played: false, won: false, rupees: 0, more: 0};
    var visits = global.NovaTell.visits;
    for (var i = 0; i < NovaPartyMost; i++) {
        if (visits[i] == undefined || visits[i].spot != spot) continue;
        visit.shop = visits[i].shop;
        return visit;
    }
    var sold = NovaTell_Sold();
    if (sold != undefined) visit.shop = {before: sold, bought: 0};
    return visit;
}

// Only the last one out closes the visit. The room can already be asleep by then.
function NovaTell_Leave(who) {
    var visits = global.NovaTell.visits, visit = visits[who];
    if (visit == undefined) return;
    visits[who] = undefined;
    NovaTell_LeaveMachine(visit);
    if (visit.shop == undefined) return;
    for (var i = 0; i < NovaPartyMost; i++) if (visits[i] != undefined && visits[i].spot == visit.spot) return;
    NovaTell_Event("shop", {bought: visit.shop.bought}, visit.place);
}

// The machines of the arcade and the claw, from the moment in which one lights up until the player leaves it
function NovaTell_Game(tell) {
    var machine = noone, plays = false;
    if (instance_exists(global.Arcade_ActiveInst)) {
        machine = global.Arcade_ActiveInst.object_index;
        plays = global.Arcade_ActiveInst.State == ArcadeState.GameStarted;
    } else with (oClawMachine) if (State != ClawMachineState.Reset && NovaPartyScene_IsMine(id)) {
        machine = object_index;
        plays = true;
        tell.won = Win;
    }
    if (tell.played) tell.more = global.Inventory.ItemData[ItemClass.Rupee].Amount - tell.rupees;
    if (machine != tell.machine) {
        NovaTell_LeaveMachine(tell);
        tell.more = 0;
        tell.machine = machine;
        tell.rupees = global.Inventory.ItemData[ItemClass.Rupee].Amount;
    }
    if (plays) tell.played = true;
}

// One that was only looked at does not count. A slot machine is won if there are more rupees than before
function NovaTell_LeaveMachine(tell) {
    if (tell.played) {
        var result = "played";
        if (tell.machine == oClawMachine) result = tell.won ? "won" : "lost";
        else if (tell.machine == oArcade_Poker || tell.machine == oArcade_Mothula) result = tell.more > 0 ? "won" : (tell.more < 0 ? "lost" : "even");
        NovaTell_Event("game", {game: string_replace(string_replace(NovaTell_Who(tell.machine), "arcade-", ""), "-machine", ""), result: result}, tell.place);
    }
    tell.machine = noone;
    tell.played = false;
}

// The room of a boss, while the player is in it
function NovaTell_Arena() {
    var here = global.CurrentRoomIndex;
    if (!TemplateCheck(here, RoomTemplateClass.Other, RoomTemplateClass_Other.Boss) && !TemplateCheck(here, RoomTemplateClass.Other, RoomTemplateClass_Other.Unique, "FinalBoss")) return undefined;
    var arena = {name: "", kind: noone, from: -1, to: 0};
    switch (NovaRandom_BossAt(global.Level.Index)) {
        case DungeonLevel.CastleJails: arena.name = "armos"; arena.kind = oBoss_Armos; break;
        case DungeonLevel.LanmolasLair: arena.name = "lanmola"; arena.kind = oBoss_Lanmola; break;
        case DungeonLevel.MoldormsLair: arena.name = "moldorm"; arena.kind = oBoss_Moldorm; break;
        case DungeonLevel.Aghanim2: arena.name = "agahnim"; arena.kind = oBoss_Aghanim; break;
        default: return undefined;
    }
    return arena;
}

// A fight lasts from the first step in which its boss is there to the last. The three on the way leave a heart and a crystal behind
function NovaTell_Fight() {
    var arena = global.NovaTell.arena;
    if (instance_exists(arena.kind)) {
        arena.to = Time_PlayingTotal();
        if (arena.from < 0) arena.from = arena.to;
    }
    if (arena.from >= 0 && (global.GameBeaten || instance_exists(oBossHeartCrystal))) NovaTell_FightOver(true);
}

function NovaTell_FightOver(won) {
    var arena = global.NovaTell.arena;
    NovaTell_Event("boss", {name: arena.name, won: won, seconds: NovaTell_Time((arena.to - arena.from) / 1000000), hearts: ceil(global.Inventory.ItemData[ItemClass.Heart].Amount)});
    global.NovaTell.arena = undefined;
}

function NovaTell_Death() {
    if (!NovaTell_On()) return;
    var tell = global.NovaTell;
    if (tell.arena != undefined && tell.arena.from >= 0) NovaTell_FightOver(false);
    NovaTell_Event("death", {by: NovaTell_Who(tell.hurt), minutes: NovaTell_Minutes(), hearts: global.Inventory.ItemData[ItemClass.HeartPiece].Amount, bosses: oHUD.BossesDefeated});
}

function NovaTell_Victory() {
    if (!NovaTell_On()) return;
    var values = NovaChallenges_Join(global.ChallengeOptions, global.Challenges);
    NovaTell_Event("victory", {hero: NovaTell_Word(global.NovaCharacterNames[global.LinkCharacterIndex]), challenges: NovaTell_Preset(values), level: NovaChallenges_Level(values),
        minutes: NovaTell_Minutes(global.Time_PlayingTotalEnd), helped: NovaAssist_On(NovaAssist.Hearts) || NovaAssist_On(NovaAssist.Rupees)});
}

// The Save Tent is left. where: "on" to the next floor, "title" or "desktop"
function NovaTell_Tent(where) { if (NovaTell_On()) NovaTell_Event("tent", {to: where}); }

// The game is left for another adventure (0), the title (1) or the desktop (2). Who has died or won has told that already
function NovaTell_Quit(way) {
    if (!NovaTell_On()) return;
    var words = ["again", "title", "desktop"];
    if (global.SaveLevel) NovaTell_Tent(words[way]);
    else if (!global.LinkDead && !global.GameBeaten) NovaTell_Event("leave", {to: words[way], minutes: NovaTell_Minutes()});
    // On the way to the desktop there is no next step to notice the empty room.
    for (var i = 0; i < NovaPartyMost; i++) NovaTell_Leave(i);
}
