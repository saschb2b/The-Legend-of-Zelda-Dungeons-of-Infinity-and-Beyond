// "auto minds": looks in every step whether several heroes are as they should be, whoever plays them. What has been wrong for longer than it may be stands in the log
// once each time: "[wrong] HERO 1 1234 stands in a wall, floor 1 room 3 at …". For whole adventures (tests/whole_game.py --heroes 2) and for hands that press anything
// (tests/wild_hands.py).

// For each place: for how many steps something has been so, since when he does what he does, how many steps he has done what (NovaPartyDoes), and whether somebody was there
global.NovaMinds = undefined;
global.NovaMindsApart = 0; // and how many the picture was apart
global.NovaMindsFollow = 0; // 1: says in each step where each of them is and what he waits for, as soon as something of it is new
global.NovaMindsWays = undefined; // `doors`: how often somebody has gone through one, `goes`: who does so now, `count`: how often pictures have opened or closed, `part`: how far they are

function NovaMinds_New() { return {counts: {}, state: -1, since: 0, does: [0, 0, 0, 0, 0], falls: 0, fell: false, was: false}; }
function NovaMinds_Begin() {
    global.NovaMinds = [];
    repeat (NovaPartyMost) array_push(global.NovaMinds, NovaMinds_New());
    global.NovaMindsApart = 0;
    global.NovaMindsWays = {doors: 0, goes: array_create(NovaPartyMost, false), count: 0, part: -1};
}

// "[minds] first rides 120 flies 30 floats 0 …": steps
function NovaMinds_Tell() {
    if (global.NovaMinds == undefined) return;
    var told = "[minds] apart " + string(global.NovaMindsApart) + " doors " + string(global.NovaMindsWays.doors) + " ways " + string(global.NovaMindsWays.count), names = ["alone", "rides", "flies", "floats", "rests"];
    for (var who = 0; who < NovaPartyMost; who++) {
        var notes = global.NovaMinds[who];
        if (who > 1 && !notes.was) continue;
        told += "; " + ["first", "second", "third", "fourth"][who];
        for (var i = 1; i < 5; i++) told += " " + names[i] + " " + string(notes.does[i]);
        told += " fallen " + string(notes.falls);
    }
    show_debug_message(told);
}

function NovaMinds_Step(frame) {
    if (global.NovaMinds != undefined && NovaMinds_IsOver()) {
        NovaMinds_Tell();
        show_debug_message("[minds] the adventure ends at step " + string(frame));
        global.NovaMinds = undefined;
    }
    if (global.NovaMinds == undefined || !NovaParty_IsOn() || !instance_exists(oLink) || !is_struct(global.Level) || !variable_struct_exists(global.Level, "Map_RoomIndex")) return;
    if (global.NovaMindsFollow) NovaMinds_Follow(frame);
    var before = beyond_party_now();
    if (is_struct(global.NovaSight) && (global.NovaSight.moves || array_length(global.NovaSight.groups) > 1)) global.NovaMindsApart++;
    NovaMinds_CountWays();
    for (var who = 0; who >= 0; who = beyond_party_next(who)) {
        beyond_party_turn(who);
        var notes = global.NovaMinds[who], found = [];
        notes.was = true;
        notes.does[oLink.NovaDoes]++;
        notes.falls += oLink.NovaFallen && !notes.fell;
        notes.fell = oLink.NovaFallen;
        with (oLink) found = NovaMinds_Look(frame, notes);
        if (oLink.NovaCaught == 4) show_debug_message("[out] HERO " + string(who) + " " + string(frame) + " steps out of a wall, " + NovaBot_Where()); // only to know
        for (var i = 0; i < array_length(found); i++) {
            var what = found[i][0], count = found[i][1] ? (notes.counts[$ what] ?? 0) + 1 : 0;
            notes.counts[$ what] = count;
            if (count == found[i][2]) show_debug_message("[wrong] HERO " + string(who) + " " + string(frame) + " " + what + ", " + NovaBot_Where() + " does " + string(NovaMinds_Does()) + NovaMinds_Friends());
        }
    }
    beyond_party_turn(before);
}

