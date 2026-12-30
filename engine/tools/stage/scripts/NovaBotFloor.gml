// How he goes through a floor by himself ("play"): what he has seen of it, and what he does next.
//
// He knows what somebody knows who has been there: to which doors and things he can walk from where he stands, and what lies behind a door once he has
// gone through it. Only two things he knows from the start, so that he need not lift every pot: under which one a key lies, and under which a switch.
//
// A spot is a door or a thing. From everywhere he goes to the nearest one with which he has not done yet, over all rooms that he knows, and the stairs come
// last. The blocks in the way change with the colour of the crystals, so what belongs together is kept once for each colour.

function NovaBot_NewMap() {
    return {level: NovaBot_Level(), plan: global.Level.DungeonTemplate_Index, all: global.Level.RoomCount, begins: global.NovaBot.frame, spots: {}, near: [{}, {}], beside: {}, driven: {}, done: {}, fails: {}, cannot: {}, rooms: {}, count: 0, fought: {}, looked: {}, fled: {}, brave: {}, behind: {}, beyond: {}, over: [{}, {}], overhere: [], sides: [{}, {}], spiky: false, spikes: false, lifts: false, must: false, foes: {}, hunts: false, wants: "", aimed: "", turns: {}, room: -1, last: "", did: undefined, here: [], aim: "", again: 0, anew: 0, lost: global.NovaBot.lost};
}

// Where he stands before a door, on this side of what may close it. A chest may stand there: then he goes along the wall, where there is just room for him
function NovaBot_DoorFront(door) {
    var at = NovaBot_DoorPlace(door), way = NovaBot_WayOf(door.Location), right = (way == LEFT) - (way == RIGHT), below = (way == UP) - (way == DOWN);
    var list = ds_list_create(), free = false, back;
    for (back = 14; back > 0 && !free; back--) with (oLink) free = NovaBot_IsFreePlace(global.CurrentRoomX + at[0] + right * back, global.CurrentRoomY + at[1] + below * back, door.FloorLevel, list);
    back = free ? back + 1 : 14;
    ds_list_destroy(list);
    return [at[0] + right * back, at[1] + below * back, door.FloorLevel];
}

// He sees a thing on a table from in front of the table, sixteen to thirty pixels below it
function NovaBot_ShopPlaces(thing) {
    var places = [], list = ds_list_create(), mx = (thing.bbox_left + thing.bbox_right + 1) / 2;
    for (var py = thing.bbox_bottom + 17; py <= thing.bbox_bottom + 29 && array_length(places) == 0; py++) {
        var free = false;
        with (oLink) free = NovaBot_IsFreePlace(mx, py, FloorLevel, list);
        if (free) array_push(places, [mx - global.CurrentRoomX, py - global.CurrentRoomY, oLink.FloorLevel]);
    }
    ds_list_destroy(list);
    return places;
}
// The places from which he can do something with a spot
function NovaBot_SpotPlaces(spot) {
    if (spot.kind == "door" || spot.kind == "edge") return [[spot.x, spot.y, spot.floor]];
    if (!instance_exists(spot.id)) return [];
    var thing = spot.id, places = [];
    if (spot.kind == "shop") return NovaBot_ShopPlaces(thing);
    if (spot.kind == "warp" || spot.kind == "switch") return [[thing.x + 8 - global.CurrentRoomX, thing.y + 10 - global.CurrentRoomY, thing.FloorLevel]];
    var sides = spot.kind == "chest" || spot.kind == "house" ? ["below"] : ["below", "left", "right", "above"];
    // Right beside it, or a railing stands between them
    var close = [], list = ds_list_create();
    for (var i = 0; i < array_length(sides); i++) for (var floor_of = thing.FloorLevel == UPPER ? UPPER : LOWER; floor_of <= (thing.FloorLevel == LOWER ? LOWER : UPPER); floor_of++) {
        var at = NovaBot_BesidePlace(thing, sides[i]), free = false, across = sides[i] == "below" || sides[i] == "above";
        at[0] = floor(at[0]);
        at[1] = floor(at[1]);
        array_push(places, [at[0], at[1], floor_of]);
        var more = sides[i] == "below" || sides[i] == "right" ? 1 : -1;
        with (oLink) for (var shift = -4; shift <= 4 && !free; shift++) for (var off = 0; off < 3 && !free; off++)
            free = NovaBot_IsFreePlace(global.CurrentRoomX + at[0] + (across ? shift : off * more), global.CurrentRoomY + at[1] + (across ? off * more : shift), floor_of, list);
        if (free) array_push(close, [at[0], at[1], floor_of]);
    }
    ds_list_destroy(list);
    return array_length(close) > 0 ? close : places;
}
function NovaBot_SpotReached(bot, spot) {
    var places = NovaBot_SpotPlaces(spot);
    for (var i = 0; i < array_length(places); i++) if (NovaBot_Reached(bot, places[i][0], places[i][1], places[i][2])) return true;
    return false;
}

function NovaBot_AddSpot(list, kind, thing, px, py, name = undefined) {
    name ??= string(real(thing));
    var spot = {name: name, id: thing, kind: kind, room: global.CurrentRoomIndex, x: px, y: py, floor: thing == noone ? LOWER : thing.FloorLevel, status: -1, to: -1, where: kind, way: NONE, plain: false, price: 0, item: undefined};
    array_push(list, spot);
    global.NovaBot.map.spots[$ name] = spot;
    return spot;
}
function NovaBot_IsHere(thing) { return Dungeon_GetRoomIndex(thing.x, thing.y) == global.CurrentRoomIndex; }

function NovaBot_HasFoes() {
    with (oEnemy) if (NovaBot_IsFoe(id) && Dungeon_GetRoomIndex(x, y) == global.CurrentRoomIndex) return true;
    return false;
}
// He is not always there to be hurt, and there is no way out
function NovaBot_HasAgahnim() { return instance_exists(oBoss_Aghanim) && NovaBot_IsHere(instance_find(oBoss_Aghanim, 0)); }
// Whether so many hearts are missing. Then he looks into every pot
function NovaBot_IsWounded(hearts) { return LinkHealth <= global.Inventory.ItemData[ItemClass.HeartPiece].Amount - hearts; }

