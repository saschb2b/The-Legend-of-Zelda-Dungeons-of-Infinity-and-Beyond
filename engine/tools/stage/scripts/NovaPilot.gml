// Somebody with both thumbs on the sticks, for the eye behind the player (NovaThird.gml). His orders stand among those of NovaBot ("STEP auto …"):
//   stick X Y [X Y …]   goes to these places of the room, one after the other and without a stop, with the left stick as one sees it. They may lie behind
//                       a door, and count from the corner of the room in which he begins. In or out of a house it ends
//   gaze WAY|free       from now on the right stick turns the eye there while he goes on: 0 to the north, 90 to the east
//   duel [STEPS]        holds ZL and fights whoever is before him, until nobody is left there
//   lock on|off         holds ZL, or lets it go
//   hits on|off         tells who hits him, and in how many of the 60 steps before that this one was in the picture ("[hit] STEP WHO SEEN")
// What his thumbs do stands in the log ("[stick] STEP AXIS VALUE", "[lock] STEP 1"), so that a scene can do the same with the sticks and buttons of a controller
// (--sticks and --input, engine/tools/thumbs.py).
global.NovaPilot = {way: 0, push: 0, wants: 0, goes: false, gaze: undefined, hand: 0, locks: false, at: 0, left: 0, top: 0, stuck: 0, was: [0, 0], told: [0, 0, 0, false],
    watches: false, seen: [], hit: false};

function NovaPilot_Do(bot, task) {
    var pilot = global.NovaPilot;
    if (bot.age == 0) {
        pilot.at = 0;
        pilot.left = global.CurrentRoomX;
        pilot.top = global.CurrentRoomY;
        pilot.stuck = 0;
        pilot.was = [oLink.x, oLink.y];
    }
    switch (task[0]) {
        case "gaze": pilot.gaze = task[1] == "free" ? undefined : real(task[1]); return true;
        case "lock": pilot.locks = task[1] == "on"; return true;
        case "hits": pilot.watches = task[1] == "on"; return true;
        case "stick": return NovaPilot_Go(bot, pilot, task);
        case "duel": return NovaPilot_Duel(bot, pilot, NovaBot_Number(task, 1, 900));
    }
    return true;
}

// The way in the room as the thumb has it. While the eye turns by itself before a door he keeps the thumb where it is.
function NovaPilot_Push(pilot, way) {
    var eye = global.NovaThirdEye;
    pilot.wants = angle_difference(way, NovaThird_PictureTurn() + (eye == undefined ? 0 : eye.beside));
    pilot.goes = true;
}

function NovaPilot_Go(bot, pilot, task) {
    static near = 9, there = 3, patience = 60, elsewhere = 40;
    if (point_distance(oLink.x, oLink.y, pilot.was[0], pilot.was[1]) > elsewhere) return true;
    var last = (array_length(task) - 1) div 2 - 1, to_x = pilot.left + real(task[1 + 2 * pilot.at]), to_y = pilot.top + real(task[2 + 2 * pilot.at]);
    var far = point_distance(oLink.x, oLink.y, to_x, to_y);
    if (far < (pilot.at < last ? near : there)) {
        if (pilot.at >= last) return true;
        pilot.at++;
        return false;
    }
    pilot.stuck = point_distance(oLink.x, oLink.y, pilot.was[0], pilot.was[1]) < 0.3 && NovaBot_IsFreeToWalk() ? pilot.stuck + 1 : 0;
    pilot.was = [oLink.x, oLink.y];
    if (pilot.stuck > patience) {
        NovaBot_Say("something is in the way, " + NovaBot_Where());
        return true;
    }
    NovaPilot_Push(pilot, darctan2(to_x - oLink.x, oLink.y - to_y));
    return false;
}

function NovaPilot_Duel(bot, pilot, most) {
    static reach = 25, close = 15, often = 19;
    var eye = global.NovaThirdEye;
    pilot.locks = true;
    if (eye == undefined || bot.age > most || (bot.age > 25 && eye.target == noone)) {
        pilot.locks = false;
        return true;
    }
    if (eye.target == noone) return false;
    var far = global.NovaThirdHolds;
    if (far > reach) NovaPilot_Push(pilot, eye.heading);
    else if (far < close) NovaPilot_Push(pilot, eye.heading + 180);
    if (far < reach + 5 && bot.age mod often < 4) NovaBot_Press("B");
    return false;
}