function NovaMinds_Follow(frame) {
    static last = "";
    var before = beyond_party_now(), told = "";
    for (var i = 0; i >= 0; i = beyond_party_next(i)) {
        beyond_party_turn(i);
        told += "; " + string(i) + " at " + string(floor(oLink.x - global.CurrentRoomX)) + "," + string(floor(oLink.y - global.CurrentRoomY)) + " room " + string(global.CurrentRoomIndex)
            + " state " + string(oLink.State) + " does " + string(oLink.NovaDoes) + (oLink.NovaWaits == noone ? "" : " waits as " + string(oLink.NovaTicket));
    }
    beyond_party_turn(before);
    if (told != last) show_debug_message("[where] " + string(frame) + told);
    last = told;
}

// The first one has chosen it in his page, or all have fallen and one of them has chosen what comes then
function NovaMinds_IsOver() {
    var before = beyond_party_now(), over = instance_exists(oQuit);
    for (var i = 0; i >= 0; i = beyond_party_next(i)) {
        beyond_party_turn(i);
        if ((instance_exists(oMenu_Game) && oMenu_Game.Quitting) || (instance_exists(oLinkDeath) && oLinkDeath.Quit)) over = true;
    }
    beyond_party_turn(before);
    return over;
}

function NovaMinds_Does() { return oLink.NovaDoes; }

function NovaMinds_Friends() {
    var before = beyond_party_now(), told = "";
    for (var i = 0; i >= 0; i = beyond_party_next(i)) if (i != before) {
        beyond_party_turn(i);
        told += (told == "" ? ", his friend " : ", and another one ") + "in room " + string(global.CurrentRoomIndex) + " at " + string(round(oLink.x - global.CurrentRoomX)) + "," + string(round(oLink.y - global.CurrentRoomY))
            + " state " + string(oLink.State) + " does " + string(oLink.NovaDoes);
    }
    beyond_party_turn(before);
    return told;
}

// Of oLink, in his moment: [what is wrong, whether it is so now, for how many steps it may be so]
function NovaMinds_Look(frame, notes) {
    var himself = NovaDoes == NovaPartyDoes.Himself, room_now = Dungeon_GetRoomIndex(x, y);
    var falls = State == LinkState.Falling || State == LinkState.FallingOverEdge, told = NovaPartyScene_IsTold() || NovaPartyScene_HoldsFriend();
    if (State != notes.state || !himself || told) { // as a light, and while something is told to all, he may do nothing for as long as it takes
        notes.state = State;
        notes.since = frame;
    }
    var page = instance_exists(oInventory) || instance_exists(oMap) || instance_exists(oMenu_Game) || instance_exists(oDialogueBox) || instance_exists(oChessBoard) || instance_exists(oSave) || instance_exists(oLinkDeath)
        || instance_exists(oLinkRevive) || global.ArcadeVP_Show;
    var moves = NovaMinds_Moves(), walks = himself && (State == LinkState.Walking || State == LinkState.Standing) && !InDoor && !InDoor_House && InDoorPassage == 0 && NovaBreach == noone;
    var place = NovaMinds_Picture(), led = NovaDoes == NovaPartyDoes.Floats ? NovaLed : -1, is_near = true, is_held = false, holds = NovaParty_PlaceOf(ItemHolding), others = NovaParty_Others();
    var seen = place == undefined || moves || (x >= place[0] + 4 && x <= place[0] + CAM_W - 4 && y >= place[1] + 8 && y <= place[1] + CAM_H + 10);
    for (var i = 0; i < array_length(others); i++) if (others[i].ItemHolding == id) is_held = true;
    if (NovaParty_Has(led)) {
        var friend = global.NovaParty.heroes[led], here = global.CurrentRoomIndex, before = beyond_party_turn(led);
        is_near = NovaMinds_Moves() || (global.CurrentRoomIndex == here && point_distance(x, y, friend.x, friend.y) <= NovaPartyLeash + 40);
        beyond_party_turn(before);
    }
    return [
        ["stands in a wall", walks && !moves && !NovaParty_IsFree(x, y), 60],
        ["is in another room than his picture", himself && !moves && !falls && room_now != global.CurrentRoomIndex, 60],
        ["is not in the picture that he shares", !seen && !falls && !NovaPartyScene_HoldsFriend(), 60], // while a friend is told something they all look there
        ["rides on nobody", NovaDoes == NovaPartyDoes.Rides && !is_held, 3],
        ["holds nobody", holds >= 0 && global.NovaParty.heroes[max(holds, 0)].NovaDoes != NovaPartyDoes.Rides, 3],
        ["flies for too long", NovaDoes == NovaPartyDoes.Flies, 120],
        ["does something though he can do nothing", !himself && State != LinkState.Idle, 3],
        ["is held by nothing", global.Paused && !page && !moves, 300],
        ["follows for too long", NovaFollows > 0, 240],
        ["waits for nothing", NovaWaits != noone && !instance_exists(NovaWaits), 3],
        ["is a light far from his friend", !is_near, 180],
        ["does one thing for too long", !page && !global.Paused && State != LinkState.Standing && State != LinkState.Walking && frame - notes.since > 1500, 1],
    ];
}