// What he buys when he has the money for it
function NovaBot_Wants(spot) {
    var data = global.Inventory.ItemData, kind = spot.item[0], index = spot.item[1];
    if (data[ItemClass.Rupee].Amount < spot.price) return false;
    switch (kind) {
        case ItemClass.Tunic: case ItemClass.Shield: case ItemClass.Sword: return index > data[kind].Index;
        case ItemClass.HeartPiece: return true;
        case ItemClass.Potion: if (index != Potion.Health && index != Potion.HealthMagic && index != Potion.Milk) return false;
        case ItemClass.Food: case ItemClass.Pop:
            if (global.Level.Index == DungeonLevel.Village && data[ItemClass.Tunic].Index < 1 && data[ItemClass.Rupee].Amount < spot.price + 170) return false;  // first the tunic, the sword and the shield
            return NovaBot_Meals() < 5 && Inventory_FindAvailableSlot(kind, index)[1] >= 0;
    }
    return false;
}
function NovaBot_Meals() {
    var bags = global.Inventory.Bags, meals = 0;
    for (var bag = 0; bag < array_length(bags); bag++) for (var slot = 0; slot < bags[bag].SlotCount; slot++) {
        var item = bags[bag].Slots[slot];
        if (item.ItemClass == ItemClass.Food || item.ItemClass == ItemClass.Pop || (item.ItemClass == ItemClass.Potion && (item.ItemIndex == Potion.Health || item.ItemIndex == Potion.HealthMagic || item.ItemIndex == Potion.Milk))) meals += max(1, item.Amount);
    }
    return meals;
}
// Whether the doors of his room stay closed as long as somebody is left
function NovaBot_IsTrapped() {
    var trap = noone, boss = false;
    with (oEnemy) if (Enemy_IsBoss(object_index) && NovaBot_IsHere(id)) boss = true;
    if (boss || NovaBot_HasWorms() || NovaBot_HasAgahnim()) return true;
    with (oEnemyTrap) if (point_in_rectangle(oLink.x, oLink.y, x - 16, y - 16, X2 + 16, Y2 + 16)) trap = id;
    if (trap == noone) return false;
    var left = false;
    with (oEnemy) if (point_in_rectangle(x, y, trap.x, trap.y, trap.X2, trap.Y2) && Enemy_GoodForSpecialAttack(object_index)) left = true;
    return left;
}

// Whether his room has no walls, so that he walks from it into the next one anywhere (the village)
function NovaBot_IsOpen() {
    var place = global.Level.Rooms[max(global.CurrentRoomIndex, 0)];
    return place.TemplateClass == RoomTemplateClass.Village && place.TemplateSubClass == RoomTemplateClass_Village.Main;
}
// The sides of such a room: a spot for every stretch where he can walk out of it
function NovaBot_Edges(list) {
    var index = global.CurrentRoomIndex, place = global.Level.Rooms[index], left = global.CurrentRoomX, top = global.CurrentRoomY, ways = [UP, DOWN, LEFT, RIGHT], names = ["upper", "lower", "left", "right"], found = ds_list_create();
    for (var side = 0; side < 4; side++) {
        var across = side < 2, long = (across ? place.width : place.height) div NovaBot_Cell, begins = -1, was = -1;
        for (var i = 0; i <= long; i++) {
            var px = across ? i * NovaBot_Cell : (side == 2 ? 20 : place.width - 20), py = across ? (side == 0 ? 34 : place.height - 34) : i * NovaBot_Cell + NovaBot_Down, to = -1;
            if (i < long) {
                var gx = floor((left + px) / 256) + (side == 3) - (side == 2), gy = floor((top + py) / 256) + (side == 1) - (side == 0);
                if (gx >= 0 && gy >= 0 && gy < array_length(global.Level.Map_RoomIndex) && gx < array_length(global.Level.Map_RoomIndex[gy])) to = global.Level.Map_RoomIndex[gy][gx];
                var free = false;
                if (to >= 0 && to != index) with (oLink) free = !place_meeting(left + px, top + py, oDoor) && NovaBot_IsFreePlace(left + px, top + py, LOWER, found);
                if (!free) to = -1;
            }
            if (to == was) continue;
            if (was >= 0 && i - begins >= 4) {
                var at = (begins + i) div 2 * NovaBot_Cell, spot = NovaBot_AddSpot(list, "edge", noone, across ? at : px, across ? py : at + NovaBot_Down, "edge " + string(index) + " " + names[side] + " " + string(begins));
                spot.to = was;
                spot.way = ways[side];
                spot.where = names[side] + " side to " + string(was);
            }
            begins = i;
            was = to;
        }
    }
    ds_list_destroy(found);
}

// Everything in his room that he can go through or do something with, as it is now
function NovaBot_Spots() {
    var list = [], left = global.CurrentRoomX, top = global.CurrentRoomY, shut = false, index = global.CurrentRoomIndex;
    var house = TemplateCheck(index, RoomTemplateClass.Village, RoomTemplateClass_Village.House) || TemplateCheck(index, RoomTemplateClass.Mines, RoomTemplateClass_Mines.House);
    with (oDoor) {
        if (RoomIndex != global.CurrentRoomIndex || Position < 0 || Status == DoorStatus.Unused || Status == DoorStatus.Secret_Closed || NovaSigns_IsUnknown(id)) continue;
        var stands = Open ? (Exit ? DoorStatus.Exit : DoorStatus.Open) : (Unlock ? DoorStatus.Open : Status);  // one that is just opening is open. He may never look at it again
        // In the doorway, where he stands when he comes in, for blocks may stand right before it. Before one that is closed there is a wall
        var opens = stands != DoorStatus.Closed && stands != DoorStatus.Locked && stands != DoorStatus.ClosedHalf && stands != DoorStatus.LockedHalf && stands != DoorStatus.Entrance && stands != DoorStatus.Curtain;
        var at = opens ? NovaBot_DoorPlace(id) : NovaBot_DoorFront(id), spot = NovaBot_AddSpot(list, "door", id, at[0], at[1]);
        spot.status = stands;
        spot.to = house ? -1 : ConnectedRoomIndex;  // out of a house. What its door calls the next room lies somewhere else
        spot.where = string_lower(Location) + " door" + (house ? " of the house" : " to " + string(ConnectedRoomIndex));
        if (Status == DoorStatus.Closed) shut = true;
    }
    with (oCrystalSwitch) if (visible && NovaBot_IsHere(id)) NovaBot_AddSpot(list, "crystal", id, x - left, y - top);
    with (oWarp) if (visible && NovaBot_IsHere(id)) NovaBot_AddSpot(list, "warp", id, x + 8 - left, y + 10 - top);
    with (oItem_Treasure) if (visible && !ShopItem && sprite_index != sItem_TreasureBlock && image_index == 0 && NovaBot_IsHere(id)) NovaBot_AddSpot(list, "chest", id, x - left, y - top);
    with (oTreasureLarge) if (visible && image_index == 0 && NovaBot_IsHere(id)) NovaBot_AddSpot(list, "chest", id, x - left, y - top);
    if (global.Inventory.ItemData[ItemClass.Lamp].Index != -1) with (oTorch) if (IsSwitch && !Lit && !Lighting && NovaBot_IsHere(id)) NovaBot_AddSpot(list, "torch", id, x - left, y - top);  // of two only one has it
    var covers = [];
    with (oFloorSwitch) if (!ActivatedDone && NovaBot_IsHere(id)) {
        var over = noone;
        with (oPot) if (point_distance(x - 8, y - 12, other.x, other.y) < 6) over = id;
        if (over == noone) NovaBot_AddSpot(list, "switch", id, x + 8 - left, y + 10 - top);
        else {
            NovaBot_AddSpot(list, "pot", over, over.x - left, over.y - top);
            array_push(covers, over);
        }
    }
    with (oPushBlock) if (!Moved && !Move_Start && NovaBot_IsHere(id)) NovaBot_AddSpot(list, "block", id, x - left, y - top);
    with (oPot) if (NovaBot_IsHere(id) && !array_contains(covers, id)) {
        var spot = NovaBot_AddSpot(list, "pot", id, x - left, y - top);
        spot.plain = ContentsObj != ItemClass.Key;
    }
    with (oItem) if (ShopItem && NovaBot_IsHere(id)) {
        var spot = NovaBot_AddSpot(list, "shop", id, x - left, y - top);
        spot.price = Price;
        spot.item = [Class, Index];
    }
    with (oKeyBlock) if (!Unlocked && NovaBot_IsHere(id)) NovaBot_AddSpot(list, "lock", id, x - left, y - top);
    with (oHouseDoor) if (NovaBot_IsHere(id)) {
        var spot = NovaBot_AddSpot(list, "house", id, x - left, y - top);
        spot.to = House_RoomIndex;
        spot.where = "house " + string(House_RoomIndex);
    }
    if (NovaBot_IsOpen()) NovaBot_Edges(list);
    return list;
}

