// A call, an empty battery or a crash takes no adventure away. On every floor that begins, and in the room of a tent, the game writes down what a tent
// would write, while the stairs are dark: a file of its own for each player beside the players, stairs-0 to stairs-4. If the next start finds it,
// Continue goes on from the beginning of that floor. A save of a tent stays what it is, and is offered when there is no such file.
//
// What ends the game without asking takes nothing away. Whoever is asked and says yes gives up the floor: the file goes with every way out of the game
// (oQuit), and also with a death, a victory, a new adventure, a tent and the player. So it brings nobody back from a death.
//
// The dice and everything that the game takes from lists come along, as they are right before the floor is made. So do the place where he stands then, at
// which many enemies look first, and the order in which things are found when they touch (world/bodies.h). So the same floor is made again, and nobody
// gets another one by closing the game. Only a floor whose making has ended the program is made with new dice.
//
// Nobody waits for the disk (system/quiet_files.h). The file: "1 TRIES", a new line, and the rest as JSON. TRIES says how often somebody has gone on with
// it without seeing the floor.

#macro NovaStairs_Kind "1"
#macro NovaStairs_Seen 10    // steps after which he has seen it
#macro NovaStairs_Tries 3    // so often it is made in the same way, if nobody said that the program crashed or stood still

global.NovaStairs = {
    runs: array_create(global.MaxUsers, undefined),  // what each player can go on with, as NovaStairs_Take makes it
    texts: array_create(global.MaxUsers, ""),        // the same as JSON
    tries: array_create(global.MaxUsers, 0),
    goes: undefined,   // the one that Continue has chosen, until its floor is there
    steps: 0,          // until he has seen it
    held: 0,           // steps until it is written again (NovaStairs_Listen)
    is_killed: environment_get_variable("CFW_NAME") != "" // whether SELECT and START end the program from outside
};

function NovaStairs_File(player) { return "stairs-" + string(player); }

// ---- What Continue goes on with

// The run of a player, or -1: that of the stairs, which is always the later one, or that of the last tent
function NovaSave_Of(player) {
    if (NovaTrail_Has(player)) return global.NovaTrail.cards[player].save;
    var run = NovaStairs_Of(player);
    return run == undefined ? global.Users[player].SaveData : run.save;
}

// What he can go on with from the stairs. The one who travels in the benchmark comes behind the players, and has nothing
function NovaStairs_Of(player) { return player < global.MaxUsers ? global.NovaStairs.runs[player] : undefined; }
function NovaStairs_Has(player) { return NovaStairs_Of(player) != undefined; }

// Whether he comes to the beginning of a floor. In the room of a tent he is where a save there leads as well
function NovaStairs_IsFloor(player) {
    if (NovaTrail_Has(player)) return false;
    var run = NovaStairs_Of(player);
    return run != undefined && run[$ "tent"] != true;
}

// Right after the players
function NovaStairs_Read() {
    NovaTrail_Read();
    for (var i = 0; i < global.MaxUsers; i++) global.NovaStairs.runs[i] = NovaStairs_ReadOne(i);
    global.NovaStairs.goes = undefined;
}

function NovaStairs_ReadOne(player) {
    if (NovaSaved_IsOnlyHere(player)) return undefined; // his last tent is later, and the file only waits until the disk has that
    var user = global.Users[player], text = NovaQuiet_Read(NovaStairs_File(player)), line = string_pos("\n", text), run = undefined;
    var head = string_split(string_copy(text, 1, line - 1), " ");
    if (line == 0 || user.Name == "" || array_length(head) != 2 || head[0] != NovaStairs_Kind) return undefined;
    text = string_delete(text, 1, line);
    try {
        run = json_parse(text);
    } catch (_problem) {
        run = undefined;
    }
    if (!is_struct(run) || !is_struct(run[$ "save"])) return undefined;
    // That adventure has ended, or gone on, and only the file was not gone yet when the power went
    if (!NovaShape_IsList(run[$ "counts"], -infinity, infinity) || !array_equals(run.counts, NovaStairs_Counts(user))) {
        NovaStairs_End(player);
        return undefined;
    }
    if (!NovaRun_Fits(run.save, DungeonLevel.Aghanim2)) {
        if (is_struct(user.SaveData)) return undefined;
        array_push(global.NovaStrangeRuns, run.save); // of a later version: the menu says so, and it waits for that one
    }
    global.NovaStairs.texts[player] = text;
    // Whoever has closed the game meanwhile was only faster
    var last = beyond_device().last_end;
    global.NovaStairs.tries[player] = last == "ended" || last == "closed" ? 0 : NovaStairs_Number(head[1]);
    return run;
}

function NovaStairs_Number(text) { return string_digits(text) == "" ? 0 : real(string_digits(text)); }

// What the records count changes with every end of an adventure
function NovaStairs_Counts(user) {
    var counts = [];
    for (var i = Stat.GamesPlayed; i <= Stat.Treasures; i++) counts[i] = user.Stats[i];
    return counts;
}

// ---- A floor begins