// How often somebody goes through a door, and how often pictures open or close. That says how restless they are, if every picture is drawn (--every-picture)
function NovaMinds_CountWays() {
    var ways = global.NovaMindsWays, before = beyond_party_now(), sight = global.NovaSight;
    for (var i = 0; i >= 0; i = beyond_party_next(i)) {
        beyond_party_turn(i);
        var goes = oCamera.RoomTransition != NONE;
        if (goes && !ways.goes[i]) ways.doors++;
        ways.goes[i] = goes;
    }
    beyond_party_turn(before);
    if (!is_struct(sight)) return;
    if (sight.moves && (ways.part < 0 || sight.motion.part < ways.part)) ways.count++;
    ways.part = sight.moves ? sight.motion.part : -1;
}

// The corner of the picture that he shares, or undefined as long as it moves or somebody in it is on his way
function NovaMinds_Picture() {
    var sight = global.NovaSight, me = beyond_party_now(), here = global.CurrentRoomIndex, group = is_struct(sight) && !sight.moves && beyond_party_only() < 0 ? NovaPartySight_FindGroup(sight.groups, me) : -1;
    if (group < 0 || !NovaPartySight_IsShared(sight.groups[group])) return undefined;
    var place = sight.pictures[group].place;
    for (var i = 0; i >= 0; i = beyond_party_next(i)) if (i != me && ((sight.groups[group] >> i) & 1)) {
        beyond_party_turn(i);
        if (NovaMinds_Moves() || global.CurrentRoomIndex != here) place = undefined;
    }
    beyond_party_turn(me);
    return place;
}

function NovaMinds_Moves() {
    return oCamera.RoomTransition != NONE || oLink.State == LinkState.AutoMove || oLink.State == LinkState.Descending || oLink.State == LinkState.Warping || global.FadeIn || global.FadeOut || global.RoomFadeBlackOut || global.MosaicDo || global.LinkDead
        || oLink.NovaLate > 0;
}

// The second one, or another one, chooses "Step back" in his page, whatever he is doing. Whoever presses a button on his controller after that comes in again
function NovaMinds_Parts(who = 1) { NovaParty_Part(who); }

// Puts all of them beside the first one who stands if they can go where they want, face to face, so that hands that press anything have more to do with all of them
function NovaMinds_Meet() {
    if (!NovaParty_IsOn()) return;
    var before = beyond_party_now(), who = 0;
    while (who >= 0 && NovaPartyLight_IsOne(global.NovaParty.heroes[who])) who = beyond_party_next(who);
    for (var i = 0; who >= 0 && i >= 0; i = beyond_party_next(i)) if (i != who) NovaMinds_Bring(i, who);
    beyond_party_turn(before);
}
function NovaMinds_Bring(one, who) {
    beyond_party_turn(who);
    var hero = oLink.id, index = global.CurrentRoomIndex, way = NovaParty_IsCalm() && hero.NovaDoes == NovaPartyDoes.Himself ? NovaParty_WayOut(hero) : undefined;
    beyond_party_turn(one);
    var floats = oLink.NovaDoes == NovaPartyDoes.Floats;
    if (way == undefined || (!floats && (!NovaParty_IsCalm() || oLink.NovaDoes != NovaPartyDoes.Himself))) return;
    var towards = way[0] > 0 ? RIGHT : (way[0] < 0 ? LEFT : (way[1] > 0 ? DOWN : UP)), back = way[0] > 0 ? LEFT : (way[0] < 0 ? RIGHT : (way[1] > 0 ? UP : DOWN));
    with (oLink) {
        x = hero.x + way[0] * NovaPartyBeside;
        y = hero.y + way[1] * NovaPartyBeside;
        FloorLevel = hero.FloorLevel;
        FloorLevelStr = hero.FloorLevelStr;
        if (!floats) {
            HitBox.x = x;
            HitBox.y = y;
            Facing = back;
            UpdateState(LinkState.Standing);
        }
    }
    if (global.CurrentRoomIndex != index) oCamera.SetToRoomIndex(index, true);
    with (hero) Facing = towards;
    with (hero) UpdateSprites();
}