// The coloured blocks as they would stand if this colour were down. Answers whether there are any
function NovaBot_SetBlocks(colour) {
    var any = false;
    with (oSwitchBlock) if (NovaBot_IsHere(id)) {
        any = true;
        var parts = [Segment_L_Wall, Segment_R_Wall, Segment_T_Wall, Segment_B_Wall];
        for (var i = 0; i < 4; i++) if (parts[i] != noone) parts[i].BlockLink = Color != colour;
    }
    return any;
}

function NovaBot_HasSpikes() {
    var place = global.Level.Rooms[max(global.CurrentRoomIndex, 0)];
    if (global.Level.Index == DungeonLevel.Start) return false;
    for (var py = 8; py < place.height; py += 16) for (var px = 8; px < place.width; px += 16) if (OnSpikeTile(global.TMID_Floor_Lower, place.x + px, place.y + py) || OnSpikeTile(global.TMID_Floor_Upper, place.x + px, place.y + py)) return true;
    return false;
}
// What belongs together with a spot. When he knows nothing else any more, he goes over spikes
function NovaBot_Near(map, colour, name) {
    var over = map.spiky ? map.over[colour][$ name] : undefined;
    return over ?? (map.near[colour][$ name] ?? []);
}
// What he gets to from each side of a crystal, as the blocks stand now: rows of [side, in one colour, in the other]
function NovaBot_Sides(bot, list, spot, over, now, turn) {
    var names = ["below", "left", "right", "above"], kept = bot.map.sides[over], rows = turn == 0 ? [] : kept[$ spot.name], free_of = ds_list_create();
    for (var side = 0; side < 4 && turn == 0; side++) for (var floor_of = spot.floor == UPPER ? UPPER : LOWER; floor_of <= (spot.floor == LOWER ? LOWER : UPPER); floor_of++) {
        var at = NovaBot_BesidePlace(spot.id, names[side]), free = false;
        at[0] = floor(at[0]);
        at[1] = floor(at[1]);
        var more = side == 0 || side == 2 ? 1 : -1, across = side == 0 || side == 3;
        with (oLink) for (var shift = -4; shift <= 4 && !free; shift++) for (var off = 0; off < 3 && !free; off++)
            free = NovaBot_IsFreePlace(global.CurrentRoomX + at[0] + (across ? shift : off * more), global.CurrentRoomY + at[1] + (across ? off * more : shift), floor_of, free_of);
        if (free) array_push(rows, [side, [], [], [at[0], at[1], floor_of]]);
    }
    ds_list_destroy(free_of);
    for (var k = 0; k < array_length(rows); k++) {
        var group = [];
        if (NovaBot_Plan(bot, -1000, -1000, rows[k][3]) || bot.miss <= 100000) for (var j = 0; j < array_length(list); j++) if (NovaBot_SpotReached(bot, list[j])) array_push(group, list[j].name);
        rows[k][1 + now] = group;
    }
    kept[$ spot.name] = rows;
}
// The side of a crystal, for somebody who comes to it in this colour from the place where all of these are
function NovaBot_SideName(name, side, colour, group) { return name + "@" + string(side) + " " + string(colour) + " " + (array_length(group) > 0 ? group[0] : ""); }
// Whether these are the same place: some way out is in both
function NovaBot_Shares(map, one, other, name) {
    var ways = false;
    for (var i = 0; i < array_length(one); i++) {
        var kind = map.spots[$ one[i]].kind;
        if (kind != "door" && kind != "edge" && kind != "house" && kind != "warp") continue;
        ways = true;
        if (array_contains(other, one[i])) return true;
    }
    if (ways) return false;
    for (var i = 0; i < array_length(one); i++) if (one[i] != name && array_contains(other, one[i])) return true;
    return array_length(one) <= 1;
}
// Looks around: which spots of the room belong together, in both colours, and which of them he gets to from where he stands
function NovaBot_Look(bot) {
    var map = bot.map, list = NovaBot_Spots(), colour = global.Level.SwitchBlock_ActiveColor;
    map.looked[$ string(global.CurrentRoomIndex)] = true;
    map.foes[$ string(global.CurrentRoomIndex)] = NovaBot_HasFoes();
    var spikes = NovaBot_HasSpikes();
    map.spikes = map.spikes || spikes;
    for (var over = spikes ? 1 : 0; over >= 0; over--) {
    bot.over_spikes = over == 1 ? bot.frame + 1 : 0;
    for (var turn = 0; turn < 2; turn++) {
        var kept = over == 1 ? map.over : map.near, now = turn == 0 ? 1 - colour : colour, any = NovaBot_SetBlocks(now), near = kept[now];
        if (turn == 1 && !any) {  // no blocks, so it is the same in both
            for (var i = 0; i < array_length(list); i++) {
                near[$ list[i].name] = kept[1 - now][$ list[i].name];
                if (list[i].kind == "crystal") NovaBot_Sides(bot, list, list[i], over, now, turn);
            }
            break;
        }
        // A crystal has to be struck from the right side of it, when the blocks rise beside it
        for (var i = 0; i < array_length(list); i++) if (list[i].kind == "crystal") NovaBot_Sides(bot, list, list[i], over, now, turn);
        // First from every way out. A thing belongs to all from which he gets to one of its sides
        for (var i = 0; i < array_length(list); i++) near[$ list[i].name] = undefined;
        for (var part = 0; part < 2; part++) for (var i = 0; i < array_length(list); i++) {
            var way_out = list[i].kind == "door" || list[i].kind == "edge" || list[i].kind == "house" || list[i].kind == "warp";
            if (way_out != (part == 0) || near[$ list[i].name] != undefined) continue;
            var places = NovaBot_SpotPlaces(list[i]), group = [list[i].name], outs = [i];
            for (var k = 0; k < array_length(places); k++) {
                if (!NovaBot_Plan(bot, -1000, -1000, places[k]) && bot.miss > 100000) continue;
                for (var j = 0; j < array_length(list); j++) if (j != i && !array_contains(group, list[j].name) && NovaBot_SpotReached(bot, list[j])) {
                    array_push(group, list[j].name);
                    if (list[j].kind == "door" || list[j].kind == "edge" || list[j].kind == "house" || list[j].kind == "warp") array_push(outs, j);
                }
            }
            for (var j = 0; j < array_length(outs); j++) if (near[$ list[outs[j]].name] == undefined || outs[j] == i) near[$ list[outs[j]].name] = group;
            if (part == 1) near[$ list[i].name] = group;
            else for (var j = 0; j < array_length(list); j++) if (array_contains(group, list[j].name) && !array_contains(outs, j)) {
                var other = near[$ list[j].name];
                if (other == undefined) near[$ list[j].name] = group;
                else if (other != group) {
                    var both = [];
                    array_copy(both, 0, other, 0, array_length(other));
                    for (var k = 0; k < array_length(group); k++) if (!array_contains(both, group[k])) array_push(both, group[k]);
                    near[$ list[j].name] = both;
                }
            }
        }
    }
    NovaBot_Plan(bot, -1000, -1000);
    var reached = [];
    for (var i = 0; i < array_length(list); i++) if (NovaBot_SpotReached(bot, list[i])) array_push(reached, list[i].name);
    if (over == 1) map.overhere = reached;
    else map.here = reached;
    }
    if (!spikes) map.overhere = map.here;
    with (oSwitchBlock) if (NovaBot_IsHere(id)) SwitchBlock_SetWalls(id);  // One that still moves is not there yet, and on a friend's device nobody has looked.
    bot.goal = [-1, -1];
    bot.path = [];
    bot.leg = 0;
}