function NovaPilot_Step(frame) {
    static comes = 0.2, turns = 14, quick = 0.06, most = 2.3, full = 3, moves = 0.09;
    var pilot = global.NovaPilot, hand = 0;
    if (!global.NovaThird) return;
    // A thumb is not there at once, and goes around on its way to another side.
    if (pilot.goes && pilot.push <= 0) pilot.way = pilot.wants;
    pilot.push = clamp(pilot.push + (pilot.goes ? comes : -comes), 0, 1);
    pilot.way += clamp(angle_difference(pilot.wants, pilot.way), -turns, turns);
    pilot.goes = false;
    if (pilot.gaze != undefined && !pilot.locks) {
        var off = angle_difference(pilot.gaze, global.NovaThirdTurn), pace = min(abs(off) * quick, most);
        if (abs(off) > 2) hand = sign(off) * (0.18 + 0.78 * power(pace / full, 1 / 1.7));
        else pilot.gaze = undefined;
    }
    pilot.hand += clamp(hand - pilot.hand, -moves, moves);
    var now = [round(dsin(pilot.way) * pilot.push * 100) / 100, round(-dcos(pilot.way) * pilot.push * 100) / 100, round(pilot.hand * 100) / 100, pilot.locks];
    for (var i = 0; i < 3; i++) if (now[i] != pilot.told[i]) show_debug_message("[stick] " + string(frame) + " " + string(i) + " " + string(now[i]));
    if (now[3] != pilot.told[3]) show_debug_message("[lock] " + string(frame) + " " + string(real(now[3])));
    if (now[0] != pilot.told[0] || now[1] != pilot.told[1]) {
        global.NovaThirdWalkX = now[0];
        global.NovaThirdWalkY = now[1];
    }
    if (now[2] != pilot.told[2]) global.NovaThirdHandX = now[2];
    if (now[3] != pilot.told[3]) global.NovaThirdHold = now[3];
    pilot.told = now;
}

// Whoever is near him, and whether the picture shows it, step by step: a word of 60 letters for each, the last step first
function NovaPilot_Watch(frame) {
    static near = 160;
    var pilot = global.NovaPilot, known = pilot.seen, now = [];
    if (!pilot.watches || !instance_exists(oLink)) return;
    with (oEnemy) if (CanHurtLink && point_distance(x, y_base, oLink.x, oLink.y) < near) NovaPilot_Note(now, known, y_base);
    with (oProjectile) if (Enemy && point_distance(x, y, oLink.x, oLink.y) < near) NovaPilot_Note(now, known, y);
    pilot.seen = now;
    var hit = oLink.State == LinkState.Hit || oLink.State == LinkState.Shocked;
    if (hit && !pilot.hit) {
        // What flew at him is no more, so it is looked for in both lists.
        var who = global.NovaTell.hurt, least = near, found = undefined, both = array_concat(known, now);
        for (var i = 0; i < array_length(both); i++) {
            var far = point_distance(both[i].x, both[i].y, oLink.x, oLink.y);
            if (both[i].kind != who || far > least) continue;
            least = far;
            found = both[i];
        }
        show_debug_message("[hit] " + string(frame) + " " + (is_string(who) ? who : object_get_name(who)) + " " + (found == undefined ? "-" : found.steps));
    }
    pilot.hit = hit;
}

function NovaPilot_Note(now, known, foot) {
    static keeps = 60, edge = 4, wide = 256, high = 224;
    var at = NovaHD_Point(x, foot), steps = at[0] > -edge && at[0] < wide + edge && at[1] > -edge && at[1] < high + edge ? "1" : "0";
    for (var i = 0; i < array_length(known); i++) {
        if (known[i].who == id) steps += string_copy(known[i].steps, 1, keeps - 1);
    }
    array_push(now, {who: id, kind: object_index, x: x, y: foot, steps: steps});
}
