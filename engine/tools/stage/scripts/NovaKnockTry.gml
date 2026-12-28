// Whether every wall answers the sword as it should (game/scripts/NovaKnock.gml), for engine/tests/knocks.py. In the first step this wakes up all that sleeps
// in other rooms, a step later NovaKnock_TryAll taps everything.
function NovaKnock_Wake() { instance_activate_all(); }

// Puts the hero to every place at every wall of this floor from which he could tap it, and compares what the blade would meet with the doors that a bomb opens
// there (oBombExplosion). Each door of that kind has to sound over its own width, and nothing else. Then the bot goes on (NovaKnock_Strike).
function NovaKnock_TryAll() {
    var text = "", mistakes = 0, silent = 0, count = [0, 0, 0, 0], doors = [], sides = ["Top", "Bottom", "Left", "Right"], hero = [oLink.x, oLink.y, oLink.Facing, oLink.FloorLevel];
    with (oDoor) {
        if (Status == DoorStatus.Secret_Closed && (SecretType == SecretDoor.Crack || SecretType == SecretDoor.Blank)) array_push(doors, {door: id, taps: 0, at: []});
        else if (Status == DoorStatus.Secret_Open && SecretType == SecretDoor.Illusion) array_push(doors, {door: id, taps: 0, at: []});
    }
    var walls = [];
    with (oWall) if (GID >= TemplateObjGID.WallCornerBL && GID <= TemplateObjGID.WallSideT) array_push(walls, id);
    for (var i = 0; i < array_length(walls); i++) {
        for (var side = 0; side < 4; side++) {
            var wall = walls[i], along = side < 2, from = along ? wall.bbox_left : wall.bbox_top, to = along ? wall.bbox_right : wall.bbox_bottom;
            for (var at = from; at < to; at += 2) {
                with (oLink) {
                    Facing = side + 1;
                    FloorLevel = wall.FloorLevel;
                    // One pixel before the wall, and the blade points at `at`
                    x = along ? at + (side == 0 ? 4 : -4) : (side == 2 ? wall.bbox_right + 11 : wall.bbox_left - 10);
                    y = along ? (side == 0 ? wall.bbox_bottom + 17 : wall.bbox_top - 4) : at + 5;
                    if (NovaKnock_IsTaken()) continue;
                    var said = NovaKnock_Ask(15, side == 0 ? -4 : 4), hidden = undefined;
                    for (var j = 0; j < array_length(doors) && hidden == undefined; j++) {
                        var door = doors[j].door;
                        if (door.Location != sides[side] || door.FloorLevel != FloorLevel) continue;
                        if (along ? at >= door.x && at < door.x + 32 && abs((side == 0 ? door.y + 23 : door.y) - (side == 0 ? wall.bbox_bottom : wall.bbox_top)) < 3
                                  : at >= door.y && at < door.y + 32 && abs((side == 2 ? door.x + 23 : door.x) - (side == 2 ? wall.bbox_right : wall.bbox_left)) < 3) hidden = doors[j];
                    }
                    count[said]++;
                    // Where nothing is in the way a wall that he looks at has to say something
                    if (said == NovaWall.None && !wall.IsDoorEntrance && NovaKnock_Faces(wall, side) && !place_meeting(x, y, oDoor) && NovaKnock_IsAlone(wall) && ++silent <= 6)
                        text += $"\nsilent in room {Dungeon_GetRoomIndex(x, y)} at {x - global.Level.Rooms[Dungeon_GetRoomIndex(x, y)].x},{y - global.Level.Rooms[Dungeon_GetRoomIndex(x, y)].y} to the {sides[side]}, wall {wall.GID}";
                    var right = hidden == undefined ? said == NovaWall.Stone || said == NovaWall.None : said == (hidden.door.SecretType == SecretDoor.Illusion ? NovaWall.Air : NovaWall.Hollow);
                    if (right && hidden != undefined) {
                        hidden.taps++;
                        array_push(hidden.at, [x, y]);
                    }
                    if (!right && ++mistakes <= 12) text += $"\nWRONG {said} in room {Dungeon_GetRoomIndex(x, y)} at {x - global.Level.Rooms[Dungeon_GetRoomIndex(x, y)].x},{y - global.Level.Rooms[Dungeon_GetRoomIndex(x, y)].y} to the {sides[side]}";
                }
            }
        }
    }
    var strokes = [];
    for (var i = 0; i < array_length(doors); i++) {
        var door = doors[i].door, kind = door.SecretType == SecretDoor.Illusion ? "illusion" : (door.SecretType == SecretDoor.Crack ? "crack" : "blank");
        text += $"\n{kind} in room {door.RoomIndex} {door.Location}: {doors[i].taps} places";
        if (doors[i].taps == 0) { mistakes++; text += " WRONG"; continue; }
        array_push(strokes, NovaKnock_Places(door, doors[i].at));
        strokes[array_length(strokes) - 1].kind = kind;
    }
    with (oLink) { x = hero[0]; y = hero[1]; Facing = hero[2]; FloorLevel = hero[3]; }
    show_debug_message($"taps on floor {global.Level.Index}: {count[NovaWall.Stone]} stone, {count[NovaWall.Hollow]} hollow, {count[NovaWall.Air]} air, {count[NovaWall.None]} nothing, {silent} of that at a bare wall, {mistakes} wrong" + text);
    NovaKnock_Strike(strokes);
}