// Of the game, right before it makes a floor, or the room of a tent on the way to the next one: nothing of the last one is left, and no die is thrown yet.
// The adventure is that of the first hero, whoever of two came to the stairs last. What the second one has is kept beside it, as in a tent (NovaPartyBags_Keep)
function NovaStairs_Note(index, is_tent) {
    if (index == DungeonLevel.Start || global.Continue || NovaBench_Runs()) return;
    var before = beyond_party_turn(0), stairs = global.NovaStairs, player = global.UserIndex, goes = stairs.goes;
    stairs.steps = goes == undefined ? 0 : NovaStairs_Seen;
    if (goes != undefined && NovaStairs_IsSame(player)) NovaStairs_PutBack(goes);
    else {
        stairs.runs[player] = NovaStairs_Take(index, is_tent);
        stairs.texts[player] = json_stringify(stairs.runs[player]);
        stairs.tries[player] = goes == undefined ? 0 : 1;
        NovaStairs_Write(player);
    }
    if (goes != undefined) NovaQuiet_Wait(); // NovaStairs_Choose
    beyond_party_turn(before);
}

function NovaStairs_Write(player) {
    var stairs = global.NovaStairs;
    stairs.held = 0;
    NovaQuiet_Write(NovaStairs_File(player), NovaStairs_Kind + " " + string(stairs.tries[player]) + "\n" + stairs.texts[player]);
}

function NovaStairs_Take(index, is_tent) {
    var user = global.Users[global.UserIndex], save = new User_SaveDataStruct(), rooms = [], pool = global.UnusedRoomTemplatesList;
    save.Level = index;
    User_FillSaveData(save);
    for (var i = 0; i < array_length(pool); i++) for (var j = 0; j < array_length(pool[i]); j++) rooms[i][j] = NovaStairs_FromList(pool[i][j]);
    return {
        version: global.NovaVersion, save: save, tent: is_tent, found: NovaStatus_Found(),
        counts: NovaStairs_Counts(user), adds: StructCopy(global.StatsToAdd),
        plans: StructCopy(user.DungeonSeq), plan: StructCopy(user.DungeonSeqIndex),
        fortunes: StructCopy(user.UsedFortuneTellerReadings), graves: StructCopy(user.UsedCatacombGraveHeadings),
        rooms: rooms, turns: NovaStairs_FromList(global.RoomTransformTypeList), prisoners: NovaStairs_FromList(global.UnusedPrisoners),
        keepers: NovaStairs_FromList(global.UnusedShopKeepers), guests: NovaStairs_FromList(global.Arcade_UsedPlayers), justin: global.ShopkeeperJustin,
        place: [oLink.x, oLink.y], bodies: NovaBodies_State(), dice: NovaDice_State()
    };
}

function NovaStairs_FromList(list) {
    var values = array_create(ds_list_size(list));
    for (var i = 0; i < array_length(values); i++) values[i] = list[| i];
    return values;
}

// ---- Continue

// Of the menu: what the player has chosen. That somebody tries it has to be on the disk before the floor is made, and on the way there is time for that
function NovaStairs_Choose() {
    var stairs = global.NovaStairs, player = global.UserIndex;
    stairs.goes = stairs.runs[player];
    if (stairs.goes == undefined) return;
    stairs.tries[player]++;
    NovaStairs_Write(player);
}

function NovaStairs_Goes() { return global.Continue && global.NovaStairs.goes != undefined; }

// Whether the same floor can be made. Another version may have other rooms, and then the dice mean nothing
function NovaStairs_IsSame(player) {
    var goes = global.NovaStairs.goes, last = beyond_device().last_end;
    if (goes[$ "version"] != global.NovaVersion || !NovaStairs_IsWhole(goes)) return false;
    return global.NovaStairs.tries[player] <= (last == "crash" || last == "hung" ? 1 : NovaStairs_Tries);
}

function NovaStairs_IsWhole(run) {
    var pool = global.UnusedRoomTemplatesList, rooms = run[$ "rooms"];
    if (!is_array(rooms) || array_length(rooms) != array_length(pool)) return false;
    for (var i = 0; i < array_length(pool); i++) {
        if (!is_array(rooms[i]) || array_length(rooms[i]) != array_length(pool[i])) return false;
        for (var j = 0; j < array_length(pool[i]); j++) if (!NovaShape_IsList(rooms[i][j], 0, global.Templates_Room_Count[i][j] - 1)) return false;
    }
    if (!is_array(run[$ "plans"]) || array_length(run.plans) != DungeonClasses - 1 || !NovaShape_IsList(run[$ "plan"], 0, 9999) || array_length(run.plan) != DungeonClasses - 1) return false;
    for (var i = 0; i < DungeonClasses - 1; i++) {
        if (!NovaShape_IsList(run.plans[i], 0, array_length(global.Templates_Dungeon[i]) - 1) || run.plan[i] > array_length(run.plans[i])) return false;
    }
    var lists = ["turns", "prisoners", "keepers", "guests", "fortunes", "graves"];
    for (var i = 0; i < array_length(lists); i++) if (!NovaShape_IsList(run[$ lists[i]], 0, 9999)) return false;
    var place = run[$ "place"];
    if (!is_array(place) || array_length(place) != 2 || !is_numeric(place[0]) || !is_numeric(place[1])) return false;
    return array_length(run.turns) == TransformTypes && is_array(run[$ "dice"]) && is_array(run[$ "bodies"]) && (is_bool(run[$ "justin"]) || is_numeric(run[$ "justin"]));
}

