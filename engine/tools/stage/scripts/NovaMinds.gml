// "auto minds": looks in every step whether two heroes are as they should be, whoever plays them. What has been wrong for longer than it may be stands in the log
// once each time: "[wrong] HERO 1 1234 stands in a wall, floor 1 room 3 at …". For whole adventures (tests/whole_game.py --two) and for hands that press anything
// (tests/wild_hands.py).

// For each hero: for how many steps something has been so, since when he does what he does, and how many steps he has done what (NovaPartyDoes)
global.NovaMinds = undefined;
global.NovaMindsApart = 0; // and how many the picture was apart

function NovaMinds_New() { return {counts: {}, state: -1, since: 0, does: [0, 0, 0, 0, 0], falls: 0, fell: false}; }
function NovaMinds_Begin() {
    global.NovaMinds = [NovaMinds_New(), NovaMinds_New()];
    global.NovaMindsApart = 0;
}

// "[minds] first rides 120 flies 30 floats 0 …": steps
function NovaMinds_Tell() {
    if (global.NovaMinds == undefined) return;
    var told = "[minds] apart " + string(global.NovaMindsApart), names = ["alone", "rides", "flies", "floats", "rests"];
    for (var who = 0; who < 2; who++) {
        var notes = global.NovaMinds[who];
        told += who == 0 ? "; first" : "; second";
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
    var before = beyond_party_now();
    if (is_struct(global.NovaSight) && global.NovaSight.part > 0) global.NovaMindsApart++;
    for (var who = 0; who < 2; who++) {
        beyond_party_turn(who);
        var notes = global.NovaMinds[who], found = [];
        notes.does[oLink.NovaDoes]++;
        notes.falls += oLink.NovaFallen && !notes.fell;
        notes.fell = oLink.NovaFallen;
        with (oLink) found = NovaMinds_Look(frame, notes);
        if (oLink.NovaCaught == 4) show_debug_message("[out] HERO " + string(who) + " " + string(frame) + " steps out of a wall, " + NovaBot_Where()); // only to know
        for (var i = 0; i < array_length(found); i++) {
            var what = found[i][0], count = found[i][1] ? (notes.counts[$ what] ?? 0) + 1 : 0;
            notes.counts[$ what] = count;
            if (count == found[i][2]) show_debug_message("[wrong] HERO " + string(who) + " " + string(frame) + " " + what + ", " + NovaBot_Where() + " does " + string(NovaMinds_Does()) + ", his friend " + NovaMinds_Friend());
        }
    }
    beyond_party_turn(before);
}

// The first one has chosen it in his page, or both have fallen and one of them has chosen what comes then
function NovaMinds_IsOver() {
    var before = beyond_party_now(), over = instance_exists(oQuit);
    for (var i = 0; i < beyond_party_size(); i++) {
        beyond_party_turn(i);
        if ((instance_exists(oMenu_Game) && oMenu_Game.Quitting) || (instance_exists(oLinkDeath) && oLinkDeath.Quit)) over = true;
    }
    beyond_party_turn(before);
    return over;
}

function NovaMinds_Does() { return oLink.NovaDoes; }

function NovaMinds_Friend() {
    var before = beyond_party_turn(1 - beyond_party_now()), told = "in room " + string(global.CurrentRoomIndex) + " at " + string(round(oLink.x - global.CurrentRoomX)) + "," + string(round(oLink.y - global.CurrentRoomY)) + " state " + string(oLink.State) + " does " + string(oLink.NovaDoes);
    beyond_party_turn(before);
    return told;
}

// Of oLink, in his moment: [what is wrong, whether it is so now, for how many steps it may be so]
function NovaMinds_Look(frame, notes) {
    if (State != notes.state) {
        notes.state = State;
        notes.since = frame;
    }
    var friend = NovaParty_Other(), himself = NovaDoes == NovaPartyDoes.Himself, sight = global.NovaSight, room_now = Dungeon_GetRoomIndex(x, y);
    var falls = State == LinkState.Falling || State == LinkState.FallingOverEdge, told = NovaPartyScene_IsTold() || NovaPartyScene_HoldsFriend();
    var page = instance_exists(oInventory) || instance_exists(oMap) || instance_exists(oMenu_Game) || instance_exists(oDialogueBox) || instance_exists(oChessBoard) || instance_exists(oSave) || instance_exists(oLinkDeath)
        || instance_exists(oLinkRevive) || global.ArcadeVP_Show;
    var moves = NovaMinds_Moves(), friend_moves = false, walks = himself && (State == LinkState.Walking || State == LinkState.Standing) && !InDoor && !InDoor_House && InDoorPassage == 0 && NovaBreach == noone;
    var before = beyond_party_turn(1 - beyond_party_now());
    friend_moves = NovaMinds_Moves();
    var friend_room = global.CurrentRoomIndex;
    beyond_party_turn(before);
    var seen = !is_struct(sight) || sight.part > 0 || sight.place == undefined || moves || friend_moves || friend_room != global.CurrentRoomIndex
        || (x >= sight.place[0] + 4 && x <= sight.place[0] + CAM_W - 4 && y >= sight.place[1] + 8 && y <= sight.place[1] + CAM_H + 10);
    return [
        ["stands in a wall", walks && !moves && !NovaParty_IsFree(x, y), 60],
        ["is in another room than his picture", himself && !moves && !falls && room_now != global.CurrentRoomIndex, 60],
        ["is not in the picture of both", !seen && !falls, 60],
        ["rides on nobody", NovaDoes == NovaPartyDoes.Rides && friend.ItemHolding != id, 3],
        ["holds nobody", ItemHolding == friend.id && friend.NovaDoes != NovaPartyDoes.Rides, 3],
        ["flies for too long", NovaDoes == NovaPartyDoes.Flies, 120],
        ["does something though he can do nothing", !himself && State != LinkState.Idle, 3],
        ["is held by nothing", global.Paused && !page && !moves, 300],
        ["follows for too long", NovaFollows > 0, 240],
        ["waits for nothing", NovaWaits != noone && !instance_exists(NovaWaits), 3],
        ["is a light far from his friend", NovaDoes == NovaPartyDoes.Floats && !friend_moves && (friend_room != global.CurrentRoomIndex || point_distance(x, y, friend.x, friend.y) > NovaPartyLeash + 40), 180],
        ["does one thing for too long", himself && !page && !told && !global.Paused && State != LinkState.Standing && State != LinkState.Walking && frame - notes.since > 1500, 1],
    ];
}

function NovaMinds_Moves() {
    return oCamera.RoomTransition != NONE || oLink.State == LinkState.AutoMove || oLink.State == LinkState.Descending || oLink.State == LinkState.Warping || global.FadeIn || global.FadeOut || global.RoomFadeBlackOut || global.MosaicDo || global.LinkDead
        || oLink.NovaLate > 0;
}

// The second one chooses "Step back" in his page, whatever he is doing. Whoever presses a button on his controller after that comes in again
function NovaMinds_Parts() { global.NovaParty.parts = NovaParty_IsOn(); }

// Puts one of them beside his friend if both can go where they want, face to face, so that hands that press anything have more to do with both of them. Whoever is a
// light comes to the other one
function NovaMinds_Meet() {
    if (!NovaParty_IsOn()) return;
    var before = beyond_party_now(), who = 0;
    for (var i = 0; i < 2; i++) {
        beyond_party_turn(i);
        if (oLink.NovaDoes == NovaPartyDoes.Floats) who = 1 - i;
    }
    beyond_party_turn(who);
    var hero = oLink.id, index = global.CurrentRoomIndex, way = NovaParty_IsCalm() && hero.NovaDoes == NovaPartyDoes.Himself ? NovaParty_WayOut(hero) : undefined;
    beyond_party_turn(1 - who);
    var floats = oLink.NovaDoes == NovaPartyDoes.Floats;
    if (way != undefined && (floats || (NovaParty_IsCalm() && oLink.NovaDoes == NovaPartyDoes.Himself))) {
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
    beyond_party_turn(before);
}