// Where he can strike at a hidden door for real: before the middle of it, some steps back from there, and beside it where it is stone
function NovaKnock_Places(door, at) {
    var places = {room: door.RoomIndex, side: door.Location, level: door.FloorLevel, before: undefined, back: undefined, beside: undefined}, corner = global.Level.Rooms[door.RoomIndex];
    var middle = at[array_length(at) div 2];
    with (oLink) {
        Facing = door.Location == "Top" ? UP : (door.Location == "Bottom" ? DOWN : (door.Location == "Left" ? LEFT : RIGHT));
        FloorLevel = door.FloorLevel;
        var along = Facing == UP || Facing == DOWN;
        for (var i = 0; i < array_length(at) && places.before == undefined; i++) {
            var next = at[(array_length(at) div 2 + (i mod 2 == 0 ? 1 : -1) * ((i + 1) div 2) + array_length(at)) mod array_length(at)];
            x = next[0];
            y = next[1];
            if (NovaKnock_IsGood()) places.before = [round(x - corner.x), round(y - corner.y)];
        }
        for (var far = 32; far >= 0 && places.before != undefined && places.back == undefined; far -= 8) {
            x = corner.x + places.before[0] + (along ? 0 : (Facing == LEFT ? far : -far));
            y = corner.y + places.before[1] + (along ? (Facing == UP ? far : -far) : 0);
            if (far == 0 || (!NovaKnock_IsTaken() && NovaKnock_IsGood())) places.back = [round(x - corner.x), round(y - corner.y)];
        }
        for (var far = 24; far < 72 && places.beside == undefined; far += 4) {
            for (var way = -1; way <= 1 && places.beside == undefined; way += 2) {
                x = middle[0] + (along ? way * far : 0);
                y = middle[1] + (along ? 0 : way * far);
                if (abs(along ? x - door.x - 16 : y - 6 - door.y - 16) < 24) continue;  // An arrow is wider than the tip of the blade
                if (!NovaKnock_IsTaken() && NovaKnock_IsGood() && NovaKnock_Ask(15, Facing == UP ? -4 : 4) == NovaWall.Stone) places.beside = [round(x - corner.x), round(y - corner.y)];
            }
        }
    }
    return places;
}

// Whether he stands there on firm ground, and nothing that his sword could hit is near
function NovaKnock_IsGood() {
    var map = FloorLevel == UPPER ? global.TMID_Floor_Upper : global.TMID_Floor_Lower, kinds = [oPickupObj, oCrystalSwitch, oCurtain, oItem, oNPC];
    for (var px = -10; px <= 10; px += 5) for (var py = -16; py <= 6; py += 5) if (NovaBot_IsHole(tilemap_get_at_pixel(map, x + px, y + py))) return false;
    for (var i = 0; i < array_length(kinds); i++) if (collision_circle(x, y - 6, 44, kinds[i], false, true) != noone) return false;
    return !OnWaterTile(global.TMID_Floor_Lower, x, y);
}

