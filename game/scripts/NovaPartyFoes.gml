// Two are stronger than one. So a room in which both of them are has one or two enemies more, of a kind that is there already. No enemy is any tougher than
// for one alone. Whom an enemy goes for says the engine (engine/world/party.h): the nearest, or whoever has struck it three times in a row.

#macro NovaPartyGuestsFar 80  // pixels: so far from both of them they come
#macro NovaPartyGuestsWait 30 // steps after the second one has come in

// In each step, in the moment of the first one. `NovaGuests` of a room: how many it has had
function NovaPartyFoes_Step() {
    var party = global.NovaParty, room_index = global.CurrentRoomIndex;
    if (!NovaParty_IsOn() || room_index < 0 || !NovaPartyFoes_AreBothIn(room_index)) {
        party.calm = 0;
        return;
    }
    if (++party.calm < NovaPartyGuestsWait) return;
    var place = global.Level.Rooms[room_index], had = place[$ "NovaGuests"] ?? 0, wanted = place.GridW * place.GridH > 1 || global.Level.Index > 6 ? 2 : 1;
    if (had >= wanted) return;
    place.NovaGuests = wanted; // also if there is nobody of whom one more could come
    var kinds = NovaPartyFoes_Kinds(room_index);
    if (array_length(kinds) == 0) return;
    repeat (wanted - had) NovaPartyFoes_Come(room_index, place, kinds[irandom(array_length(kinds) - 1)]);
}

function NovaPartyFoes_AreBothIn(room_index) {
    var before = beyond_party_now(), both = true;
    for (var i = 0; i < beyond_party_size(); i++) {
        beyond_party_turn(i);
        if (global.CurrentRoomIndex != room_index || oCamera.RoomTransition != NONE || oLink.InDoor || global.Paused) both = false;
    }
    beyond_party_turn(before);
    return both;
}

// Of whom there may be one more: whoever walks or flies there and can be beaten. Some kinds come alone, and some only live in water
function NovaPartyFoes_Kinds(room_index) {
    var kinds = [], alone = [oEnemy_Chicken, oEnemy_Soldier_Mace, oEnemy_Poe, oEnemy_Hover, oEnemy_Kyameron_Moving, oEnemy_Kyune];
    with (oEnemy) if (RoomIndex == room_index && Enemy_GoodForSpecialAttack(object_index) && !Enemy_IsBoss(object_index) && !array_contains(alone, object_index)) array_push(kinds, object_index);
    return kinds;
}

// Out of a small cloud, in one of the places where this room has its enemies
function NovaPartyFoes_Come(room_index, place, kind) {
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
            with (foe) instance_create_layer(ObjCenterX(), ObjCenterY(), "ObjsHigher_" + name, oPoof);
            return;
        }
        instance_destroy(foe);
    }
}

function NovaPartyFoes_IsFar(px, py) {
    var heroes = global.NovaParty.heroes;
    for (var i = 0; i < array_length(heroes); i++) if (point_distance(px, py, heroes[i].x, heroes[i].y) < NovaPartyGuestsFar) return false;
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
    if (!NovaParty_IsOn()) return;
    NovaStruckBy = beyond_party_now();
    if (Hit_Allowed) beyond_party_struck(id);
}

// How strong that was is a question of his sword, not of who stands next to it. Gives whose moment it was
function NovaPartyFoes_TurnToStriker() {
    if (!NovaParty_IsOn() || !variable_instance_exists(id, "NovaStruckBy")) return beyond_party_now();
    return beyond_party_turn(NovaStruckBy);
}
