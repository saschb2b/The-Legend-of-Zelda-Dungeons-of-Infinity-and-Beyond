// Up to four who play by themselves (NovaBot.gml). "party", or "party 4": so many are there from then on, without a controller, and do what still stands in the list of the first
// one. Each of them has a head of his own. Without that order whoever comes in with a further controller is left alone.

global.NovaBots = 0;       // which of them have one, a bit for each. The first one always has
global.NovaBotReturns = 0; // so many there were before one of them stepped back into his friend. He comes in again beside him
global.NovaBotVisits = {every: 0, most: 0, went: 0}; // each time after so many steps one of them goes home, and comes in again after half as many

function NovaBot_HasHead(who) { return who == 0 || ((global.NovaBots >> who) & 1) != 0; }

function NovaBot_StepAll(frame) {
    NovaMinds_Step(frame);
    for (var who = 1; who < NovaPartyMost; who++) if (!NovaParty_Has(who)) global.NovaBots &= ~(1 << who);
    if (global.NovaBotVisits.every > 0) NovaBot_Visits(frame);
    if (global.NovaBotReturns > beyond_party_size() && NovaBot_Party(global.NovaBot, global.NovaBotReturns)) global.NovaBotReturns = 0;
    if (global.NovaBots == 0) return NovaBot_Step(frame);
    var before = beyond_party_now();
    for (var who = 0; who >= 0; who = beyond_party_next(who)) if (NovaBot_HasHead(who)) {
        beyond_party_turn(who);
        NovaBot_Step(frame);
    }
    beyond_party_turn(before);
}

// People come and go: in whatever the others do just then, one after the other of them goes, never the first one. Dice of the game are left alone
function NovaBot_Visits(frame) {
    var visits = global.NovaBotVisits;
    visits.most = max(visits.most, beyond_party_size());
    if (frame mod visits.every == visits.every div 2 && beyond_party_size() < visits.most) global.NovaBotReturns = visits.most;
    if (frame mod visits.every != 0 || !NovaParty_IsOn() || NovaBot_IsApart()) return;
    var who = 0;
    repeat (1 + visits.went++ mod (beyond_party_size() - 1)) who = beyond_party_next(who);
    var before = beyond_party_turn(who);
    if (!oLink.NovaParts) {
        NovaBot_Say("goes home, " + NovaBot_Where());
        NovaParty_Part(who);
    }
    beyond_party_turn(before);
}

// Whether each of them has a program of his own, and what he presses goes over the line. Both programs think for both of them even then: whoever looks around in the
// world changes which wall is hit first (docs/WORLD.md), so nobody may do that in one of them only. After `net direct` both programs press for both as well
function NovaBot_IsApart() { return beyond_party_apart() && !global.NovaNetDirect; }

// Whether so many are there, each with a head of his own. Whoever comes from a saved adventure plays by himself as well
function NovaBot_Party(bot, count = 2) {
    if (!NovaBot_IsFreeToWalk() || array_length(global.NovaParty.saved) > 0) return false;
    var are_there = true;
    if (count > beyond_party_most()) beyond_party_most(count);
    if (global.NovaNetLets && beyond_party_size() < count) return false; // they come over the line, and he waits for them
    while (are_there && beyond_party_size() < count) are_there = NovaParty_Come(-1) >= 0;
    for (var who = beyond_party_next(0); who >= 0; who = beyond_party_next(who)) if (!NovaBot_HasHead(who)) NovaBot_GiveHead(bot, who);
    return are_there;
}

// Only the first one ends the program
function NovaBot_GiveHead(bot, who) {
    if (global.NovaBots == 0) beyond_party_own("NovaBot", "NovaBotKeys", "NovaBotSword");
    global.NovaBots |= 1 << who;
    var before = beyond_party_turn(who);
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
}

