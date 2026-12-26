// Who stands still though nothing holds him. "auto statues OBJECT STEPS [MODE]": Link puts enemies of this kind into the corners and narrow ways of his
// room, comes near them from all sides, with and without his sword (the modes in NovaStatue_Do, any of them without a number), and the log tells of
// everybody who stays in one place for two seconds. "call NovaStatue_Watches": only the watch, over all enemies of every room, while somebody plays.
global.NovaStatue = {on: false, seen: {}, spots: [], foes: [], stands: 0, steps: 0, visits: 0, foe: noone, mode: 0, left: 0, ends: 0, turns: 0, kind: noone, only: -1};

function NovaStatue_State(state) {
    static names = ["idle", "wake", "standing", "walking", "running", "jumping", "charging", "shooting", "sleep", "alerted", "knockback", "pushback", "hit", "stunned", "shock",
        "frozen", "onfire", "stone", "transformed", "killed"];
    return state >= 0 && state < array_length(names) ? names[state] : string(state);
}
// A function of an enemy: whether a wall is in his way there
function NovaStatue_Blocked(px, py) {
    static list = ds_list_create();
    ds_list_clear(list);
    var count = instance_place_list(px, py, oWall, list, false);
    for (var i = 0; i < count; i++) if (list[| i].BlockEnemies && (list[| i].FloorLevel == FloorLevel || list[| i].FloorLevel == UPPERLOWER)) return true;
    return false;
}
function NovaStatue_Watches() { global.NovaStatue.on = true; }

// In every End Step
function NovaStatue_Watch(frame) {
    var here = global.NovaStatue;
    if (!here.on || !instance_exists(oLink)) return;
    var stops = global.Paused || oCamera.RoomTransition != NONE;
    here.steps++;
    with (oEnemy) {
        var key = "n" + string(real(id)), note = here.seen[$ key];
        if (note != undefined && note.state != State) {
            array_push(note.past, NovaStatue_State(note.state) + " " + string(frame - note.changed));
            if (array_length(note.past) > 8) array_delete(note.past, 0, 1);
            note.state = State;
            note.changed = frame;
        }
        if (note == undefined) {
            here.seen[$ key] = {x: x, y: y_base, since: frame, told: false, state: State, changed: frame, past: []};
            continue;
        }
        if (abs(note.x - x) > 0.01 || abs(note.y - y_base) > 0.01 || Dungeon_GetRoomIndex(x, y) != global.CurrentRoomIndex) {
            if (note.told) show_debug_message("[moves] " + string(frame) + " " + string(real(id)) + " " + object_get_name(object_index) + " after " + string(frame - note.since) + " steps, state " + NovaStatue_State(State) + ", before that " + string(note.past));
            note.x = x;
            note.y = y_base;
            note.since = frame;
            note.told = false;
            continue;
        }
        if (stops || State == EnemyState.Stunned || State == EnemyState.Frozen || State == EnemyState.OnFire || State == EnemyState.Stone) {
            note.since++;
            continue;
        }
        if (frame - note.since < 120 || note.told) continue;
        note.told = true;
        here.stands++;
        var alarms = "";
        for (var i = 0; i < 6; i++) alarms += " " + string(alarm[i]);
        show_debug_message("[still] " + string(frame) + " " + string(real(id)) + " " + object_get_name(object_index) + " type " + string(Type) + " at " + string(x - global.CurrentRoomX) + "," + string(y_base - global.CurrentRoomY) + " level " + string(FloorLevel)
            + " " + NovaStatue_State(State) + " dir " + string(Dir) + " z " + string(z) + " v " + string(vx) + "," + string(vy) + " alarms" + alarms + " energy " + string(Energy) + " hit " + string(Hit_Allowed)
            + " inside " + string(NovaStatue_Blocked(x, y_base)) + " walls l" + string(NovaStatue_Blocked(x - 1, y_base)) + " r" + string(NovaStatue_Blocked(x + 1, y_base)) + " u" + string(NovaStatue_Blocked(x, y_base - 1)) + " d" + string(NovaStatue_Blocked(x, y_base + 1))
            + " " + sprite_get_name(sprite_index) + " box " + string(bbox_left - x) + "," + string(bbox_top - y) + "," + string(bbox_right - x) + "," + string(bbox_bottom - y)
            + " Link " + string(oLink.x - global.CurrentRoomX) + "," + string(oLink.y - global.CurrentRoomY) + " state " + string(oLink.State) + " sword " + string(oLink.Action[ActionKey.Sword]) + " mode " + string(here.mode) + (here.foe == id ? " target" : "") + " room " + string(global.CurrentRoomIndex) + " before that " + string(note.past) + " now " + string(frame - note.changed));
    }
}