function NovaBot_Passes(status) {
    if (status == DoorStatus.Locked) return global.Inventory.ItemData[ItemClass.Key].Amount > 0 || global.Inventory.ItemData[ItemClass.MasterKey].Owns[0];
    return status == DoorStatus.Open || status == DoorStatus.Secret_Open || status == DoorStatus.Curtain;
}

// The name of the spot to which he goes now, because it is the nearest with which he has not done, or because it is on the way there. "" if there is none
function NovaBot_Aim(map, first, spot, colour) {
    map.aimed = spot.name;
    map.aim = spot.name == first ? "" : " for the " + spot.where + " of room " + string(spot.room) + (colour == global.Level.SwitchBlock_ActiveColor ? "" : " in the other colour");
    return first;
}
// He keeps to what he had in mind as long as there is a way to it, or he would turn around in every other room
function NovaBot_Choose(bot, stairs) {
    if (LinkHealth <= global.Inventory.ItemData[ItemClass.HeartPiece].Amount * 0.6) {  // first to all the pots that he has seen
        var pot = NovaBot_Search(bot, false, "pots");
        if (pot != "") return pot;
    }
    var map = bot.map, name = map.wants == "" ? "" : NovaBot_Search(bot, stairs, map.wants);
    if (name == "") name = NovaBot_Search(bot, stairs, "");
    if (name == "" && NovaBot_Asks(map)) return NovaBot_Choose(bot, stairs);
    if (name == "" && !stairs && map.spikes && !map.spiky) {
        NovaBot_Say("goes over spikes from now on, " + NovaBot_Where());
        map.spiky = true;
        return NovaBot_Choose(bot, stairs);
    }
    if (name == "" && !stairs && !map.lifts) {
        NovaBot_Say("lifts every pot from now on, " + NovaBot_Where());
        map.lifts = true;
        return NovaBot_Choose(bot, stairs);
    }
    if (name == "") return "";
    map.wants = map.aimed;
    var turn = string(global.CurrentRoomIndex) + " " + map.aimed, times = (map.turns[$ turn] ?? 0) + 1;
    map.turns[$ turn] = times;
    if (times == 12 && map.spots[$ map.aimed].status != DoorStatus.Exit) {
        NovaBot_Say("goes round in circles for the " + map.spots[$ map.aimed].where + " of room " + string(map.spots[$ map.aimed].room) + ", " + NovaBot_Where());
        map.fails[$ map.aimed] = 3;
        map.wants = "";
        return NovaBot_Choose(bot, stairs);
    }
    return name;
}
function NovaBot_Search(bot, stairs, only) {
    var map = bot.map, wounded = NovaBot_IsWounded(1), open = [], seen = {}, colour = global.Level.SwitchBlock_ActiveColor, left = global.CurrentRoomX, top = global.CurrentRoomY;
    var here = map.spiky ? map.overhere : map.here;
    for (var i = 0; i < array_length(here); i++) {
        var spot = map.spots[$ here[i]];
        array_push(open, [(abs(spot.x + left - oLink.x) + abs(spot.y + top - oLink.y)) / 4, spot.name, colour, spot.name, here, false]);
    }
    var last = "";
    while (array_length(open) > 0) {
        var least = 0;
        for (var i = 1; i < array_length(open); i++) if (open[i][0] < open[least][0]) least = i;
        var at = open[least], name = at[1], spot = map.spots[$ name], now = at[2], first = at[3];
        array_delete(open, least, 1);
        var once = string(now) + name + (at[5] ? " last" : "") + (spot.kind == "crystal" ? " " + string(array_length(at[4])) + at[4][0] : "");
        if (variable_struct_exists(seen, once)) continue;
        seen[$ once] = true;
        var done = variable_struct_exists(map.done, name), fails = map.fails[$ name] ?? 0, goes = [], goes_on = now, wanted = only == "" || only == name || (only == "pots" && spot.kind == "pot");
        if (spot.kind == "door") {
            if (spot.status == DoorStatus.Exit) {
                if (stairs && fails < 4 && wanted) return NovaBot_Aim(map, first, spot, now);
                if (last == "" && fails < 4 && wanted) last = first;
                continue;
            }
            if (!NovaBot_Passes(spot.status) || fails >= 3 || (variable_struct_exists(map.behind, name) && !NovaBot_Passes(DoorStatus.Locked))) continue;
            if (!done) {
                // One that leads to a room that he knows is only interesting when there is nothing else
                if (!stairs && wanted && (at[5] || !variable_struct_exists(map.rooms, string(spot.to)))) return NovaBot_Aim(map, first, spot, now);
                if (!at[5] && !stairs) {
                    array_push(open, [at[0] + 2000, name, now, first, at[4], true]);
                }
                continue;
            }
            if (spot.to >= 0 && !stairs && wanted && (!variable_struct_exists(map.looked, string(spot.to)) || (map.hunts && map.foes[$ string(spot.to)] == true && !variable_struct_exists(map.fought, string(spot.to))))) return NovaBot_Aim(map, first, spot, now);
            goes = [map.beside[$ name]];
        } else if (spot.kind == "warp" || spot.kind == "edge" || spot.kind == "house") {
            if (fails >= 3) continue;
            if (!done) {
                if (!stairs && wanted && (at[5] || spot.kind == "warp" || !variable_struct_exists(map.rooms, string(spot.to)))) return NovaBot_Aim(map, first, spot, now);
                if (!at[5] && !stairs) {
                    array_push(open, [at[0] + 2000, name, now, first, at[4], true]);
                }
                continue;
            }
            goes = [map.beside[$ name]];
            if (goes[0] == undefined && map.beyond[$ name] != undefined) goes = map.beyond[$ name];
        } else if (spot.kind == "crystal") {
            if (fails >= 3) continue;
            var rows = map.sides[map.spiky ? 1 : 0][$ name] ?? (map.sides[0][$ name] ?? []);
            for (var k = 0; k < array_length(rows); k++) {
                if (!NovaBot_Shares(map, rows[k][1 + now], at[4], name) || variable_struct_exists(map.cannot, NovaBot_SideName(name, rows[k][0], now, at[4]))) continue;
                var then_group = rows[k][2 - now], then_first = first == name ? name + "@" + string(rows[k][0]) : first;
                for (var i = 0; i < array_length(then_group); i++) if (then_group[i] != name) array_push(open, [at[0] + 40 + (abs(map.spots[$ then_group[i]].x - spot.x) + abs(map.spots[$ then_group[i]].y - spot.y)) / 4, then_group[i], 1 - now, then_first, then_group, false]);
            }
            continue;
        } else {
            if (spot.kind == "lock") {  // the keys are for the doors first
                if (!NovaBot_Passes(DoorStatus.Locked)) continue;
                if (!done && fails < 2 && !stairs && !at[5]) {
                    array_push(open, [at[0] + 4000, name, now, first, at[4], true]);
                    continue;
                }
            }
            if ((spot.plain && !wounded && !map.lifts) || (spot.kind == "shop" && !NovaBot_Wants(spot))) continue;
            if (!done && fails < 2 && !stairs && wanted) return NovaBot_Aim(map, first, spot, now);
            continue;
        }
        // On the other side: everything that belongs together with the place where he comes out
        for (var k = 0; k < array_length(goes); k++) {
            if (goes[k] == undefined) continue;
            var there = map.spots[$ goes[k]], group = NovaBot_Near(map, now, goes[k]);
            for (var i = 0; i < array_length(group); i++) {
                var other_spot = map.spots[$ group[i]];
                array_push(open, [at[0] + 60 + (abs(other_spot.x - there.x) + abs(other_spot.y - there.y)) / 4, group[i], now, first, group, false]);
            }
        }
    }
    if (last != "") {  // the stairs
        var names = variable_struct_get_names(map.spots);
        map.aim = " for the stairs";
        for (var i = 0; i < array_length(names); i++) if (map.spots[$ names[i]].status == DoorStatus.Exit) map.aimed = names[i];
    }
    return last;
}

