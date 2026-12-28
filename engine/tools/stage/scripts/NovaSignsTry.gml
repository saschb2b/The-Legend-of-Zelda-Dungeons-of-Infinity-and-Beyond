// What there is to feel and to hear through the walls of this floor (game/scripts/NovaDraught.gml, NovaListen.gml), for engine/tests/draughts.py. The first
// writes down every room and every door as one line of JSON.
function NovaSigns_List() {
    var rooms = [], doors = [], curtains = [];
    for (var i = 0; i < global.Level.RoomCount; i++) {
        var it = global.Level.Rooms[i];
        array_push(rooms, {x: it.x, y: it.y, w: it.width, h: it.height, grid: [it.GridX, it.GridY, it.GridW, it.GridH], kind: it.TemplateClass, sub: it.TemplateSubClass, name: it.TemplateName,
            hidden: it.Secret, dark: it.Lighting, song: it.RoomSongIndex, things: []});
    }
    with (oDoor) array_push(doors, {room: RoomIndex, to: ConnectedRoomIndex, x: x, y: y, side: Location, level: FloorLevel, status: Status, secret: SecretType, curtain: CurtainInst != noone});
    with (oCurtain) array_push(curtains, {x: x, y: y, side: Location, door: DoorInst != noone});
    static kinds = [oItem_Treasure, oTreasureLarge, oTorch, oWallLight, oWaterfall, oGemPondWater, oFairy_Queen, oNPC, oEnemy, oShop, oItem];
    for (var i = 0; i < array_length(kinds); i++) with (kinds[i]) {
        var at = Dungeon_GetRoomIndex(x, y);
        if (at >= 0 && at < array_length(rooms)) array_push(rooms[at].things, [object_get_name(object_index), floor(x - rooms[at].x), floor(y - rooms[at].y)]);
    }
    show_debug_message("SIGNS " + json_stringify({floor: global.Level.Index, boss: global.Level.RoomIndex_Boss, is_boss: global.Level.IsBossLevel, plan: global.Level.DungeonTemplate_Index, rooms: rooms, doors: doors, curtains: curtains}));
}

// Wakes up all that sleeps in other rooms, a step before they are listed or tried
function NovaSigns_Wake() { instance_activate_all(); }

// Puts the hero to every place at every wall of this floor and compares what he would feel and hear there with what is behind that wall
function NovaSigns_TryAll() {
    NovaDraught_Remember(global.CurrentRoomIndex);  // All others were asleep
    var hero = [oLink.x, oLink.y, oLink.FloorLevel, global.CurrentRoomIndex], text = "", wrong = 0, places = 0, felt = [0, 0, 0, 0], heard = 0, loudest = 0, met = {}, rooms = global.Level.Rooms, gold = 0, foes = 0;
    for (var room = 0; room < global.Level.RoomCount; room++) {
        global.CurrentRoomIndex = room;
        // Whether there is a chest that is shut, and who goes about in there
        var inside = NovaDraught_Room(room);
        gold += inside.gold;
        foes += array_length(inside.who) > 0;
        if (inside.gold != NovaSigns_IsGold(room) || !NovaSigns_AreThere(inside.who, room)) {
            wrong++;
            text += $"\nWRONG room {room}: chest {inside.gold}, foes {inside.who}";
        }
        var here = rooms[room], water = NovaListen_Look();
        for (var level = LOWER; level <= UPPER; level++) for (var side = 0; side < 4; side++) for (var out = 0; out < 80; out += 10) {
            var along = side < 2, foot = level == UPPER ? 40 : 64, long = along ? here.width : here.height;
            for (var at = foot + 10; at < long - foot; at += 6) {
                places++;
                oLink.FloorLevel = level;
                oLink.x = here.x + (along ? at : (side == 2 ? foot + 11 + out : here.width - foot - 10 - out));
                oLink.y = here.y + (along ? (side == 0 ? foot + 17 + out : here.height - foot - 4 - out) : at);
                var found = NovaDraught_Find(), comes = found == noone ? NovaComes.None : NovaDraught_Of(found);
                felt[comes]++;
                if (found != noone) met[$ string(real(found))] = true;
                if (!NovaSigns_IsTrue(found, comes, room)) {
                    if (++wrong <= 10) text += $"\nWRONG {comes} in room {room} at {oLink.x - here.x},{oLink.y - here.y}";
                }
                var much = 0;
                for (var i = 0; i < array_length(water); i++) with (oLink) much = max(much, NovaListen_Ask(water[i]));
                if (much <= 0) continue;
                heard++;
                loudest = max(loudest, much);
                if (!NovaSigns_IsWater(room) && ++wrong <= 10) text += $"\nWRONG water in room {room} at {oLink.x - here.x},{oLink.y - here.y}";
            }
        }
    }
    // And each of them has a place where he feels it
    with (oDoor) if (NovaDraught_Of(id) != NovaComes.None && !variable_struct_exists(met, string(real(id)))) {
        wrong++;
        text += $"\nWRONG never felt: room {RoomIndex} {Location} at {x - rooms[RoomIndex].x},{y - rooms[RoomIndex].y}, status {Status}";
    }
    oLink.x = hero[0];
    oLink.y = hero[1];
    oLink.FloorLevel = hero[2];
    global.CurrentRoomIndex = hero[3];
    show_debug_message($"draughts on floor {global.Level.Index}: {places} places, {felt[NovaComes.Air]} air, {felt[NovaComes.Breath]} breath, {felt[NovaComes.Gap]} gap, {gold} rooms with a chest and {foes} with foes, {heard} water up to {loudest}, {wrong} wrong" + text);
}

