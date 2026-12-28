// Two who play by themselves (NovaBot.gml). "party": somebody comes in beside the first one, without a controller, and does from there on what still
// stands in his list. Each of them has a head of his own. Without that order whoever comes in with a second controller is left alone.

global.NovaBots = false; // whether each hero has one
global.NovaBotReturns = false; // the second one has stepped back into his friend, and comes in again beside him

function NovaBot_StepAll(frame) {
    NovaMinds_Step(frame);
    if (NovaBot_IsApart()) { // the other one plays by himself in a program of his own
        var here = beyond_party_turn(beyond_party_only());
        NovaBot_Step(frame);
        beyond_party_turn(here);
        return;
    }
    if (global.NovaBots && !NovaParty_IsOn()) global.NovaBots = false;
    if (global.NovaBotReturns && !NovaParty_IsOn() && NovaBot_Party(global.NovaBot)) global.NovaBotReturns = false;
    if (!global.NovaBots) return NovaBot_Step(frame);
    var before = beyond_party_now();
    for (var who = 0; who < beyond_party_size(); who++) {
        beyond_party_turn(who);
        NovaBot_Step(frame);
    }
    beyond_party_turn(before);
}

// Each program plays its own hero, and what he presses goes over the line. After `net direct` both programs play both of them
function NovaBot_IsApart() { return beyond_party_only() >= 0 && !global.NovaNetDirect; }

// Whether both are there, and each has a head of his own. Whoever comes from a saved adventure plays by himself as well. Only the first one ends the program
function NovaBot_Party(bot) {
    if (!NovaBot_IsFreeToWalk() || global.NovaParty.saved != undefined) return false;
    if (!NovaParty_IsOn() && NovaParty_Come(-1) < 0) return false;
    if (global.NovaBots) return true;
    beyond_party_own("NovaBot", "NovaBotKeys", "NovaBotSword");
    global.NovaBots = true;
    var before = beyond_party_turn(1);
    with (oLink) NovaAway = false;
    global.NovaBot = NovaBot_New();
    global.NovaBot.frame = bot.frame;
    if (bot.task != undefined && bot.task[0] == "play") array_push(global.NovaBot.queue, bot.task); // he comes in again in the middle of it
    for (var i = 0; i < array_length(bot.queue); i++) if (bot.queue[i][0] != "end") array_push(global.NovaBot.queue, bot.queue[i]);
    // A button that he held as he came in counts only after it has been up. Nobody holds one any more
    var states = variable_struct_get(NovaPartyPads_Player(), "__verb_state_dict"), names = variable_struct_get_names(states);
    for (var i = 0; i < array_length(names); i++) {
        variable_struct_set(states[$ names[i]], "__consumed", false);
        variable_struct_set(states[$ names[i]], "__inactive", false);
    }
    beyond_party_turn(before);
    return true;
}

// What his friend goes for right now, or noone
function NovaBot_FriendsFoe() {
    if (!global.NovaBots) return noone;
    var before = beyond_party_turn(1 - beyond_party_now()), foe = global.NovaBot.target;
    beyond_party_turn(before);
    return foe;
}

// He stood still beside his friend, and that one has lifted him because he only wanted to run. Then he gets off before he does anything else
function NovaBot_IsCarried(bot) {
    if (!global.NovaBots || !instance_exists(oLink) || oLink.NovaDoes != NovaPartyDoes.Rides) return false;
    if (bot.frame mod 2 == 0) NovaBot_Press("A");
    return true;
}

// He has fallen, and floats at his friend's side until that one has a moment for him. Then he begins anew, wherever he is
function NovaBot_Floats(bot) {
    if (!global.NovaBots || !instance_exists(oLink) || oLink.NovaDoes != NovaPartyDoes.Floats) return false;
    var friend = NovaParty_Other();
    if (abs(friend.x - oLink.x) > 9) NovaBot_Press(friend.x > oLink.x ? "right" : "left");
    if (abs(friend.y - oLink.y) > 9) NovaBot_Press(friend.y > oLink.y ? "down" : "up");
    bot.inside = undefined;
    bot.path = [];
    bot.goal = [-1, -1];
    bot.target = noone;
    bot.meal = -1;
    bot.calm = 0;
    return true;
}

// Nobody is there who fights with him, and he has hearts enough for two
function NovaBot_CanRaise(bot) {
    if (!global.NovaBots || LinkHealth < 2 || bot.frame - bot.helped < 300) return false;
    var foe = NovaBot_Foe();
    if (foe != noone && foe.FloorLevel == oLink.FloorLevel && point_distance(foe.x, foe.y, oLink.x, oLink.y) < 110) return false;
    with (oLink) return NovaPartyLight_CanRaise();
    return false;
}
function NovaBot_Raises(bot) {
    if (!NovaPartyLight_IsOne(NovaParty_Other()) || bot.age - bot.begins > 200) {
        NovaBot_Say((NovaPartyLight_IsOne(NovaParty_Other()) ? "does not get his friend up, " : "has got his friend up, ") + NovaBot_Where());
        return true;
    }
    if (NovaBot_IsFreeToWalk() && bot.age - bot.begins > 4) NovaBot_Press("A");
    return false;
}

// He only wants to run, and his friend stands right before him. The same button would lift him, and whoever is lifted by accident gets off where the other one can't follow
function NovaBot_WouldLift(bot) {
    if (!global.NovaBots || bot.task == undefined || bot.task[0] != "play" || !instance_exists(oLink)) return false;
    if (!array_contains(bot.keys, "A") || array_contains(bot.before, "A")) return false;
    with (oLink) return NovaPartyFriends_Before(2, 22) != noone;
    return false;
}