function NovaStairs_PutBack(run) {
    var user = global.Users[global.UserIndex], pool = global.UnusedRoomTemplatesList;
    for (var i = 0; i < array_length(pool); i++) for (var j = 0; j < array_length(pool[i]); j++) NovaStairs_ToList(pool[i][j], run.rooms[i][j]);
    NovaStairs_ToList(global.RoomTransformTypeList, run.turns);
    NovaStairs_ToList(global.UnusedPrisoners, run.prisoners);
    NovaStairs_ToList(global.UnusedShopKeepers, run.keepers);
    NovaStairs_ToList(global.Arcade_UsedPlayers, run.guests);
    global.ShopkeeperJustin = run.justin;
    user.DungeonSeq = StructCopy(run.plans);
    user.DungeonSeqIndex = StructCopy(run.plan);
    user.UsedFortuneTellerReadings = StructCopy(run.fortunes);
    user.UsedCatacombGraveHeadings = StructCopy(run.graves);
    with (oLink) { // the making puts him where the stairs end
        x = run.place[0];
        y = run.place[1];
        HitBox.x = x;
        HitBox.y = y;
    }
    NovaBodies_PutBack(run.bodies);
    NovaDice_PutBack(run.dice);
}

function NovaStairs_ToList(list, values) {
    ds_list_clear(list);
    for (var i = 0; i < array_length(values); i++) ds_list_add(list, values[i]);
}

// Of oGame, in the place of the room behind a tent: he comes down the stairs once more
function NovaStairs_GoOn() {
    var goes = global.NovaStairs.goes, user = global.Users[global.UserIndex], of_tent = user.SaveData;
    user.SaveData = goes.save;
    User_LoadGame();
    user.SaveData = of_tent;
    if (NovaShape_IsList(goes[$ "adds"], -infinity, infinity) && array_length(goes.adds) == global.StatCount) global.StatsToAdd = StructCopy(goes.adds);
    global.SaveLevel = goes[$ "tent"] == true;
    global.Continue = false;
    if (global.SaveLevel) Dungeon_InitSaveLevel(global.ContinueLevel);
    else Dungeon_InitLevel(global.ContinueLevel);
    global.NovaStairs.goes = undefined;
    // Into the castle he does not come by stairs, and that floor does all this itself
    if (global.ContinueLevel == DungeonLevel.Castle) return;
    with (oLink) {
        State = LinkState.Descending;
        DescendingPhase = 2;
        image_index = 0;
        Link_ComeDown();
    }
    oRender.FadeIn();
}

// ---- It goes

// `after_players`: only when the disk has what was written about the players, which is a tent's save. Until then the file of the floor stays there
function NovaStairs_End(player = global.UserIndex, after_players = false) {
    if (NovaBench_Runs()) return;
    var stairs = global.NovaStairs;
    stairs.runs[player] = undefined;
    stairs.texts[player] = "";
    stairs.tries[player] = 0;
    stairs.steps = 0;
    stairs.held = 0;
    NovaQuiet_Remove(NovaStairs_File(player), after_players);
}

// He falls. With the pendant he gets up again
function NovaStairs_Dies() {
    if (global.NovaExplorer) return;
    if (!Inventory_ItemExists(ItemClass.Pendant, Pendant.Revival) || Curse_Check(CurseEffects.PendantsNoWork)) NovaStairs_End();
}

// ---- In every step of the game

function NovaStairs_Step() {
    if (NovaBench_Runs()) return;  // the one who travels there is no player who comes back
    var stairs = global.NovaStairs;
    if (stairs.texts[global.UserIndex] == "") return;
    if (stairs.steps > 0) {
        stairs.steps--;
        if (stairs.steps == 0) {
            stairs.tries[global.UserIndex] = 0;
            NovaStairs_Write(global.UserIndex);
        }
    }
    if (stairs.is_killed && !global.NovaExplorer) NovaStairs_Listen(stairs);
}

// On a handheld SELECT and START together end every program at once, from outside. That is a player who wants to leave as well, but nobody can be asked
// and the program does not hear of it. So the file is gone as long as one of the two is held, and comes back when nothing has happened
function NovaStairs_Listen(stairs) {
    var holds = false;
    for (var i = 0; i < gamepad_get_device_count(); i++) holds |= gamepad_button_check(i, gp_select) || gamepad_button_check(i, gp_start);
    if (holds) {
        if (stairs.held == 0) NovaQuiet_Remove(NovaStairs_File(global.UserIndex));
        stairs.held = 60;
    } else if (stairs.held > 0) {
        stairs.held--;
        if (stairs.held == 0) NovaStairs_Write(global.UserIndex);
    }
}