// Whether there is behind this door what he feels, by the rooms alone
function NovaSigns_IsTrue(door, comes, room) {
    if (door == noone) return true;
    var there = global.Level.Rooms[door.ConnectedRoomIndex], here = global.Level.Rooms[room];
    if (door.RoomIndex != room) return false;
    switch (comes) {
        case NovaComes.Air: return door.Status == DoorStatus.Curtain || there.Secret > 0 || here.Secret > 0;
        case NovaComes.Breath: return there.TemplateClass == RoomTemplateClass.Other && there.TemplateSubClass == RoomTemplateClass_Other.Boss && !there.Visited;
        case NovaComes.Gap: return (door.Status == DoorStatus.Closed || door.Status == DoorStatus.Locked) && (!there.Lighting || array_length(NovaDraught_Room(door.ConnectedRoomIndex).who) > 0);
    }
    return false;
}

function NovaSigns_IsGold(room) {
    with (oItem_Treasure) if (visible && image_index == 0 && WallInst != noone && Dungeon_GetRoomIndex(x, y) == room) return true;
    with (oTreasureLarge) if (visible && image_index == 0 && Dungeon_GetRoomIndex(x, y) == room) return true;
    return false;
}

// Whether these ways to go are those of the enemies in that room, all of them and no others
function NovaSigns_AreThere(who, room) {
    var here = array_create(array_length(NovaSigns_Goes()), false);
    with (oEnemy) if (Dungeon_GetRoomIndex(x, y) == room && Enemy_GoodForSpecialAttack(object_index)) here[NovaDraught_Goes(object_index)] = true;
    for (var goes = 1; goes < array_length(here); goes++) if (here[goes] != array_contains(who, goes)) return false;
    return true;
}

function NovaSigns_Goes() { return ["nobody", "boots", "heavy", "paws", "hops", "crawls", "wings"]; }

function NovaSigns_IsWater(room) {
    var rooms = global.Level.Rooms, here = rooms[room], is_plan = global.Level.Index == DungeonLevel.Village || global.Level.Index == DungeonLevel.Mines;
    if (is_plan) {
        with (oDoor) if (RoomIndex == room && ConnectedRoomIndex >= 0 && NovaListen_Of(rooms[ConnectedRoomIndex]) != NovaHears.None) return true;
        return false;
    }
    for (var i = 0; i < global.Level.RoomCount; i++) {
        var it = rooms[i];
        if (i != room && NovaListen_Of(it) != NovaHears.None && it.x <= here.x + here.width && here.x <= it.x + it.width && it.y <= here.y + here.height && here.y <= it.y + it.height) return true;
    }
    return false;
}

// --- How often somebody meets them -----------------------------------------------------------------------------------

// From now on it is counted for how many steps the hero is where he could feel air, and what he meets. `stops`: for so many steps he also stands still where somebody who plays
// does that: when he has come into a room for the first time, when the last enemy there has fallen, and when he has found something
function NovaSigns_Watch(stops) {
    global.NovaSigns = {stops: stops, level: -1, room: -1, since: 0, foes: false, finds: false, rest: 0, rested: 0, rooms: {}, doors: {}, met: {}, places: [], x: 0, y: 0};
}