// What the others go for right now
function NovaBot_FriendsFoes() {
    var foes = [], before = beyond_party_now();
    if (global.NovaBots == 0) return foes;
    for (var i = 0; i >= 0; i = beyond_party_next(i)) if (i != before && NovaBot_HasHead(i)) {
        beyond_party_turn(i);
        array_push(foes, global.NovaBot.target);
    }
    beyond_party_turn(before);
    return foes;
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
    var friend = global.NovaParty.heroes[max(oLink.NovaLed, 0)];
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

// Whom he gets up: nobody is there who fights with him, and he has hearts enough for two
function NovaBot_CanRaise(bot) {
    if (!global.NovaBots || LinkHealth < 2 || bot.frame - bot.helped < 300) return false;
    var foe = NovaBot_Foe();
    if (foe != noone && foe.FloorLevel == oLink.FloorLevel && point_distance(foe.x, foe.y, oLink.x, oLink.y) < 110) return false;
    with (oLink) bot.raises = NovaPartyLight_Near();
    return bot.raises != noone;
}
function NovaBot_Raises(bot) {
    if (bot.raises == noone) bot.raises = NovaBot_NearestLight();
    var is_down = NovaParty_PlaceOf(bot.raises) >= 0 && NovaPartyLight_IsOne(bot.raises);
    if (!is_down || bot.age - bot.begins > 200) {
        NovaBot_Say((is_down ? "does not get his friend up, " : "has got his friend up, ") + NovaBot_Where());
        bot.raises = noone;
        return true;
    }
    if (NovaBot_IsFreeToWalk() && bot.age - bot.begins > 4) NovaBot_Press("A");
    return false;
}
function NovaBot_NearestLight() {
    var others = NovaParty_Others(), found = noone, nearest = infinity;
    for (var i = 0; i < array_length(others); i++) {
        var far = point_distance(oLink.x, oLink.y, others[i].x, others[i].y);
        if (!NovaPartyLight_IsOne(others[i]) || far >= nearest) continue;
        found = others[i];
        nearest = far;
    }
    return found;
}

// He only wants to run, and his friend stands right before him. The same button would lift him, and whoever is lifted by accident gets off where the other one can't follow
function NovaBot_WouldLift(bot) {
    if (!global.NovaBots || bot.task == undefined || bot.task[0] != "play" || !instance_exists(oLink)) return false;
    if (!array_contains(bot.keys, "A") || array_contains(bot.before, "A")) return false;
    with (oLink) return NovaPartyFriends_Before(2, 22) != noone;
    return false;
}

// People tell each other which doors are open. One that opens for two torches does so for whoever has the lamp, and the other one has only seen it shut.
// True if there is such a door
function NovaBot_Asks(map) {
    if (!global.NovaBots || !NovaParty_IsOn()) return false;
    var before = beyond_party_now(), maps = [], names = variable_struct_get_names(map.spots), news = "";
    for (var i = 0; i >= 0; i = beyond_party_next(i)) if (i != before && NovaBot_HasHead(i)) {
        beyond_party_turn(i);
        if (global.NovaBot.map != undefined && global.NovaBot.map.level == map.level) array_push(maps, global.NovaBot.map);
    }
    beyond_party_turn(before);
    for (var n = 0; n < array_length(maps); n++) for (var i = 0; i < array_length(names); i++) {
        var spot = map.spots[$ names[i]], seen = maps[n].spots[$ names[i]];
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
    for (var who = 0; who >= 0; who = beyond_party_next(who)) if (NovaBot_HasHead(who)) {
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
    if (!global.NovaBots || !NovaParty_IsOn() || NovaBot_IsApart() || oLink.NovaParts) return false;
    var others = NovaParty_Others(), who = noone;
    for (var i = 0; i < array_length(others); i++) if (others[i].NovaWaits != noone) who = others[i];
    if (who == noone) return false;
    if (beyond_party_now() == 0) return NovaBot_IsFetched(who);
    NovaBot_Say("steps back and comes in again beside his friend, " + NovaBot_Where());
    global.NovaBotReturns = beyond_party_size();
    NovaParty_Part(beyond_party_now());
    return true;
}

// The first one cannot step back. Shut in behind blocks that only his friend can lower, a person calls that friend. Nobody hears him here, so the stage brings him there
function NovaBot_IsFetched(friend) {
    NovaBot_Say("is brought to his friend, who waits for him, " + NovaBot_Where());
    oNovaStage.GoRoom(string(NovaParty_RoomOf(NovaParty_PlaceOf(friend))));
    return true;
}

function NovaBot_Who() { return beyond_party_size() > 1 ? "HERO " + string(beyond_party_now()) + " " : ""; }

// "as HERO COMMAND …": in the moment of that one. `run` carries a command out
function NovaBot_As(who, words, run) {
    var command = [words[0]], before = beyond_party_turn(who), answer = "";
    for (var i = 3; i < array_length(words); i++) array_push(command, words[i]);
    try { answer = run(command); }
    catch (error) { answer = "error: " + (is_struct(error) ? error.message : string(error)); }
    beyond_party_turn(before);
    return "hero " + string(who) + ": " + answer;
}