// Whether he has done with a thing what one does with it
function NovaBot_IsDone(spot, before) {
    if (spot.kind == "crystal") return global.Level.SwitchBlock_ActiveColor != before;
    if (spot.kind == "warp" || spot.kind == "edge" || spot.kind == "house") return global.CurrentRoomIndex != spot.room;
    if (!instance_exists(spot.id)) return true;
    switch (spot.kind) {
        case "chest": return !spot.id.visible || spot.id.image_index != 0;
        case "torch": return spot.id.Lit || spot.id.Lighting;
        case "switch": return spot.id.ActivatedDone;
        case "block": return spot.id.Moved;
    }
    return false;
}
// The locked door behind which he stands, between two rooms, because he came to it from its open side
function NovaBot_BehindLock() {
    var px = oLink.x - global.CurrentRoomX, py = oLink.y - global.CurrentRoomY, place = global.Level.Rooms[max(global.CurrentRoomIndex, 0)], found = noone;
    with (oDoor) if (RoomIndex == global.CurrentRoomIndex && Position > 0 && Status == DoorStatus.Locked) {
        var across = Location == "Left" || Location == "Right";
        if (abs(across ? py - (y - global.CurrentRoomY + 22) : px - (x - global.CurrentRoomX + 16)) > 12) continue;
        if ((Location == "Left" && px < 44) || (Location == "Right" && px > place.width - 44) || (Location == "Top" && py < 50) || (Location == "Bottom" && py > place.height - 36)) found = id;
    }
    return found;
}
// Opens it with a key, or goes back
function NovaBot_Doorway(bot, door, here) {
    if (global.CurrentRoomIndex != here) return NovaBot_IsFreeToWalk();
    if (!instance_exists(door) || ++bot.waits > 300) return true;
    if (!NovaBot_IsFreeToWalk()) return false;
    var way = NovaBot_WayOf(door.Location), opens = door.Status != DoorStatus.Locked || NovaBot_Passes(DoorStatus.Locked);
    if (door.Status == DoorStatus.Open && ++bot.swing > 30) return true;
    NovaBot_Press(global.NovaBotKeys[opens ? OppositeDir(way) : way]);
    return false;
}
// Over the side of a room without walls, or into a house
function NovaBot_GoOut(bot, spot) {
    if (bot.age - bot.begins > 1500) return true;
    if (bot.phase == 0) {
        if (!NovaBot_IsFreeToWalk()) return false;
        var at = spot.kind == "house" ? NovaBot_BesidePlace(spot.id, "below") : [spot.x, spot.y], there = NovaBot_Walk(bot, at[0], at[1], 1);
        if (there < 0) return true;
        if (there > 0) {
            bot.phase = 1;
            bot.waits = 0;
        }
        return false;
    }
    if (NovaBot_IsFreeToWalk()) NovaBot_Press(["", "up", "down", "left", "right"][spot.kind == "house" ? UP : spot.way]);
    return ++bot.waits > 300;
}
// Goes to it and does it, from one side after the other
function NovaBot_Handle(bot, spot, before) {
    if (oLink.ItemHolding != noone && spot.kind != "door") {  // away with the pot
        if (bot.age mod 12 < 3 && (oLink.State == LinkState.Standing || oLink.State == LinkState.Walking)) NovaBot_Press("A");
        return false;
    }
    if (NovaBot_IsDone(spot, before)) return NovaBot_IsFreeToWalk();
    if (spot.kind == "edge" || spot.kind == "house") return NovaBot_GoOut(bot, spot);
    if (bot.age - bot.begins > 1500) return true;
    if (oLink.State == LinkState.AutoMove) bot.goal = [-1, -1];  // stairs carry him, and from there he looks for the way again
    if (!NovaBot_IsFreeToWalk() && bot.phase < 2) return false;
    if (spot.kind == "warp" || spot.kind == "switch") {
        if (spot.kind == "warp") bot.warps = bot.frame + 1;
        var there = NovaBot_Walk(bot, spot.id.x + 8 - global.CurrentRoomX, spot.id.y + 10 - global.CurrentRoomY, 1);
        if (there == 0) return false;
        bot.goal = [-1, -1];
        bot.tries = 0;
        return ++bot.waits > 120;
    }
    var sides = spot.kind == "chest" || spot.kind == "shop" ? ["below"] : ["below", "left", "right", "above"], keys = spot.kind == "chest" || spot.kind == "shop" ? ["up"] : ["up", "right", "left", "down"];
    if (bot.phase < 2) {
        var there = 0;
        if (spot.kind == "shop") {
            var place = NovaBot_ShopPlaces(spot.id);
            if (array_length(place) == 0) return true;
            if (bot.phase == 0) there = NovaBot_Walk(bot, place[0][0], place[0][1], 1);
            if (there > 0) {
                bot.phase = 1;
                bot.waits = 0;
                there = 0;
            }
            if (bot.phase == 1) {
                if (++bot.waits <= 4) NovaBot_Press("up");
                there = bot.waits > 9 ? 1 : 0;
            }
        } else there = NovaBot_GoBeside(bot, spot.id, sides[bot.side]);
        if (there < 0 && spot.kind == "chest" && bot.frame >= bot.over_spikes && NovaBot_HasSpikes()) {
            bot.over_spikes = bot.frame + 600;  // between it and the spikes there may be just room for his feet, and he keeps two pixels away from them
            bot.goal = [-1, -1];
            bot.tries = 0;
            return false;
        }
        if (there == 0) return false;
        bot.phase = there > 0 ? 2 : 0;
        bot.waits = 0;
        if (there > 0) return false;
        bot.lost_side = bot.one_side;
        if (bot.one_side) bot.map.cannot[$ NovaBot_SideName(spot.name, bot.side, before, bot.map.spiky ? bot.map.overhere : bot.map.here)] = true;
    } else {
        bot.waits++;
        if (spot.kind == "block" || spot.kind == "lock") {
            if (spot.kind == "block" && spot.id.Move_Start) return false;
            NovaBot_Press(keys[bot.side]);
            if (bot.waits < 100) return false;
        } else {
            if (bot.waits <= 3) NovaBot_Press(spot.kind == "crystal" ? "B" : "A");
            if (bot.waits < 40 || !NovaBot_IsFreeToWalk()) return bot.waits > 400;
        }
        bot.phase = 0;
        bot.waits = 0;
    }
    bot.goal = [-1, -1];
    bot.tries = 0;
    return ++bot.side >= array_length(sides) || bot.one_side;
}

