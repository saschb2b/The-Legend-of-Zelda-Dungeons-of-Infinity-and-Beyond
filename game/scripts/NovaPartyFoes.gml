// Two are stronger than one. So a room in which several of them are has one or two enemies more for each beyond the first, of a kind that is there already. No enemy is any
// tougher than for one alone. Whom an enemy goes for says the engine (engine/world/party.h): the nearest, or whoever has struck it three times in a row.

#macro NovaPartyGuestsFar 80  // pixels: so far from each of them they come
#macro NovaPartyGuestsReach 40 // so far he goes on his own from the one side of a doorway to the other
#macro NovaPartyGuestsWait 30 // steps after the last one has come in
#macro NovaPartyGuestsMost 6  // of them in a room for three and for four,
#macro NovaPartyFoesMost 12   // and only as long as it has no more enemies than that

// In each step, in the moment of the first one. Each room in which several of them are has the first of these. `NovaGuests` of a room: how many it has had
function NovaPartyFoes_Step() {
    var party = global.NovaParty, before = beyond_party_now(), rooms = [];
    if (!NovaParty_IsOn()) {
        party.calm[0] = 0;
        return;
    }
    for (var i = 0; i >= 0; i = beyond_party_next(i)) {
        beyond_party_turn(i);
        if (array_contains(rooms, global.CurrentRoomIndex)) continue;
        array_push(rooms, global.CurrentRoomIndex);
        NovaPartyFoes_StepIn(i, global.CurrentRoomIndex);
    }
    beyond_party_turn(before);
}

function NovaPartyFoes_StepIn(who, room_index) {
    var party = global.NovaParty, count = room_index < 0 ? 0 : NovaPartyFoes_CountIn(room_index);
    if (count < 2) {
        party.calm[who] = 0;
        return;
    }
    if (++party.calm[who] < NovaPartyGuestsWait) return;
    var place = global.Level.Rooms[room_index], had = place[$ "NovaGuests"] ?? 0, foes = 0;
    if (count > 2) with (oEnemy) if (RoomIndex == room_index) foes++;
    var wanted = NovaPartyFoes_Wanted(count, place.GridW * place.GridH > 1 || global.Level.Index > 6, had, foes);
    if (had >= wanted) return;
    place.NovaGuests = wanted; // also if there is nobody of whom one more could come
    var kinds = NovaPartyFoes_Kinds(room_index);
    if (array_length(kinds) == 0) return;
    repeat (wanted - had) NovaPartyFoes_Come(room_index, place, kinds[irandom(array_length(kinds) - 1)]);
}

// How many guests a room has had once so many heroes have come in: one for each beyond the first, or two where there is much room or far down. For three and four only as many as its
// enemies leave room for, those guests among them that it `had` already
function NovaPartyFoes_Wanted(count, is_large, had, foes) {
    var each = is_large ? 2 : 1;
    return count < 3 ? each : clamp(min(each * (count - 1), NovaPartyGuestsMost), each, max(each, had + NovaPartyFoesMost - foes));
}

// How many of them are there, if nobody of these is still in the door or has a page open. Otherwise 0
function NovaPartyFoes_CountIn(room_index) {
    var before = beyond_party_now(), count = 0, rest = true;
    for (var i = 0; i >= 0; i = beyond_party_next(i)) {
        beyond_party_turn(i);
        if (global.CurrentRoomIndex != room_index) continue;
        count++;
        if (oCamera.RoomTransition != NONE || oLink.InDoor || global.Paused) rest = false;
    }
    beyond_party_turn(before);
    return rest ? count : 0;
}

// Of whom there may be one more: whoever walks or flies there and can be beaten. Some kinds come alone, and some only live in water
function NovaPartyFoes_Kinds(room_index) {
    var kinds = [], alone = [oEnemy_Chicken, oEnemy_Soldier_Mace, oEnemy_Poe, oEnemy_Hover, oEnemy_Kyameron_Moving, oEnemy_Kyune];
    with (oEnemy) if (RoomIndex == room_index && Enemy_GoodForSpecialAttack(object_index) && !Enemy_IsBoss(object_index) && !array_contains(alone, object_index)) array_push(kinds, object_index);
    return kinds;
}

// Out of a small cloud, in one of the places where this room has its enemies
function NovaPartyFoes_Come(room_index, place, kind, cloud = true) {
    if (!is_struct(place.Template)) return;
    var areas = place.Template[$ "Sections"][place.Section_ID][$ "Enemies"], count = array_length(areas);
    if (count == 0) return;
    repeat (60) {
        var area = areas[irandom(count - 1)], px = place.x + area.x + irandom(area.width), py = place.y + area.y + irandom(area.height);
        var level = GetFloorLevelID(place.x + area.x, place.y + area.y), name = GetFloorLevelString(level); // one for all in it, as for those who live here
        if (GetFloorLevelID(px, py) != level || NovaParty_IsPit(px, py, level) || !NovaPartyFoes_IsFar(px, py)) continue;
        var foe = instance_create_layer(px, py, "Objs_" + name, kind, {FloorLevel: kind == oEnemy_Keese || kind == oEnemy_Zirro ? UPPERLOWER : level, ItemHolding: -1, SectionID: place.Section_ID, RoomIndex: room_index}), fits = true;
        with (foe) {
            if (ObjCollision(x, y, oWall, FloorLevel) != noone || distance_to_object(oWall) < 8 || distance_to_object(oDoor) < 32) fits = false;
            NovaGuest = true; // it is gone when nobody is there any more (Enemy_Reset)
        }
        if (fits) {
            if (cloud) with (foe) instance_create_layer(ObjCenterX(), ObjCenterY(), "ObjsHigher_" + name, oPoof);
            return;
        }
        instance_destroy(foe);
    }
}

function NovaPartyFoes_IsFar(px, py) {
    if (!NovaParty_IsOn()) { // in an open dungeon, where nobody is in the list. In a doorway: far from where he will stand
        var reach = oCamera.RoomTransition == NONE ? 0 : NovaPartyGuestsReach;
        return point_distance(px, py, oLink.x + oLink.AutoMoveDirX * reach, oLink.y + oLink.AutoMoveDirY * reach) >= NovaPartyGuestsFar;
    }
    var heroes = global.NovaParty.heroes;
    for (var i = 0; i < NovaPartyMost; i++) if (heroes[i] != noone && point_distance(px, py, heroes[i].x, heroes[i].y) < NovaPartyGuestsFar) return false;
    return true;
}

// Of an enemy, before its room is as it was: a guest leaves, and may come again. True if it is one
function NovaPartyFoes_Leaves() {
    if (!NovaParty_IsOn() || !variable_instance_exists(id, "NovaGuest")) return false;
    var place = global.Level.Rooms[RoomIndex];
    place.NovaGuests = max((place[$ "NovaGuests"] ?? 0) - 1, 0);
    instance_destroy();
    return true;
}

// ---- Who strikes whom. Functions of an enemy

// In the moment of whoever has struck it. A sword touches it in several steps, but only one of them counts
function NovaPartyFoes_IsStruck() {
    if (global.NovaOpenGame != undefined && Hit_Allowed) NovaOpen_Hit();
    if (!NovaParty_IsOn()) return;
    NovaStruckBy = beyond_party_now();
    if (Hit_Allowed) beyond_party_struck(id);
}

// How strong that was is a question of his sword, not of who stands next to it. Gives whose moment it was
function NovaPartyFoes_TurnToStriker() {
    if (!NovaParty_IsOn() || !variable_instance_exists(id, "NovaStruckBy")) return beyond_party_now();
    return beyond_party_turn(NovaStruckBy);
}