// For every step of the bot. True as long as he stands still
function NovaSigns_Rests() {
    if (!variable_global_exists("NovaSigns") || !instance_exists(oLink) || global.Paused || oCamera.RoomTransition != NONE || global.CurrentRoomIndex < 0) return false;
    var it = global.NovaSigns, room = global.CurrentRoomIndex, foes = NovaBot_HasFoes(), name = string(room);
    if (it.level != global.Level) {
        NovaSigns_Tell(it);
        it.level = global.Level;
        it.floor = global.Level.Index;
        it.rooms = {};
        it.doors = {};
        it.met = {};
        it.room = -1;
        it.rested = 0;
    }
    var is_new = !variable_struct_exists(it.rooms, name);
    if (is_new) it.rooms[$ name] = 0;
    if (room != it.room) {
        it.room = room;
        it.since = is_new ? 0 : 1000;
        it.places = NovaListen_Look();
        it.foes = foes;
        it.finds = false;
    }
    it.since++;
    var finds = oLink.State == LinkState.HoldingItem || oLink.State == LinkState.TreasureOpening;
    if (it.stops > 0 && (it.since == 45 || (it.foes && !foes) || (it.finds && !finds)) && !foes) it.rest = it.stops;
    it.foes = foes;
    it.finds = finds;
    if (foes || oLink.InDoorPassage != 0) it.rest = 0;
    // How often he is so close to it, and what comes closest when he stands still
    static reaches = [1, 1.5, 2, 3];
    var goes = !foes && it.rest <= 0 && (oLink.State == LinkState.Walking || oLink.State == LinkState.Standing);
    if (goes) it.rooms[$ name]++;
    if (goes || it.rest > 0) with (oDoor) if (RoomIndex == room && NovaDraught_Of(id) == NovaComes.Air) {
        var own = string(real(id));
        if (!variable_struct_exists(it.doors, own))
            it.doors[$ own] = {room: room, kind: Status == DoorStatus.Curtain ? "vines" : ["crack", "blank", "illusion"][SecretType], near: [0, 0, 0, 0], rests: 99, seen: 0};
        if (FloorLevel != oLink.FloorLevel) continue;
        var found = it.doors[$ own], far = NovaDraught_Far(id);
        if (!goes) found.rests = min(found.rests, far);
        else for (var i = 0; i < 4; i++) if (far <= reaches[i]) found.near[i]++;
    }
    with (oNovaDraught) if (Comes == NovaComes.Air && Age >= 30 && variable_struct_exists(it.doors, string(real(Door)))) it.doors[$ string(real(Door))].seen++;
    with (oNovaDraught) if (Age >= 30 && Comes != NovaComes.Air) {
        var inside = NovaDraught_Room(Door.ConnectedRoomIndex), ways = NovaSigns_Goes(), door = real(Door);
        NovaSigns_Meet(it, Comes == NovaComes.Breath ? "breath" : "gap", door);
        if (Comes == NovaComes.Gap && Shine > 0) NovaSigns_Meet(it, "light", door);
        if (Comes == NovaComes.Gap && Shine > 0 && inside.gold) NovaSigns_Meet(it, "gold", door);
        if (Comes == NovaComes.Gap && Age >= 60 && array_length(inside.who) > 0) NovaSigns_Meet(it, "somebody", door);
        if (Comes == NovaComes.Gap && Age >= 60) for (var i = 0; i < array_length(inside.who); i++) if (i == 0 || Age > 720) NovaSigns_Meet(it, ways[inside.who[i]], door);
    }
    // What he hears: all of it when he stands, a little of it when he walks
    var is_still = oLink.x == it.x && oLink.y == it.y;
    it.x = oLink.x;
    it.y = oLink.y;
    if (!foes) for (var i = 0; i < array_length(it.places); i++) with (oLink) {
        if (NovaListen_Ask(it.places[i]) * (is_still ? 1 : (State == LinkState.Walking && point_distance(0, 0, vx, vy) < 1.8 ? 0.3 : 0)) >= 0.25)
            NovaSigns_Meet(it, ["", "fountain", "pond", "fall", "party"][it.places[i].kind], room);
    }
    if (it.rest <= 0) return false;
    it.rest--;
    it.rested++;
    return true;
}

// While this is counted he does not know of a wall that is none before he has felt the air there
function NovaSigns_IsUnknown(door) {
    if (!variable_global_exists("NovaSigns") || door.Status != DoorStatus.Secret_Open || door.SecretType != SecretDoor.Illusion) return false;
    var own = string(real(door)), doors = global.NovaSigns.doors;
    return !variable_struct_exists(doors, own) || doors[$ own].seen < 30;
}

function NovaSigns_Meet(it, what, where) {
    var name = what + ":" + string(where);
    it.met[$ name] = (variable_struct_exists(it.met, name) ? it.met[$ name] : 0) + 1;
}

function NovaSigns_Tell(it) {
    if (it.level != -1) show_debug_message("MET " + json_stringify({floor: it.floor, rooms: it.rooms, doors: it.doors, met: it.met, rested: it.rested}));
}