// "play STEPS": through this floor and out of it, in so many steps at most, when he has done with everything. "play STEPS quick": as soon as he knows the stairs. "play STEPS late": from
// floor 8 on as soon as he knows them
function NovaBot_Play(bot, limit, quick, runs = false) {
    var map = bot.map;
    if (map == undefined || map.level != NovaBot_Level()) {
        if (map != undefined && bot.age > 0) {
            NovaBot_PlayEnds(bot, "leaves");
            bot.map = undefined;
            return true;
        }
        bot.map = NovaBot_NewMap();
        NovaBot_TellGear(bot);
        bot.inside = undefined;
        bot.bad = {};
        map = bot.map;
    }
    if (oLink.State == LinkState.Dead) {
        if (Inventory_ItemExists(ItemClass.Pendant, Pendant.Revival) && !Curse_Check(CurseEffects.PendantsNoWork)) {
            if (bot.frame - bot.revived > 1000) NovaBot_Say("is brought back by the pendant, " + NovaBot_Where());
            bot.revived = bot.frame;
            return false;
        }
        if (bot.frame - bot.revived < 600) return false;  // it is just being used up
        NovaBot_PlayEnds(bot, "DIES");
        bot.map = undefined;
        bot.queue = [["end"]];
        return true;
    }
    if (bot.meal >= 0) {  // in the middle of something else, for the game stands still while the bag is open
        if (!NovaBot_Eat(bot)) return false;
        bot.begins = bot.meal;
        bot.meal = -1;
        return false;
    }
    if (bot.inside != undefined && LinkHealth <= max(1, global.Inventory.ItemData[ItemClass.HeartPiece].Amount * 0.25) && bot.frame - bot.eaten > 300 && NovaBot_IsFreeToWalk() && NovaBot_Food() != undefined) {
        bot.meal = bot.begins;
        bot.begins = bot.age;
        bot.hold = 0;
        return false;
    }
    if (global.GameBeaten) {
        NovaBot_PlayEnds(bot, "WINS");
        bot.map = undefined;
        bot.queue = [];
        for (var i = 0; i < 7; i++) array_push(bot.queue, ["listen", "2000"], ["do", "state"]);  // the end of the story, and the credits
        array_push(bot.queue, ["end"]);
        return true;
    }
    if (bot.frame - map.begins > limit) {
        NovaBot_PlayEnds(bot, "GIVES UP");
        bot.map = undefined;
        bot.queue = [["end"]];
        return true;
    }
    if (bot.inside != undefined) {
        var part = bot.inside, spot = part[0] == "spot" ? map.spots[$ part[1]] : undefined, over = false;
        if (spot != undefined && bot.heldup > 300) {  // somebody does not let him pass: he fights with him, or walks on whatever it costs
            bot.heldup = 0;
            bot.bad = {};
            if (NovaBot_Foe() == noone || (map.fled[$ "held " + spot.name] ?? 0) > 1) {
                NovaBot_Say("walks on whatever it costs, " + NovaBot_Where());
                bot.brave = bot.frame + 240;
            } else {
                map.fled[$ "held " + spot.name] = (map.fled[$ "held " + spot.name] ?? 0) + 1;
                NovaBot_Say("is held up by " + object_get_name(NovaBot_Foe().object_index) + ", " + NovaBot_Where());
                map.fought = {};
                map.must = true;
                bot.inside = undefined;
                bot.calm = 15;
                return false;
            }
        }
        if (part[0] == "doorway") over = NovaBot_Doorway(bot, part[1], map.room);
        else if (spot == undefined) over = NovaBot_Do(bot, part) || global.CurrentRoomIndex != map.room;
        else if (spot.kind == "door") over = NovaBot_Door(bot, "#" + spot.name) || bot.age - bot.begins > 1500;
        else over = NovaBot_Handle(bot, spot, part[2]) || (spot.kind != "warp" && spot.kind != "edge" && spot.kind != "house" && global.CurrentRoomIndex != map.room);
        if (!over) return false;
        if (part[0] == "fight" && global.CurrentRoomIndex != map.room && (map.fled[$ string(map.room)] ?? 0) < 6) {  // out through a door: he comes back
            map.fled[$ string(map.room)] = (map.fled[$ string(map.room)] ?? 0) + (oLink.State == LinkState.Warping ? 3 : 1);  // somebody threw him onto a warp, and the way back is long
            variable_struct_remove(map.fought, string(map.room));
            NovaBot_Say("has left the fight in room " + string(map.room) + ", " + NovaBot_Where());
        }
        if (spot != undefined) NovaBot_Did(bot, spot, part[2]);
        bot.inside = undefined;
        bot.calm = spot != undefined && (spot.kind == "torch" || spot.kind == "switch" || spot.kind == "block") || spot == undefined && part[0] == "fight" ? -70 : 0;  // until he sees what it opens
        return false;
    }
    if (!NovaBot_IsFreeToWalk()) return false;
    if (oLink.ItemHolding != noone) {
        if (bot.age mod 12 < 3) NovaBot_Press("A");
        return false;
    }
    if (global.CurrentRoomIndex != map.room) {
        if (bot.calm > 0) map.driven[$ string(map.room)] = (map.driven[$ string(map.room)] ?? 0) + 1;  // he only stood there, and has had to go
        map.room = global.CurrentRoomIndex;
        bot.calm = 0;
        if (!variable_struct_exists(map.rooms, string(map.room))) {
            map.rooms[$ string(map.room)] = true;
            map.count++;
            NovaBot_Say("sees " + NovaBot_Where());
        }
    }
    if (++bot.calm < 16) {
        NovaBot_KeepsAway(bot);
        return false;
    }
    var name = "", begins_side = 0;
    if (LinkHealth <= max(1.5, global.Inventory.ItemData[ItemClass.HeartPiece].Amount * 0.4) && bot.frame - bot.eaten > 900 && NovaBot_Food() != undefined) {
        bot.inside = ["eat"];
        bot.begins = bot.age;
        bot.hold = 0;
        return false;
    }
    if (NovaBot_CanRaise(bot)) {
        bot.inside = ["raise"];
        bot.begins = bot.age;
        bot.helped = bot.frame;
        return false;
    }
    if (NovaBot_IsTrapped()) bot.bad = {};  // here he has to beat them all
    var lock = NovaBot_BehindLock();
    if (lock != noone) bot.inside = ["doorway", lock];
    else if ((((!runs || map.hunts) && !variable_struct_exists(map.fought, string(map.room))) || map.must || NovaBot_IsTrapped()) && (NovaBot_Foe() != noone || NovaBot_HasWorms() || NovaBot_HasAgahnim())) {
        map.fought[$ string(map.room)] = true;
        map.must = false;
        bot.inside = ["fight", "3000"];
    } else {
        // Whoever is left here stands on the other level of the room. He would come back for them again and again, and his friend goes on without him
        if (map.hunts && beyond_party_size() > 1) map.fought[$ string(map.room)] = true;
        var loot = NovaBot_Loot();
        if (loot != noone) {
            bot.inside = ["take", object_get_name(loot.object_index)];
            bot.over_spikes = NovaBot_LiesOnSpikes(loot) ? bot.frame + 600 : 0;
        }
        else {
            NovaBot_Look(bot);
            if (quick) name = NovaBot_Choose(bot, true);
            if (name == "") name = NovaBot_Choose(bot, false);
            if (name == "" && !map.hunts) {  // somebody whom he passed may have a key
                map.hunts = true;
                map.fought = {};
                map.fled = {};
                bot.bad = {};
                NovaBot_Say("goes back to fight, " + NovaBot_Where());
                bot.calm = 0;
                return false;
            }
            if (name == "" && map.again++ < (beyond_party_size() > 1 ? 400 : 4)) {  // something may still come or open, or somebody else opens it
                if (map.again mod 20 == 0) {  // then what did not work before may work now
                    map.fails = {};
                    map.turns = {};
                    map.fought = {};
                    if (beyond_party_size() > 1) map.looked = {};  // and his friend may have opened a door
                }
                if (map.again mod 15 == 0) NovaBot_StepsBack();
                bot.calm = -120;
                return false;
            }
            if (name == "" && map.anew < 3) {  // what did not work may work now: another pot stood in the way, somebody before the door, or he was too careful in a fight
                map.anew++;
                map.again = 0;
                map.fails = {};
                map.cannot = {};
                map.fought = {};
                bot.bad = {};
                bot.vain = [];
                NovaBot_Say("tries everything once more, " + NovaBot_Where());
                return false;
            }
            if (name == "") {
                NovaBot_PlayEnds(bot, "KNOWS NO WAY ON");
                NovaBot_TellSpots(bot);
                bot.map = undefined;
                // This adventure has not come to its end, and whole_game.py says so. But the floors below are played all the same
                if (global.SaveLevel || global.Level.Index >= 13) bot.queue = [["end"]];
                else array_insert(bot.queue, 0, ["do", "floor", string(global.Level.Index + 1)], ["wait", "240"], ["wait", "until", "free"]);
                return true;
            }
            map.again = 0;
            var cut = string_pos("@", name);
            bot.one_side = cut > 0;
            if (cut > 0) {
                begins_side = real(string_copy(name, cut + 1, 4));
                name = string_copy(name, 1, cut - 1);
            }
            bot.inside = ["spot", name, global.Level.SwitchBlock_ActiveColor];
            bot.answers = map.spots[$ name].kind == "shop" ? "yes" : "no";
            bot.over_spikes = map.spiky && !array_contains(map.here, name) ? bot.frame + 1500 : 0;
            bot.brave = variable_struct_exists(map.brave, name) ? bot.frame + 600 : 0;
        }
    }
    bot.phase = 0;
    bot.waits = 0;
    bot.target = bot.inside[0] == "take" ? NovaBot_Loot() : noone;
    bot.goal = [-1, -1];
    bot.tries = 0;
    bot.side = begins_side;
    bot.lost_side = false;
    bot.begins = bot.age;
    bot.swing = 0;
    bot.calm = 0;
    bot.heldup = 0;
    map.did = bot.inside;
    NovaBot_Say((name == "" ? string_join_ext(" ", bot.inside) : "goes to " + map.spots[$ name].where + map.aim) + ", " + NovaBot_Where());
    return false;
}

