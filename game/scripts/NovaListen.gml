// What one hears of the next room through the wall: water, and somebody who has a party. It is so faint that whoever walks past does not hear it, and loudest
// where there is a way to it. The game says nowhere what it is (docs/DIRECTION.md, key discovery).

enum NovaHears {
    None,
    Fountain,  // a fairy's: it runs, and there are notes in it
    Pond,      // Only now and then a drop falls
    Fall,
    Party      // in the sewers
}

// What somebody hears where he is: in which room and level that was, what lies around it, and how loud each of these sounds is
function NovaListen_NewEar() { return {places: [], level: -1, room: -1, wait: 0, wanted: [0, 0, 0, 0]}; }

// For the hero's End Step event. `stands`: for how many steps he has stood still. Those who play together sit before the same television: they hear what any of
// them stands beside
function NovaListen_Step(stands) {
    static sounds = [Sound_NovaWater, Sound_NovaWater_Notes, Sound_NovaWater_Drops, Sound_NovaParty], voices = [-1, -1, -1, -1], loud = [0, 0, 0, 0], silent = [0, 0, 0, 0];
    static ears = [NovaListen_NewEar(), NovaListen_NewEar(), NovaListen_NewEar(), NovaListen_NewEar()];
    var ear = ears[beyond_party_now()], places = ear.places;
    if (ear.room != global.CurrentRoomIndex || ear.level != global.Level) {
        ear.room = global.CurrentRoomIndex;
        ear.level = global.Level;
        places = NovaListen_Look();
        ear.places = places;
        ear.wait = 0;
    }
    if (--ear.wait > 0) return;
    ear.wait = 10;
    // His own steps are louder than it
    var calm = stands >= 10 ? 1 : (State == LinkState.Walking && point_distance(0, 0, vx, vy) < 1.8 ? 0.3 : 0);
    if (oCamera.RoomTransition != NONE || InDoorPassage != 0 || NovaKnock_IsFight()) calm = 0;
    var wanted = [0, 0, 0, 0];
    if (calm > 0) for (var i = 0; i < array_length(places); i++) {
        var much = calm * NovaListen_Ask(places[i]) * NovaListen_Over();
        var kind = places[i].kind, channel = kind == NovaHears.Pond ? 2 : (kind == NovaHears.Party ? 3 : 0);
        wanted[channel] = max(wanted[channel], much);
        if (kind == NovaHears.Fountain) wanted[1] = max(wanted[1], much);
    }
    ear.wanted = wanted;
    if (NovaParty_IsOn()) wanted = NovaListen_Together(ears);
    for (var i = 0; i < array_length(sounds); i++) {
        silent[i] = wanted[i] > 0 || loud[i] > 0 ? 0 : silent[i] + 1;
        var is_on = voices[i] >= 0 && audio_is_playing(voices[i]);
        if (is_on && silent[i] > 6) {
            audio_stop_sound(voices[i]);
            is_on = false;
        }
        if (!is_on) {
            loud[i] = 0;
            voices[i] = -1;
            if (wanted[i] <= 0) continue;
            voices[i] = audio_play_sound(sounds[i], 1, true, 0, 0, i == 1 && NovaListen_IsFull() ? 0.9439 : 1);  // The notes are half a tone lower, as it is
        }
        if (abs(wanted[i] - loud[i]) < 0.02 && (wanted[i] > 0) == (loud[i] > 0)) continue;
        audio_sound_gain(voices[i], wanted[i], wanted[i] > loud[i] ? 1100 : 500);
        loud[i] = wanted[i];
    }
}

function NovaListen_Together(ears) {
    var most = [0, 0, 0, 0];
    for (var who = 0; who >= 0; who = beyond_party_next(who)) for (var i = 0; i < array_length(most); i++) most[i] = max(most[i], ears[who].wanted[i]);
    return most;
}

// Whether this room has the song of four of the floors, which leaves less room than all others for something else
function NovaListen_IsFull() { return global.Level.Rooms[global.CurrentRoomIndex].RoomSongIndex == SongIndex.Dungeon1; }

// How loud things have to be so that one hears them over the song, but only just
function NovaListen_Over() { return NovaListen_IsFull() ? 1 : 0.67; }

// The rooms that share a wall with this one and are not silent
function NovaListen_Look() {
    var found = [], rooms = global.Level.Rooms, here = rooms[global.CurrentRoomIndex];
    for (var i = 0; i < global.Level.RoomCount; i++) {
        var there = rooms[i], kind = NovaListen_Of(there);
        if (kind == NovaHears.None || i == global.CurrentRoomIndex) continue;
        var from_x = max(here.x, there.x), to_x = min(here.x + here.width, there.x + there.width);
        var from_y = max(here.y, there.y), to_y = min(here.y + here.height, there.y + there.height);
        var way_x = 0, way_y = 0;
        if (to_x > from_x && there.y + there.height == here.y) way_y = -1;
        else if (to_x > from_x && here.y + here.height == there.y) way_y = 1;
        else if (to_y > from_y && there.x + there.width == here.x) way_x = -1;
        else if (to_y > from_y && here.x + here.width == there.x) way_x = 1;
        else continue;
        var doors = [];
        with (oDoor) if (RoomIndex == global.CurrentRoomIndex && ConnectedRoomIndex == i) array_push(doors, id);
        // In the village and the mines houses and caves lie beside each other in the plan and nowhere else
        if (array_length(doors) == 0 && (global.Level.Index == DungeonLevel.Village || global.Level.Index == DungeonLevel.Mines)) continue;
        array_push(found, {kind: kind, way_x: way_x, way_y: way_y, middle: way_x == 0 ? there.x + there.width / 2 : there.y + there.height / 2, doors: doors});
    }
    return found;
}

function NovaListen_Of(room) {
    if (room.TemplateClass == RoomTemplateClass.Special) {
        if (room.TemplateSubClass == RoomTemplateClass_Special.Fairy) return NovaHears.Fountain;
        if (room.TemplateSubClass == RoomTemplateClass_Special.GemPond) return NovaHears.Pond;
    }
    switch (room.TemplateName) {
        case "Zora": return NovaHears.Pond;
        case "WishRoom": return NovaHears.Fall;
        case "TMNT": return NovaHears.Party;
    }
    return NovaHears.None;
}

// How loud it is where he stands, from 0 to 1: through the bare wall only half as loud as at a door, and gone after three steps
function NovaListen_Ask(place) {
    var here = global.Level.Rooms[global.CurrentRoomIndex], foot = FloorLevel == UPPER ? 40 : 64, out, aside;
    if (place.way_x == 0) {
        out = place.way_y < 0 ? y - 17 - (here.y + foot) : here.y + here.height - foot - 4 - y;
        aside = abs(x - place.middle);
    } else {
        out = place.way_x < 0 ? x - 11 - (here.x + foot) : here.x + here.width - foot - 10 - x;
        aside = abs(y - 6 - place.middle);
    }
    var much = 0.45 * clamp((48 - out) / 34, 0, 1) * clamp((132 - aside) / 90, 0, 1);
    for (var i = 0; i < array_length(place.doors); i++) {
        if (!instance_exists(place.doors[i])) continue;
        var at = NovaDraught_Place(place.doors[i]);
        much = max(much, clamp((88 - point_distance(x, y - 6, at.x, at.y)) / 60, 0, 1));
    }
    return much;
}