// Two people tell each other which doors are open. One that opens for two torches does so for whoever has the lamp, and the other one has only seen it shut.
// True if there is such a door
function NovaBot_Asks(map) {
    if (!global.NovaBots || !NovaParty_IsOn()) return false;
    var before = beyond_party_turn(1 - beyond_party_now()), his = global.NovaBot.map, names = variable_struct_get_names(map.spots), news = "";
    beyond_party_turn(before);
    if (his == undefined || his.level != map.level) return false;
    for (var i = 0; i < array_length(names); i++) {
        var spot = map.spots[$ names[i]], seen = his.spots[$ names[i]];
        if (spot.kind != "door" || seen == undefined || seen.status != DoorStatus.Open || NovaBot_Passes(spot.status) || spot.status == DoorStatus.Exit) continue;
        spot.status = DoorStatus.Open;
        news += (news == "" ? "" : ", ") + "the " + spot.where + " of room " + string(spot.room);
    }
    if (news != "") NovaBot_Say("hears that " + news + " is open now, " + NovaBot_Where());
    return news != "";
}

// A soldier with a ball turns it as long as somebody is near him, and in a passage nobody can stand beside him. One who is alone goes away from the ball, and is followed. Of
// two there is always one near enough. If nothing has come of it twice, both go away, to where he sees them, until he has come out
function NovaBot_LuresOut(bot, foe) {
    if (!global.NovaBots || foe.object_index != oEnemy_Soldier_Mace || !variable_struct_exists(bot.bold, string(real(foe)))) return false;
    var before = beyond_party_now(), room_index = global.CurrentRoomIndex;
    for (var who = 0; who < beyond_party_size(); who++) {
        beyond_party_turn(who);
        if (global.CurrentRoomIndex != room_index) continue;
        var his = global.NovaBot;
        his.lure = {foe: foe, x: foe.x, y: foe.y, until: his.frame + 900, at: undefined, seen: 0};
        his.since = his.age;
        variable_struct_remove(his.bold, string(real(foe)));
        variable_struct_remove(his.bad, string(real(foe)));
    }
    beyond_party_turn(before);
    NovaBot_Say("goes away from " + object_get_name(foe.object_index) + ", so that he comes out, " + NovaBot_Where());
    return true;
}
function NovaBot_Lures(bot, foe) {
    var lure = bot.lure;
    if (lure == undefined) return false;
    if (lure.foe != foe || bot.frame > lure.until || point_distance(foe.x, foe.y, lure.x, lure.y) > 48) {
        NovaBot_Say((lure.foe != foe || bot.frame > lure.until ? "has not got him out, " : "has got him out, ") + NovaBot_Where());
        bot.lure = undefined;
        return false;
    }
    if (lure.at == undefined || bot.frame - lure.seen >= 30) {
        lure.seen = bot.frame;
        lure.at = NovaBot_LurePlace(bot, foe);
        bot.goal = [-1, -1];
    }
    var dx = lure.at[0] - oLink.x, dy = lure.at[1] - oLink.y;
    if (abs(dx) + abs(dy) < 72 && !collision_line(oLink.x, oLink.y - 4, lure.at[0], lure.at[1] - 4, oWall, false, true)) NovaBot_Steer(bot, dx, dy);
    else NovaBot_Walk(bot, lure.at[0] - global.CurrentRoomX, lure.at[1] - global.CurrentRoomY, 2);
    return true;
}
// Out of the reach of his ball, near enough that he follows, and best with nothing between them
function NovaBot_LurePlace(bot, foe) {
    var place = global.Level.Rooms[global.CurrentRoomIndex], list = NovaBot_SpotsList(bot), best = [oLink.x, oLink.y], least = 100000;
    for (var py = place.y + 40; py < place.y + place.height - 24; py += 12) for (var px = place.x + 28; px < place.x + place.width - 24; px += 12) {
        var away = point_distance(px, py, foe.x, foe.y);
        if (away < 60) continue;
        var worth = abs(away - 76) + point_distance(px, py, oLink.x, oLink.y) * 0.2;
        if (worth >= least) continue;
        var free = false;
        with (oLink) free = NovaBot_IsFreePlace(px, py, FloorLevel, list) && NovaBot_IsWithin(px, py, FloorLevel);
        if (!free) continue;
        if (collision_line(foe.x, foe.y, px, py, oWall, false, true)) worth += 90;
        if (worth < least) { least = worth; best = [px, py]; }
    }
    return best;
}

// He finds no way to his friend, who stands on the stairs and waits for him: one of them got off the other one's hands beyond a wall. He does what people do then: he
// steps back into him, and comes in again beside him. Not over the line: only the pages can tell the other program
function NovaBot_StepsBack() {
    if (!global.NovaBots || !NovaParty_IsOn() || NovaBot_IsApart() || beyond_party_now() == 0 || global.NovaParty.parts || NovaParty_Other().NovaWaits == noone) return false;
    NovaBot_Say("steps back and comes in again beside his friend, " + NovaBot_Where());
    global.NovaParty.parts = true;
    global.NovaBotReturns = true;
    return true;
}

function NovaBot_Who() { return beyond_party_size() > 1 ? "HERO " + string(beyond_party_now()) + " " : ""; }

// "as HERO COMMAND …": in the moment of that one. `run` carries a command out. If each of them has a program of his own, only that one knows what he shall press
function NovaBot_As(who, words, run) {
    if (words[3] == "auto" && NovaBot_IsApart() && beyond_party_only() != who) return "hero " + string(who) + ": in the other program";
    var command = [words[0]], before = beyond_party_turn(who), answer = "";
    for (var i = 3; i < array_length(words); i++) array_push(command, words[i]);
    try { answer = run(command); }
    catch (error) { answer = "error: " + (is_struct(error) ? error.message : string(error)); }
    beyond_party_turn(before);
    return "hero " + string(who) + ": " + answer;
}