// The bot goes to these doors and strikes once before each of them and once beside it, and then before some of them that are open now. At the first six he also
// shoots an arrow, throws the boomerang and lets the hookshot go. Then he takes the stairs to the next floor. On one floor there are almost a hundred, and 24 of
// them are enough
function NovaKnock_Strike(strokes) {
    var say = function(text) { NovaBot_Add(array_concat(["", ""], string_split(text, " "))); }, few = min(array_length(strokes), 24);
    var flies = [["arrow", "Bow"], ["boomerang", "Boomerang"], ["hookshot", "Hookshot"]];
    if (few > 0) say($"do give Arrows 0 {2 * min(few, 6)}");
    for (var i = 0; i < few + min(few, 4); i++) {
        var is_open = i >= few, it = strokes[is_open ? i - few : i], look = it.side == "Top" ? "up" : (it.side == "Bottom" ? "down" : string_lower(it.side)), shots = !is_open && i < 6 ? 3 : 0;
        for (var j = 0; j < (is_open ? 1 : 2) * (1 + shots); j++) {
            var is_beside = j mod 2 == 1 && !is_open, shot = is_open ? 0 : j div 2, place = is_beside ? it.beside : (shot > 0 ? it.back : it.before);
            var right = is_beside ? "stone" : (is_open || it.kind == "illusion" ? "nothing" : "hollow"), opened = is_open ? "open " : "", what = shot > 0 ? flies[shot - 1][0] : "stroke";
            if (place == undefined) { say($"say no place for {right} at {it.kind} in room {it.room} {it.side}"); continue; }
            say($"do room {it.room}");
            say("wait 1");
            say("do clear");
            if (is_open) say($"do doors {int64(DoorStatus.Open)}");
            if (shot > 0) say($"do equip {flies[shot - 1][1]}");
            say($"do place {place[0]} {place[1]} {it.level}");
            say("wait until");
            say($"do place {place[0]} {place[1]} {it.level}");
            say($"do face {look}");
            say("wait 4");
            say($"say {what} {right} at {opened}{it.kind} in room {it.room} {it.side} from {place[0]},{place[1]}");
            say(shot > 0 ? "press X 3" : "press B 3");
            say(shot > 0 ? "wait 70" : "wait 20");
        }
    }
    say("say strokes end");
    if (global.Level.Index >= 13) { say("end"); return; }
    say($"do floor {global.Level.Index + 1}");
    say("wait 250");
    say("do call NovaKnock_Wake");
    say("wait 1");
    say("do call NovaKnock_TryAll");
}

// Whether he cannot stand there
function NovaKnock_IsTaken() {
    static found = ds_list_create();
    ds_list_clear(found);
    var count = instance_place_list(x, y, oWall, found, false);
    for (var i = 0; i < count; i++) if (found[| i].BlockLink && Collision_CheckFloorLevel(FloorLevel, found[| i])) return true;
    return false;
}

function NovaKnock_Faces(wall, side) {
    static sides = [[TOP, TOPLEFT, TOPRIGHT], [BOTTOM, BOTTOMLEFT, BOTTOMRIGHT], [LEFT, TOPLEFT, BOTTOMLEFT], [RIGHT, TOPRIGHT, BOTTOMRIGHT]];
    return array_contains(sides[side], wall.Position);
}

// Whether no door and no other thing is as near as this wall, for a function of oLink
function NovaKnock_IsAlone(wall) {
    static found = ds_list_create();
    ds_list_clear(found);
    var count = collision_circle_list(x, y - 6, 26, oWall, false, true, found, false);
    for (var i = 0; i < count; i++) if (found[| i].GID == 0 || found[| i].IsDoorEntrance) return false;
    return collision_circle(x, y - 6, 26, oDoor, false, true) == noone;
}

// One sound alone, to compare how loud they are. The stage makes spaces of the lines in its name
function NovaKnock_Play(name) { audio_play_sound(asset_get_index(string_replace_all(name, " ", "_")), 1, false); }