// All places of his room in which two walls that meet, or two that stand opposite each other, touch an enemy of this kind, as far as one gets on foot
function NovaStatue_Spots(object) {
    var left = global.CurrentRoomX, top = global.CurrentRoomY, wide = global.CurrentRoomW div 4, high = global.CurrentRoomH div 4;
    var free = array_create(wide * high, -1), spots = [], known = {};
    var probe = instance_create_layer(oLink.x, oLink.y, "Objs_" + GetFloorLevelString(oLink.FloorLevel), object, {FloorLevel: oLink.FloorLevel, ItemHolding: -1, SectionID: 0, RoomIndex: global.CurrentRoomIndex});
    with (probe) {
        z = 0;
        var queue = [];
        var begin_x = round((oLink.x - left) / 4), begin_y = round((oLink.y - top) / 4);
        for (var i = begin_x - 3; i <= begin_x + 3; i++) for (var j = begin_y - 3; j <= begin_y + 3; j++) if (i > 0 && j > 0 && i < wide && j < high) array_push(queue, j * wide + i);
        for (var at = 0; at < array_length(queue); at++) {
            var cell = queue[at];
            if (free[cell] != -1) continue;
            var px = left + (cell mod wide) * 4, py = top + (cell div wide) * 4;
            FloorLevel = GetFloorLevelID(px, py);
            var floors = tilemap_get_at_pixel(global.TMID_Floor_Upper, px, py) != 0 || tilemap_get_at_pixel(global.TMID_Floor_Lower, px, py) != 0;
            free[cell] = floors && px >= left + 16 && py >= top + 16 && px < left + global.CurrentRoomW - 16 && py < top + global.CurrentRoomH - 16 && !NovaStatue_Blocked(px, py);
            if (!free[cell]) continue;
            if (cell mod wide > 0) array_push(queue, cell - 1);
            if (cell mod wide < wide - 1) array_push(queue, cell + 1);
            if (cell div wide > 0) array_push(queue, cell - wide);
            if (cell div wide < high - 1) array_push(queue, cell + wide);
            var l = NovaStatue_Blocked(px - 4, py), r = NovaStatue_Blocked(px + 4, py), u = NovaStatue_Blocked(px, py - 4), d = NovaStatue_Blocked(px, py + 4);
            if (l + r + u + d < 2) continue;
            // As close as he gets
            var close = 4;
            while (close-- > 0) {
                if (l && !NovaStatue_Blocked(px - 1, py)) px--;
                else if (r && !NovaStatue_Blocked(px + 1, py)) px++;
                if (u && !NovaStatue_Blocked(px, py - 1)) py--;
                else if (d && !NovaStatue_Blocked(px, py + 1)) py++;
            }
            var key = string(px) + "," + string(py);
            if (variable_struct_exists(known, key)) continue;
            known[$ key] = true;
            array_push(spots, {x: px, y: py, level: FloorLevel, sides: (l ? "l" : "") + (r ? "r" : "") + (u ? "u" : "") + (d ? "d" : "")});
        }
        instance_destroy(id, false);
    }
    return spots;
}
function NovaStatue_Put(object, spot) {
    var foe = instance_create_layer(spot.x, spot.y, "Objs_" + GetFloorLevelString(spot.level), object, {FloorLevel: spot.level, ItemHolding: -1, SectionID: 0, RoomIndex: global.CurrentRoomIndex});
    return foe;
}
// Puts Link so far from an enemy, on one of eight sides, where he has room. Whether there was one
function NovaStatue_Beside(foe) {
    var first = irandom(7), far = choose(20, 28, 36, 48);
    for (var i = 0; i < 8; i++) {
        var px = foe.x + lengthdir_x(far, (first + i) * 45), py = foe.y_base + lengthdir_y(far, (first + i) * 45), fits = false;
        with (oLink) {
            var floors = tilemap_get_at_pixel(global.TMID_Floor_Upper, px, py) != 0 || tilemap_get_at_pixel(global.TMID_Floor_Lower, px, py) != 0;
            fits = floors && GetFloorLevelID(px, py) == foe.FloorLevel && !place_meeting(px, py, oWall) && px > global.CurrentRoomX + 24 && py > global.CurrentRoomY + 24
                && px < global.CurrentRoomX + global.CurrentRoomW - 24 && py < global.CurrentRoomY + global.CurrentRoomH - 24;
        }
        if (!fits) continue;
        with (oNovaStage) PlaceAt(px - global.CurrentRoomX, py - global.CurrentRoomY, foe.FloorLevel);
        with (oLink) {
            Facing = DirFaceAngle(point_direction(x, y, foe.x, foe.y_base));
            UpdateState(LinkState.Standing);
        }
        return true;
    }
    return false;
}
// The buttons that lead to a place, or away from it
function NovaStatue_Goes(px, py, near, way = 1) {
    var dx = (px - oLink.x) * way, dy = (py - oLink.y) * way;
    if (way > 0 && abs(dx) <= near && abs(dy) <= near) return true;
    if (abs(dx) > 2) NovaBot_Press(dx < 0 ? "left" : "right");
    if (abs(dy) > 2) NovaBot_Press(dy < 0 ? "up" : "down");
    return false;
}
function NovaStatue_Do(bot, task) {
    var here = global.NovaStatue, most = NovaBot_Number(task, 2, 6000);
    if (bot.phase == 0) {
        here.on = true;
        here.kind = asset_get_index(task[1]);
        here.only = NovaBot_Number(task, 3, -1);
        here.ends = bot.frame + most;
        with (oEnemy) instance_destroy(id, false);
        with (oSoldierWeapon) instance_destroy(id, false);
        here.spots = NovaStatue_Spots(here.kind);
        NovaBot_Say("statues: " + string(array_length(here.spots)) + " places in room " + string(global.CurrentRoomIndex) + ", " + string(global.CurrentRoomW) + "x" + string(global.CurrentRoomH));
        if (array_length(here.spots) == 0) return true;
        bot.phase = 1;
        here.left = 0;
        here.foe = noone;
    }
    if (bot.frame >= here.ends) {
        NovaBot_Say("statues: ends, " + string(here.visits) + " visits, " + string(here.stands) + " stood still");
        with (oEnemy) instance_destroy(id, false);
        return true;
    }
    if (here.left <= 0) {
        if (!NovaBot_IsFreeToWalk()) return false;
        while (instance_number(here.kind) < 10) NovaStatue_Put(here.kind, here.spots[irandom(array_length(here.spots) - 1)]);
        here.foe = instance_find(here.kind, irandom(instance_number(here.kind) - 1));
        if (!NovaStatue_Beside(here.foe)) return false;
        here.mode = here.only >= 0 ? here.only : irandom(8);
        here.left = irandom_range(150, 320);
        here.turns = 0;
        here.visits++;
        return false;
    }
    here.left--;
    here.turns++;
    if (!instance_exists(here.foe)) {
        here.left = min(here.left, 20);
        return false;
    }
    if (!NovaBot_IsFreeToWalk() && here.mode != 3) return false;
    var foe = here.foe, far = point_distance(oLink.x, oLink.y, foe.x, foe.y_base);
    switch (here.mode) {
        case 0: NovaStatue_Goes(foe.x, foe.y_base, 12); break;  // comes near, no more
        case 1:  // strikes now and then
            if (NovaStatue_Goes(foe.x, foe.y_base, 18) && here.turns mod 26 < 3) NovaBot_Press("B");
            break;
        case 2:  // as fast as he can
            if (far > 26) NovaStatue_Goes(foe.x, foe.y_base, 18);
            if (here.turns mod 14 < 3) NovaBot_Press("B");
            break;
        case 3:  // holds it before him
            if (NovaBot_IsFreeToWalk()) NovaStatue_Goes(foe.x, foe.y_base, 4);
            NovaBot_Press("B");
            break;
        case 4:  // strikes, but does not reach him
            if (far < 30) NovaStatue_Goes(foe.x, foe.y_base, 0, -1);
            else if (here.turns mod 30 < 3) NovaBot_Press("B");
            break;
        case 5: case 6:  // stuns him first
            if (here.turns == 1) with (oNovaStage) try { Equip(here.mode == 5 ? "Boomerang" : "Hookshot", false); } catch (error) {}
            if (here.turns < 8) NovaBot_Press("X");
            else if (here.turns > 40) NovaStatue_Goes(foe.x, foe.y_base, 12);
            break;
        case 7:  // near and away again
            if (here.turns mod 80 < 40) NovaStatue_Goes(foe.x, foe.y_base, 10); else NovaStatue_Goes(foe.x, foe.y_base, 0, -1);
            break;
        case 8:  // one stroke, and then he waits
            if (far > 20 && here.turns < 40) NovaStatue_Goes(foe.x, foe.y_base, 16);
            else if (here.turns mod 160 > 40 && here.turns mod 160 < 44) NovaBot_Press("B");
            break;
    }
    return false;
}