// What has come of it
function NovaBot_Did(bot, spot, before) {
    var map = bot.map, name = spot.name;
    var moves = spot.kind == "door" || spot.kind == "warp" || spot.kind == "edge" || spot.kind == "house", right = moves ? global.CurrentRoomIndex != spot.room : NovaBot_IsDone(spot, before), driven = false;
    var found = noone, least = 100000;
    if (right && NovaBot_Level() == map.level) {
        if (spot.kind == "door" && spot.to >= 0) {
            driven = global.CurrentRoomIndex != spot.to;
            if (!driven) {
                with (oDoor) if (RoomIndex == spot.to && ConnectedRoomIndex == spot.room && Position >= 0 && Status != DoorStatus.Unused) {
                    var away = point_distance(x + 16, y + 16, oLink.x, oLink.y);
                    if (away < least) { least = away; found = id; }
                }
                // Two doors may lead to the same room. If he came back through a known pair, he still has the other door to try.
                if (found != noone) driven = (map.beside[$ string(real(found))] ?? name) != name;
            }
        } else if (spot.kind == "warp") with (oDoor) if (RoomIndex == global.CurrentRoomIndex && ConnectedRoomIndex == spot.room && Position >= 0 && Status != DoorStatus.Unused && point_distance(x + 16, y + 16, oLink.x, oLink.y) < 48) driven = true;
    }
    if (driven) {
        // Out through another door, away from somebody: the next time he walks through, whatever it costs
        var times = (map.fled[$ name] ?? 0) + 1;
        map.fled[$ name] = times;
        NovaBot_Say("was driven out on the way to the " + spot.where + ", " + NovaBot_Where());
        if (times > 1) map.brave[$ name] = true;
        if (times > 5) map.fails[$ name] = 3;
        return;
    }
    if (!right) {
        if (!bot.lost_side) map.fails[$ name] = (map.fails[$ name] ?? 0) + 1;  // or he tries it from another side
        NovaBot_Say((bot.lost_side ? "does not get to that side of the " : "it did not work with the ") + spot.where + ", " + NovaBot_Where());
        return;
    }
    if (spot.kind == "crystal") return;
    if (spot.kind == "door" && spot.status == DoorStatus.Locked) spot.status = DoorStatus.Open;  // it stays open, and he may not see this side again for a long time
    map.done[$ name] = true;
    map.fails[$ name] = 0;
    if (!moves || NovaBot_Level() != map.level || map.beside[$ name] != undefined) return;
    if (spot.kind == "edge") {  // where he stands now
        NovaBot_Look(bot);
        var nearest = "", away = 100000;
        for (var i = 0; i < array_length(map.here); i++) {
            var other_spot = map.spots[$ map.here[i]], far = abs(other_spot.x + global.CurrentRoomX - oLink.x) + abs(other_spot.y + global.CurrentRoomY - oLink.y);
            if (other_spot.kind == "edge" && other_spot.to == spot.room && far < away) { away = far; nearest = map.here[i]; }
        }
        if (nearest == "") return;
        map.beside[$ name] = nearest;
        map.beside[$ nearest] = name;
        map.done[$ nearest] = true;
        return;
    }
    // The other side of the door, or the other warp
    if (spot.kind == "door" && spot.to < 0) {  // out of a house
        with (oHouseDoor) if (NovaBot_IsHere(id) && House_RoomIndex == spot.room) found = id;
    } else if (spot.kind == "house") {
        with (oDoor) if (RoomIndex == global.CurrentRoomIndex && Status != DoorStatus.Unused) found = id;
    }
    if (found == noone) {  // a warp leads one way, also when there is another one where he comes out. But he may come here once more
        NovaBot_Look(bot);
        map.beyond[$ name] = map.here;
        return;
    }
    if (spot.kind == "door" && found.object_index == oDoor && found.Status == DoorStatus.Locked) {  // it is locked on this side, so he got no farther than between the two rooms
        map.behind[$ name] = true;
        variable_struct_remove(map.done, name);
        return;
    }
    var other_name = string(real(found));
    map.beside[$ name] = other_name;
    map.beside[$ other_name] = name;
    map.done[$ other_name] = true;
}

// With what he comes to a floor
function NovaBot_TellGear(bot) {
    var data = global.Inventory.ItemData, bags = global.Inventory.Bags, text = "";
    for (var bag = 0; bag < array_length(bags); bag++) for (var slot = 0; slot < bags[bag].SlotCount; slot++) {
        var item = bags[bag].Slots[slot];
        if (item.ItemClass >= 0) text += " " + string_delete(object_get_name(ObjIndexFromItemClass(item.ItemClass)), 1, 6) + string(item.ItemIndex) + (item.Amount > 1 ? "x" + string(item.Amount) : "");
    }
    show_debug_message("[gear] " + NovaBot_Who() + "step " + string(bot.frame) + " floor " + NovaBot_Level() + ": hearts " + string(LinkHealth) + "/" + string(data[ItemClass.HeartPiece].Amount) + ", attack " + string(oLink.AttackPoints) + ", defence " + string(oLink.DefensePoints)
        + ", magic " + string(data[ItemClass.Magic].Amount) + ", rupees " + string(data[ItemClass.Rupee].Amount) + ", lost so far " + string(bot.lost) + ":" + text);
}
function NovaBot_PlayEnds(bot, how) {
    var map = bot.map;
    show_debug_message("[play] " + NovaBot_Who() + "floor " + map.level + " plan " + string(map.plan) + ": " + how + " after " + string(bot.frame - map.begins) + " steps, rooms " + string(map.count) + " of " + string(map.all)
        + ", lost " + string(bot.lost - map.lost) + ", now at step " + string(bot.frame) + ", " + NovaBot_Where());
}
// What is left on the floor, for whoever wants to know why he does not go on
function NovaBot_TellSpots(bot) {
    // Where a key belongs, and what is left there that holds one
    var awake = {};
    with (all) awake[$ string(real(id))] = true;
    instance_activate_all();  // the other rooms sleep
    for (var index = 0; index < global.Level.RoomCount; index++) {
        var special = global.Level.Rooms[index].SpecialObject, held = "";
        with (oPot) if (ContentsObj == ItemClass.Key && Dungeon_GetRoomIndex(x, y) == index) held += " in a pot at " + string(x - global.Level.Rooms[index].x) + "," + string(y - global.Level.Rooms[index].y);
        with (oItem_Treasure) if (ContentsObj == ItemClass.Key && image_index == 0 && Dungeon_GetRoomIndex(x, y) == index) held += " in a chest at " + string(x - global.Level.Rooms[index].x) + "," + string(y - global.Level.Rooms[index].y) + (visible ? "" : " that is hidden");
        with (oItem_Key) if (Dungeon_GetRoomIndex(x, y) == index) held += " on the floor at " + string(x - global.Level.Rooms[index].x) + "," + string(y - global.Level.Rooms[index].y);
        with (oEnemy) if (ItemHolding == ItemClass.Key && Dungeon_GetRoomIndex(x, y) == index) held += " with " + object_get_name(object_index) + " at " + string(x - global.Level.Rooms[index].x) + "," + string(y - global.Level.Rooms[index].y);
        if (held != "" || special == SpecialDungeonObj.Key || special == SpecialDungeonObj.JailKey) NovaBot_Say("  key: room " + string(index) + (variable_struct_exists(bot.map.rooms, string(index)) ? "" : ", never seen") + (held == "" ? ", nothing left" : held));
    }
    var map = bot.map, names = variable_struct_get_names(map.spots), words = ["open", "closed", "locked", "entrance", "exit", "main entrance", "half closed", "half locked", "hidden", "found", "curtain", "unused"];
    for (var i = 0; i < array_length(names); i++) {
        var spot = map.spots[$ names[i]], done = variable_struct_exists(map.done, names[i]);
        var text = "  " + (done ? "did:  " : "left: ") + names[i] + " room " + string(spot.room) + " " + spot.where + (spot.status >= 0 ? " " + words[spot.status] : "") + " at " + string(round(spot.x)) + "," + string(round(spot.y)) + " fails " + string(map.fails[$ names[i]] ?? 0)
            + (array_contains(map.here, names[i]) ? " reached from here" : "");
        text += " beside " + string(map.beside[$ names[i]]) + " with " + string(map.near[0][$ names[i]]) + " / " + string(map.near[1][$ names[i]]);
        NovaBot_Say(text);
    }
    with (all) if (!variable_struct_exists(awake, string(real(id)))) instance_deactivate_object(id);
}
