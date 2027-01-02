// By default heroes who are together share one picture. Each picture has its own part of the screen.
//
// Together the picture is the usual one, with its camera in the middle between them. What there is to know about each of them stands in his corner of it
// (NovaPartyStatus.gml). Whoever is alone in his picture has everything that a window of this shape has. Whenever they part or meet the pictures slide apart along seams of
// light and close again, without a cut (engine/library/window_parts.h).
//
// Apart are those who are in different rooms or far from each other in a large one, and whoever has a page open: it lies in his part, and the others play on.
// Through a door they keep their picture if one follows the other. It waits for him, and then it goes with all of them.
//
// The engine draws one part after the other (engine/app/split.h). Before that it calls NovaPartySight_Look, and NovaPartySight_Under for what lies below them. In each part
// comes NovaPartySight_OverPart for what stands there, and as soon as all are ready NovaPartySight_Over for what lies over them.

#macro NovaPartyWide 208     // pixels of the game between two heroes who still have one picture in a large room, across and down
#macro NovaPartyHigh 140
#macro NovaPartyLow 210      // the last row of the picture in which somebody stands as long as the room goes on below it
#macro NovaPartyNear 0.85    // so much nearer they have to be before they get one again
#macro NovaPartyRest 12      // and for so many steps
#macro NovaPartyTogether 60  // or for so many if there are more than two: they walk through a door one after the other, and it opens and closes once for all of them
#macro NovaPartyCalm 90      // For so many steps after a picture has begun to open or to close all that can wait becomes one change
#macro NovaPartyPace 1.5     // pixels that one of them walks in a step
#macro NovaPartyDoorway 20   // so near somebody is who is about to follow through a door
#macro NovaPartyKnock 3000   // milliseconds: so long a line says that all places are taken
#macro NovaPartyMarked 1800  // milliseconds: so long each of them has his sign over his head then

global.NovaSight = undefined;

// `groups`: who is in one picture, a bit for each of them, and `pictures` where its eye is (NovaPartySight_NewPicture). `moves`: they are on their way from one division of the screen to the next one,
// and `done` how much of that is behind them, 0 to 1. `parts`: the parts of the screen that there are now, and `goals` and `starts` where each picture is after this way and where it was before.
// `over`: who has walked into what another picture shows since the last one, a bit for each, and `calm`: for so many steps more everything waits that can.
// `heroes`: what each of them has for himself (NovaPartySight_NewHero). `size`: the window for which the engine knows all that. `waits`, `since` and `spot`: the word for whoever waits on a
// device of his own
function NovaPartySight_New() {
    var heroes = [], crystals = [];
    repeat (NovaPartyMost) {
        array_push(heroes, NovaPartySight_NewHero());
        array_push(crystals, NovaUI_NewMotion());
    }
    return {motion: NovaUI_NewMotion(), time: current_time, groups: [], pictures: [], moves: false, done: 1, parts: [], goals: [], starts: [], heroes: heroes, size: undefined,
        crystals: crystals, waits: NovaUI_NewMotion(), since: current_time, spot: NovaThing_NewSpot(), over: 0, calm: 0};
}

// `eye`: so far beside his camera his picture is, and beside the end of his way through a door, and `from` where that was when he last changed to another one, with his way from there.
// `rests`: for so many steps he still has another picture than this one of his friends. `one`: since when he has been in this one, and `under` whether a door hides him. `window`: how
// large the one was that the engine heard of last
function NovaPartySight_NewHero() {
    return {eye: [0, 0, 0, 0], from: [0, 0, 0, 0], motion: {part: 1, time: current_time}, rests: array_create(NovaPartyMost, 0), one: current_time, under: NovaUI_NewMotion(), window: undefined};
}

// Of those who share one. `place`: where its eye is, `lag`: so far behind the first one on his way through a door, and `aside`: so far beside him when that began. `led`: whose eye it is
// while all others are lights, or -1, and `drift`: so far it still is from there. `old`: who has been in it before somebody came or went without a way, and `turned` when that was
function NovaPartySight_NewPicture() { return {place: undefined, lag: 0, aside: undefined, led: -1, drift: [0, 0], fresh: false, old: 0, turned: 0}; }

// Whose bits these are, from the first one on
function NovaPartySight_Of(bits) {
    var who = [];
    for (var i = 0; i < NovaPartyMost; i++) if ((bits >> i) & 1) array_push(who, i);
    return who;
}
function NovaPartySight_IsShared(bits) { return (bits & (bits - 1)) != 0; }

// The part of the screen in which this one is, or undefined
function NovaPartySight_PartOf(who) {
    var parts = global.NovaSight == undefined ? [] : global.NovaSight.parts;
    for (var i = 0; i < array_length(parts); i++) if ((parts[i].heroes >> who) & 1) return parts[i];
    return undefined;
}

// Whether the hero of this moment shares his picture with somebody. Then there are no panels that he could open. Each on a device of his own has all of the window, and
// that says the same on all of them
function NovaPartySight_IsCommon() {
    if (!NovaParty_IsOn() || NovaPartySight_IsHome()) return false;
    var part = beyond_party_apart() ? undefined : NovaPartySight_PartOf(beyond_party_now());
    return part == undefined || NovaPartySight_IsShared(part.heroes);
}

// Whether the light of this one has gone into the first one (NovaParty_GoHome), and whether those of all others have, who sees what he would see alone then
function NovaPartySight_HasGoneHome(who) { return who > 0 && global.NovaParty.heroes[who].NovaHome >= NovaPartyHome; }
function NovaPartySight_IsHome() {
    for (var i = beyond_party_next(0); i >= 0; i = beyond_party_next(i)) if (!NovaPartySight_HasGoneHome(i)) return false;
    return NovaParty_IsOn();
}

// This one is gone
function NovaPartySight_Forget(sight, who) {
    sight.heroes[who] = NovaPartySight_NewHero();
    sight.crystals[who] = NovaUI_NewMotion();
    for (var i = 0; i < NovaPartyMost; i++) sight.heroes[i].rests[who] = 0;
}

// Whether he has a page open. It lies in his part
function NovaPartySight_Reads() { return instance_exists(oInventory) || instance_exists(oMap) || instance_exists(oMenu_Game) || instance_exists(oChessBoard) || global.ArcadeVP_Show; }

// How much of what belongs to somebody who is alone in his picture is there now. It goes before the picture has another place or shape, and comes when it is there
function NovaPartySight_Own() {
    if (!NovaParty_IsOn() || global.NovaSight == undefined || NovaPartySight_IsHome()) return 1;
    var sight = global.NovaSight, part = beyond_party_only() < 0 ? NovaPartySight_PartOf(beyond_party_now()) : undefined;
    if (part == undefined) return 0;
    if (!sight.moves || part.still) {
        var group = NovaPartySight_FindGroup(sight.groups, beyond_party_now()), picture = group < 0 ? undefined : sight.pictures[group];
        if (picture == undefined || picture.old == 0) return !NovaPartySight_IsShared(part.heroes);
        var turned = NovaPartySight_Turned(picture);
        return NovaPartySight_IsShared(picture.old) ? (NovaPartySight_IsShared(part.heroes) ? 0 : turned[1]) : (NovaPartySight_IsShared(part.heroes) ? turned[0] : 1);
    }
    return max(NovaPartySight_IsShared(part.before) ? 0 : clamp(1 - sight.done * 2.5, 0, 1), NovaPartySight_IsShared(part.after) ? 0 : clamp(sight.done * 2.5 - 1.5, 0, 1));
}

// If somebody has come into a picture or gone from it without a way, what stands in it for those who were there goes first, and then what stands there for those who are comes. How much
// there is of both
function NovaPartySight_Turned(picture) {
    var part = picture.old == 0 ? 1 : clamp((current_time - picture.turned) * 0.06 / NovaPartySteps, 0, 1);
    return [clamp(1 - part * 2, 0, 1), clamp(part * 2 - 1, 0, 1)];
}

// Before each picture, in the moment of the first one
function NovaPartySight_Look() {
    if (global.NovaSight == undefined) global.NovaSight = NovaPartySight_New();
    var sight = global.NovaSight, last = sight.time, passed = clamp((current_time - last) * 0.06, 0, 6);
    sight.time = current_time;
    NovaPartySight_Fit(sight);
    if (beyond_party_only() >= 0) return NovaPartySight_LookAlone(sight, beyond_party_only(), passed);
    var heroes = NovaPartySight_Ask();
    NovaPartySight_Divide(sight, heroes, NovaPartySight_Group(sight, heroes, passed), last);
    if (!sight.moves && array_length(beyond_party_left_over()) == 0) NovaPartyMap_Free();
    NovaPartySight_MoveEyes(sight, heroes, passed);
    NovaPartyLight_Share();
    NovaPartyLight_Shine();
}

// Each of them has a device of his own, and this one shows the picture of `only`: in all of the window and with his own camera, wherever his friends are. What stands
// beside it is that of a picture for all. Two pages are for all of them, but only one has them: that of the tent, and the end of the adventure
function NovaPartySight_LookAlone(sight, only, passed) {
    var before = beyond_party_now(), rooms = array_create(NovaPartyMost, -1), whose = only;
    for (var i = 0; i >= 0; i = beyond_party_next(i)) {
        beyond_party_turn(i);
        beyond_party_eye(0, 0, 0, 0);
        rooms[i] = global.CurrentRoomIndex;
        if (NovaPartySight_IsUnderDoor()) sight.heroes[i].one += passed / 0.06; // see NovaPartySight_DrawSign
        if (instance_exists(oLinkDeath) || instance_exists(oSave)) whose = i;
    }
    beyond_party_turn(before);
    for (var i = 0; i >= 0; i = beyond_party_next(i)) {
        var is_here = rooms[i] == rooms[only], was_here = array_length(sight.groups) > 0 && ((sight.groups[0] >> i) & 1);
        if (!is_here || was_here || i == only) continue;
        sight.heroes[i].one = current_time;
        sight.heroes[only].one = current_time;
    }
    sight.groups = [0];
    for (var i = 0; i >= 0; i = beyond_party_next(i)) if (rooms[i] == rooms[only]) sight.groups[0] |= 1 << i;
    beyond_party_divide([1 << whose], [whose]);
    NovaPartySight_ReadParts(sight);
    NovaPartySight_Tell(sight, whose, display_get_gui_width(), display_get_gui_height());
    NovaPartyLight_Share();
    NovaPartyLight_Shine();
}

// ---- Who is together

// What each of them does, by his place
function NovaPartySight_Ask() {
    static sees = [0, 0, 0, 0];
    var heroes = array_create(NovaPartyMost, undefined), before = beyond_party_now();
    for (var i = 0; i >= 0; i = beyond_party_next(i)) {
        beyond_party_turn(i);
        heroes[i] = {room: global.CurrentRoomIndex, place: global.CurrentRoom, x: oLink.x, y: oLink.y, camera: [oCamera.X, oCamera.Y], speed: oCamera.MoveSpeed, way: NovaPartySight_Way(),
            told: NovaPartyScene_IsTold(), floats: oLink.NovaDoes == NovaPartyDoes.Floats && oLink.NovaLeaves != 1, friend: oLink.NovaDoes == NovaPartyDoes.Floats ? oLink.NovaLed : -1, parts: oLink.NovaParts, reads: NovaPartySight_Reads(), game: NovaPlay_Sees(sees[i]),
            dark: global.FadeIn || global.FadeOut || global.RoomFadeBlackOut || global.MosaicDo, under: NovaPartySight_IsUnderDoor()};
        sees[@ i] = heroes[i].game;
    }
    beyond_party_turn(before);
    return heroes;
}

// His way through a door, or undefined: to which room, in which direction, and how many pixels of it his camera has behind it and before it, and steps
function NovaPartySight_Way() {
    if (oCamera.RoomTransition == NONE || global.TransitionRoomIndex == -1) return undefined;
    var across = oCamera.TransitionEndX - oCamera.X, down = oCamera.TransitionEndY - oCamera.Y, whole = across != 0 ? 256 : 240, left = abs(across) + abs(down);
    return {to: global.TransitionRoomIndex, across: sign(across), down: sign(down), whole: whole, gone: max(whole - left, 0), steps: left / oCamera.MoveSpeed, end_x: oCamera.TransitionEndX, end_y: oCamera.TransitionEndY};
}

// Whether a door is over him, so that he can't be seen
function NovaPartySight_IsUnderDoor() { return oCamera.RoomTransition != NONE || (instance_exists(oLink) && oLink.InDoorPassage != 0); }

// The pictures that there should be now, as a bit for each hero in them. In one everybody is with everybody else. Those who have shared one do so as long as they can, a light is
// always with its friend, and somebody whose light has gone home is in none
function NovaPartySight_Group(sight, heroes, passed) {
    var apart = [], stands = [], lights = [], everybody = 0;
    sight.over = 0;
    sight.calm = max(sight.calm - passed, 0);
    repeat (NovaPartyMost) array_push(apart, array_create(NovaPartyMost, false));
    for (var i = 0; i >= 0; i = beyond_party_next(i)) {
        if (NovaPartySight_HasGoneHome(i)) continue;
        array_push(heroes[i].floats && NovaParty_Has(heroes[i].friend) && !heroes[heroes[i].friend].floats ? lights : stands, i);
        everybody |= 1 << i;
    }
    if (global.NovaParty.sleeps) return [everybody]; // the page about it is for all of them
    // A story is for everyone. At a shared game the players and nearby spectators see the same table.
    // Keep the delay for distance and doors out of these reunions when only the setting kept the views apart.
    var split = global.NovaAlwaysSplit && NovaPartySight_Teller(heroes, stands) == undefined;
    for (var n = 0; n < array_length(stands); n++) for (var m = 0; m < n; m++) {
        var a = stands[m], b = stands[n], game = heroes[a].game;
        var separate = split && (game == 0 || abs(game) != abs(heroes[b].game));
        var is_apart = separate || NovaPartySight_RestApart(sight, heroes, a, b, passed, NovaPartySight_AreApart(heroes[a], heroes[b], NovaPartySight_WereApart(sight, a, b)));
        apart[b][a] = is_apart;
        apart[a][b] = is_apart;
    }
    var groups = [], from = []; // and from which of the pictures that there were each of them goes on, or -1
    for (var g = 0; g < array_length(sight.groups); g++) {
        var first = array_length(groups);
        for (var n = 0; n < array_length(stands); n++) if ((sight.groups[g] >> stands[n]) & 1) NovaPartySight_PutIn(groups, first, stands[n], apart);
        while (array_length(from) < array_length(groups)) array_push(from, g);
    }
    if (!split && beyond_party_size() > 2) NovaPartySight_GoOver(sight, heroes, groups, from);
    for (var n = 0; n < array_length(stands); n++) if (NovaPartySight_FindGroup(groups, stands[n]) < 0) {
        array_push(groups, 1 << stands[n]);
        array_push(from, -1);
    }
    for (var n = 1; n < array_length(groups); n++) for (var m = 0; m < n; m++) {
        if (!NovaPartySight_Fit2(groups[m], groups[n], apart)) continue;
        if (sight.calm > 0 && from[m] >= 0 && from[n] >= 0 && !NovaPartySight_CannotWait(heroes, groups[m] | groups[n])) continue;
        groups[m] |= groups[n];
        array_delete(groups, n, 1);
        array_delete(from, n, 1);
        n = 0; // from the beginning
        break;
    }
    for (var n = 0; n < array_length(lights); n++) {
        var who = lights[n], friend = heroes[who].friend, with_friend = !NovaPartySight_RestApart(sight, heroes, who, friend, passed, heroes[who].reads || heroes[friend].reads);
        var group = with_friend ? NovaPartySight_FindGroup(groups, friend) : -1, was = NovaPartySight_FindGroup(sight.groups, who);
        if (group < 0) {
            array_push(groups, 1 << who);
            array_push(from, was);
            continue;
        }
        groups[group] |= 1 << who;
        if (was >= 0 && from[group] != was && array_contains(from, was)) sight.over |= 1 << who; // others stay in his
    }
    array_sort(groups, function(one, other_one) { return (one & -one) - (other_one & -other_one); });
    return groups;
}

// Whoever leaves his picture to others needs no new one if another one that is there shows the place where he goes: from then on he is in that. And on the way through a door he sees
// nothing yet. So if a picture has opened or closed just now his own waits, until he is nearly there
function NovaPartySight_GoOver(sight, heroes, groups, from) {
    for (var n = array_length(groups) - 1; n >= 0; n--) {
        var stays = -1, to = -1;
        for (var m = 0; m < array_length(groups); m++) if (m != n) {
            if (from[m] == from[n]) stays = m;
            else if (to < 0 && NovaPartySight_Shows(heroes, groups[m], groups[n])) to = m;
        }
        if (stays < 0) continue;
        if (to >= 0) sight.over |= groups[n];
        else if (sight.calm > 0 && NovaPartySight_IsUnderWay(heroes, groups[n])) to = stays;
        else continue;
        groups[to] |= groups[n];
        array_delete(groups, n, 1);
        array_delete(from, n, 1);
    }
}

// Whether all of these can be seen in this picture, together with those who are in it, as soon as everybody is through his door
function NovaPartySight_Shows(heroes, picture, who) {
    var there = NovaPartySight_Of(picture), come = NovaPartySight_Of(who);
    for (var i = 0; i < array_length(there); i++) for (var j = 0; j < array_length(come); j++) {
        var one = heroes[there[i]], other_one = heroes[come[j]], to = NovaPartySight_End(one), other_to = NovaPartySight_End(other_one);
        if (one.reads || other_one.reads || one.told || other_one.told || one.dark || other_one.dark) return false;
        if (to.room != other_to.room || NovaPartySight_AreFar(to, other_to, NovaPartyNear)) return false;
    }
    return true;
}

// Where he is, or where he is going to be at the end of his way through a door
function NovaPartySight_End(hero) {
    var way = hero.way;
    if (way == undefined) return hero;
    return {room: way.to, place: global.Level.Rooms[way.to], x: clamp(hero.x, way.end_x + 24, way.end_x + CAM_W - 24), y: clamp(hero.y, way.end_y + 24, way.end_y + CAM_H - 24)};
}

function NovaPartySight_IsUnderWay(heroes, who) {
    var there = NovaPartySight_Of(who);
    for (var n = 0; n < array_length(there); n++) if (heroes[there[n]].way == undefined || heroes[there[n]].way.steps <= NovaPartySteps) return false;
    return true;
}

// Whoever goes home closes his picture at once, and so does what is told to all of them
function NovaPartySight_CannotWait(heroes, who) {
    var there = NovaPartySight_Of(who);
    for (var n = 0; n < array_length(there); n++) if (heroes[there[n]].parts || heroes[there[n]].told) return true;
    return false;
}

// Into the first of these pictures in which he can be with everybody, or into a new one
function NovaPartySight_PutIn(groups, first, who, apart) {
    for (var g = first; g < array_length(groups); g++) if (NovaPartySight_Fit2(groups[g], 1 << who, apart)) {
        groups[g] |= 1 << who;
        return;
    }
    array_push(groups, 1 << who);
}

function NovaPartySight_Fit2(one, other_one, apart) {
    var mine = NovaPartySight_Of(one), theirs = NovaPartySight_Of(other_one);
    for (var i = 0; i < array_length(mine); i++) for (var j = 0; j < array_length(theirs); j++) if (apart[mine[i]][theirs[j]]) return false;
    return true;
}

function NovaPartySight_FindGroup(groups, who) {
    for (var g = 0; g < array_length(groups); g++) if ((groups[g] >> who) & 1) return g;
    return -1;
}

function NovaPartySight_WereApart(sight, one, other_one) {
    var first = NovaPartySight_FindGroup(sight.groups, one), second = NovaPartySight_FindGroup(sight.groups, other_one);
    return first >= 0 && second >= 0 && first != second;
}

// Two who could be in one picture again keep their own for a moment, so that it doesn't open and close all the time. Not if one of them goes home
function NovaPartySight_RestApart(sight, heroes, one, other_one, passed, is_apart) {
    var first = min(one, other_one), second = max(one, other_one), rests = sight.heroes[first].rests;
    if (is_apart) rests[second] = heroes[one].parts || heroes[other_one].parts ? 0 : (beyond_party_size() > 2 ? NovaPartyTogether : NovaPartyRest);
    else if (beyond_party_size() > 2 && (heroes[one].told || heroes[other_one].told)) rests[second] = 0;
    else if (rests[second] > 0) {
        rests[second] -= passed;
        return NovaPartySight_WereApart(sight, one, other_one);
    }
    return is_apart;
}

function NovaPartySight_AreApart(one, other_one, were_apart) {
    if (one.reads || other_one.reads) return true;
    if (one.told || other_one.told) return one.room != other_one.room;
    if ((one.game > 0 || other_one.game > 0) && abs(one.game) != abs(other_one.game)) return true; // whoever plays sees his game from near
    if (one.dark != other_one.dark) return true;
    if (one.way != undefined || other_one.way != undefined) return were_apart || NovaPartySight_DoorParts(one, other_one);
    return one.room != other_one.room || NovaPartySight_AreFar(one, other_one, were_apart ? NovaPartyNear : 1);
}

// Whether they are too far from each other for one picture. In a room that is no larger than that they never are
function NovaPartySight_AreFar(one, other_one, near) {
    var place = one.place, across = abs(one.x - other_one.x), down = abs(one.y - other_one.y);
    return (place.width > CAM_W && across > NovaPartyWide * near) || (place.height > 256 && down > NovaPartyHigh * near);
}

// Whoever goes through a door can do nothing for a second, and sees nothing yet of what is behind it. For so long his friend may follow him, and both of them
// keep their picture. It opens as soon as he can't come along any more
function NovaPartySight_DoorParts(one, other_one) {
    if (one.way != undefined && other_one.way != undefined) return one.way.to != other_one.way.to;
    var goes = one.way != undefined ? one : other_one, stays = one.way != undefined ? other_one : one;
    if (goes.way.to == stays.room) return false; // he is the one who follows
    if (goes.room != stays.room) return true;
    return point_distance(goes.x, goes.y, stays.x, stays.y) > NovaPartyDoorway + max(goes.way.steps - NovaPartySteps, 0) * NovaPartyPace;
}

// ---- The parts of the screen

// The engine hears how this window can be divided, and where the picture of the game lies in each of its parts then
function NovaPartySight_Fit(sight) {
    var width = display_get_gui_width(), height = display_get_gui_height(), size = [width, height, global.NovaSquarePixels, global.NovaIntegerScale], stages = [];
    if (sight.size != undefined && array_equals(size, sight.size) && array_equals(beyond_party_window(), [width, height])) return;
    sight.size = size;
    for (var pictures = 1; pictures <= NovaPartyMost; pictures++) {
        var cells = beyond_party_cells(width, height, pictures), mine = [];
        for (var i = 0; i < array_length(cells); i++) {
            var stage = NovaLayout_StageIn(cells[i][2], cells[i][3]);
            array_push(mine, [stage.x, stage.y, stage.w, stage.h]);
        }
        array_push(stages, mine);
    }
    beyond_party_window(width, height, stages);
    sight.moves = false;
    sight.done = 1;
}

// From now on these are together. If somebody has to go somewhere for it a way begins, which takes a third of a second. A picture is drawn in the moment of the first one in it who
// is no light. If there are more than two that is whoever it has been before, so nobody else's eye takes its place because somebody comes in. `last`: when the last picture was
function NovaPartySight_Divide(sight, heroes, groups, last) {
    var leads = [], others = [], lights = [], several = beyond_party_size() > 2;
    for (var i = 0; i >= 0; i = beyond_party_next(i)) array_push(heroes[i].floats ? lights : (several && !NovaPartySight_Leads(sight, i) ? others : leads), i);
    var goals = beyond_party_goals(), goes = beyond_party_divide(groups, array_concat(leads, others, lights), sight.over);
    if (!array_equals(groups, sight.groups)) NovaPartySight_Change(sight, groups, goes, last);
    if (goes) {
        sight.starts = sight.moves ? [] : goals; // on a way that is not over nothing of it is there yet
        sight.moves = true;
        sight.motion = {part: 0, time: last};
        if (several) sight.calm = NovaPartyCalm;
    }
    if (sight.moves) {
        sight.done = NovaUI_Move(sight.motion, true, NovaPartySteps);
        beyond_party_way(sight.done);
        if (sight.done >= 1) {
            sight.moves = false;
        }
    }
    for (var g = 0; !sight.moves && g < array_length(sight.pictures); g++) if (sight.pictures[g].fresh) {
        var who = NovaPartySight_Of(groups[g]);
        for (var n = 0; n < array_length(who); n++) sight.heroes[who[n]].one = current_time;
        sight.pictures[g].fresh = false;
    }
    sight.goals = beyond_party_goals();
    NovaPartySight_ReadParts(sight);
    // The view asks how large the room is shown and where, and the script that draws it only says so afterwards. So the first picture in another window hears it before
    for (var g = 0; g < array_length(sight.goals); g++) {
        var goal = sight.goals[g], who = NovaPartySight_Of(goal[0]);
        for (var n = 0; n < array_length(who); n++) {
            if (sight.moves) sight.heroes[who[n]].window = undefined;
            else NovaPartySight_Tell(sight, who[n], goal[3], goal[4]);
        }
    }
}

// Whether the picture in which he is has been drawn in his moment
function NovaPartySight_Leads(sight, who) {
    for (var i = 0; i < array_length(sight.parts); i++) if (sight.parts[i].lead == who) return !((sight.over >> who) & 1);
    return false;
}

// Whoever is in another picture than before goes there from where his eye is. If nobody has to go anywhere, because somebody has only come or gone in it, the picture itself goes on
function NovaPartySight_Change(sight, groups, goes, last) {
    var pictures = [];
    for (var g = 0; g < array_length(groups); g++) {
        var who = NovaPartySight_Of(groups[g]), same = NovaPartySight_FindSame(sight, groups[g]), before = same;
        for (var n = 0; before < 0 && !goes && n < array_length(who); n++) before = NovaPartySight_FindGroup(sight.groups, who[n]);
        var picture = before < 0 ? NovaPartySight_NewPicture() : sight.pictures[before];
        picture.fresh = same < 0 && array_length(who) > 1;
        for (var n = 0; n < array_length(sight.groups); n++) if ((sight.groups[n] & groups[g]) == groups[g]) picture.fresh = false; // somebody has only gone
        array_push(pictures, picture);
        if (same >= 0 && groups[g] != sight.groups[same]) NovaPartySight_Turn(sight, picture, sight.groups[same], groups[g], last);
        for (var n = 0; same < 0 && goes && n < array_length(who); n++) {
            var hero = sight.heroes[who[n]];
            hero.from = hero.eye;
            hero.motion = {part: 0, time: last};
        }
    }
    sight.pictures = pictures;
    sight.groups = groups;
}

// The picture that these have had before, or -1: the one that is the same but for those who have gone over
function NovaPartySight_FindSame(sight, group) {
    if (sight.over == 0) return array_get_index(sight.groups, group);
    for (var g = 0; g < array_length(sight.groups); g++) if ((group & ~sight.over) != 0 && (sight.groups[g] & ~sight.over) == (group & ~sight.over)) return g;
    return -1;
}

// Others are in this picture from now on, and nothing moves for it. Whoever has come has his sign over his head, and if only one is left it goes to his own camera
function NovaPartySight_Turn(sight, picture, old, group, last) {
    var who = NovaPartySight_Of(group);
    picture.old = old;
    picture.turned = last;
    for (var n = 0; n < array_length(who); n++) {
        var hero = sight.heroes[who[n]], comes = (sight.over >> who[n]) & 1;
        if (comes) hero.one = current_time;
        if (comes || array_length(who) > 1) continue;
        hero.from = hero.eye;
        hero.motion = {part: 0, time: last};
    }
}

// `before` and `after`: who is in one picture with them before this way and after it. `still`: it stays where it is. `x` and `y`: its corner in the window, and `stage` where the picture of
// the game lies in it
function NovaPartySight_ReadParts(sight) {
    sight.parts = [];
    for (var n = 0; true; n++) {
        var part = beyond_party_part(n);
        if (part == undefined) return;
        array_push(sight.parts, {lead: part[0], heroes: part[1], before: part[2], after: part[3], x: part[4], y: part[5], width: part[6], height: part[7], stage: [part[8], part[9], part[10], part[11]],
            still: part[12] && part[1] == part[2] && part[1] == part[3]});
    }
}

function NovaPartySight_Tell(sight, who, width, height) {
    var hero = sight.heroes[who], before = beyond_party_turn(who);
    if (hero.window == undefined || !array_equals(hero.window, [width, height])) {
        hero.window = [width, height];
        var stage = NovaLayout_StageIn(width, height);
        with (oRender) {
            NovaShownWidth = stage.w;
            NovaShownHeight = stage.h;
            NovaShownLeft = stage.x;
            NovaShownTop = stage.y;
        }
    }
    beyond_party_turn(before);
}

// ---- Their eyes

// Where the camera is that has all of these in its picture: like that of one hero who stands in the middle between them, and low enough for the lowest one
function NovaPartySight_Between(heroes, who) {
    var place = heroes[who[0]].place, left = heroes[who[0]].x, right = left, top = heroes[who[0]].y, low = top;
    for (var n = 1; n < array_length(who); n++) {
        var hero = beyond_party_size() > 2 ? NovaPartySight_End(heroes[who[n]]) : heroes[who[n]]; // he comes in there
        left = min(left, hero.x);
        right = max(right, hero.x);
        top = min(top, hero.y);
        low = max(low, hero.y);
    }
    var x = (left + right) / 2 - CAM_W / 2, y = max((top + low) / 2 - CAM_H / 2 - 22, low - NovaPartyLow);
    return [clamp(x, place.x, max(place.x, place.x + place.width - CAM_W)), clamp(y, place.y, max(place.y, place.y + place.height - 16 - CAM_H))];
}

// With whom of these something goes on that is told to all, or undefined. It is made for the picture of one hero, so that is where they all look then, however far away the others stand
function NovaPartySight_Teller(heroes, who) {
    for (var n = 0; n < array_length(who); n++) if (heroes[who[n]].told) return heroes[who[n]];
    return undefined;
}

// So far it goes in this picture, never faster than one can follow
function NovaPartySight_Glide(far, passed) {
    var most = max(4, abs(far) / 8) * passed;
    return clamp(far, -most, most);
}

// The eye that all of these share goes there. If all but one are lights it is the eye of that one, and goes with him wherever he is
function NovaPartySight_MoveTogether(picture, heroes, who, passed) {
    var stands = [];
    for (var n = 0; n < array_length(who); n++) if (!heroes[who[n]].floats) array_push(stands, who[n]);
    if (beyond_party_size() > 2) stands = NovaPartySight_WhoIsThere(heroes, stands);
    if (array_length(stands) < 2) {
        var led = array_length(stands) > 0 ? stands[0] : who[0], eye = heroes[led].camera;
        if (led != picture.led) picture.drift = picture.place == undefined ? [0, 0] : [picture.place[0] - eye[0], picture.place[1] - eye[1]];
        for (var i = 0; i < 2; i++) picture.drift[i] -= NovaPartySight_Glide(picture.drift[i], passed);
        picture.led = led;
        picture.place = [eye[0] + picture.drift[0], eye[1] + picture.drift[1]];
        picture.aside = undefined;
        picture.lag = 0;
        return led;
    }
    picture.led = -1;
    var first = heroes[stands[0]], way = first.way;
    if (way == undefined) {
        var teller = NovaPartySight_Teller(heroes, stands), to = teller == undefined ? NovaPartySight_Between(heroes, stands) : [teller.camera[0], teller.camera[1]];
        picture.aside = undefined;
        picture.lag = 0;
        if (picture.place == undefined || point_distance(picture.place[0], picture.place[1], to[0], to[1]) > NovaPartyWide) picture.place = to;
        for (var i = 0; i < 2; i++) picture.place[i] += NovaPartySight_Glide(to[i] - picture.place[i], passed);
        return stands[0];
    }
    // Through a door it goes with the first one, twice as fast until it has reached him. As long as one of the others is still in the old room it waits
    var from = [first.camera[0] - way.across * way.gone, first.camera[1] - way.down * way.gone], waits = false;
    for (var n = 1; n < array_length(stands); n++) if (heroes[stands[n]].way == undefined && heroes[stands[n]].room == first.room) waits = true;
    if (picture.aside == undefined) picture.aside = picture.place == undefined ? [0, 0] : [picture.place[0] - from[0], picture.place[1] - from[1]];
    picture.lag = waits ? way.gone : max(picture.lag - first.speed * passed, 0);
    var gone = way.gone - picture.lag, rest = 1 - gone / way.whole;
    picture.place = [from[0] + way.across * gone + picture.aside[0] * rest, from[1] + way.down * gone + picture.aside[1] * rest];
    return stands[0];
}

// Of more than two the eye doesn't go with whoever leaves the others for another room, and whoever comes through a door comes to those who are there
function NovaPartySight_WhoIsThere(heroes, stands) {
    var there = [], come = [];
    for (var n = 0; n < array_length(stands); n++) if (heroes[stands[n]].way == undefined) array_push(there, stands[n]);
    if (array_length(there) == 0) return stands;
    for (var n = 0; n < array_length(stands); n++) if (heroes[stands[n]].way != undefined && heroes[stands[n]].way.to == heroes[there[0]].room) array_push(come, stands[n]);
    return array_concat(there, come);
}

// So far beside his camera it is, and beside the end of his way
function NovaPartySight_Beside(picture, hero, is_first) {
    var across = picture.place[0] - hero.camera[0], down = picture.place[1] - hero.camera[1], way = hero.way;
    if (way == undefined) return [across, down, across, down];
    var behind = is_first ? picture.lag : clamp(-across * way.across - down * way.down, 0, way.gone);
    return [across, down, across + way.across * behind, down + way.down * behind];
}

// Together the eye of each of them is where that of all is, alone at his own camera. Whoever changes to another picture goes there from where his eye is
function NovaPartySight_MoveEyes(sight, heroes, passed) {
    var before = beyond_party_now();
    for (var g = 0; g < array_length(sight.groups); g++) {
        var who = NovaPartySight_Of(sight.groups[g]), picture = sight.pictures[g], is_shared = array_length(who) > 1, first = is_shared ? NovaPartySight_MoveTogether(picture, heroes, who, passed) : who[0];
        if (!is_shared) {
            var eye = sight.heroes[first].eye;
            picture.place = beyond_party_size() > 2 ? [heroes[first].camera[0] + eye[0], heroes[first].camera[1] + eye[1]] : undefined;
            picture.led = -1;
        }
        for (var n = 0; n < array_length(who); n++) {
            var i = who[n], mine = sight.heroes[i], done = NovaUI_Move(mine.motion, true, NovaPartySteps);
            if (heroes[i].under) mine.one += passed / 0.06; // see NovaPartySight_DrawSign
            var to = is_shared ? NovaPartySight_Beside(picture, heroes[i], i == first) : [0, 0, 0, 0], at = array_create(4, 0);
            for (var k = 0; k < 4; k++) at[k] = lerp(mine.from[k], to[k], done);
            mine.eye = at;
            beyond_party_turn(i);
            beyond_party_eye(at[0], at[1], at[2], at[3]);
        }
    }
    beyond_party_turn(before);
}

// ---- What stands in the pictures and over them

// The layout of the part that is drawn now: what stands at a thing in the room goes with the picture on its way
function NovaPartySight_Place(layout) {
    var part = NovaParty_IsOn() && global.NovaSight != undefined && global.NovaSight.moves ? NovaPartySight_PartOf(beyond_party_now()) : undefined;
    if (part == undefined) return;
    layout.world_left = part.stage[0];
    layout.world_top = part.stage[1];
    layout.world_width = part.stage[2];
    layout.world_height = part.stage[3];
    layout.world_x = part.stage[2] / 256;
    layout.world_y = part.stage[3] / 224;
}

// Words stand in the middle of his side: that is a half of a picture for several, and on the way from there all of his own. `who` is whose side it is in the picture that `bits` share.
// If somebody else there speaks as well they share it, and each of them has the upper or the lower half
function NovaPartySight_DrawWords(layout, who = -1, bits = 0) {
    if (!NovaParty_IsOn() || NovaPartySight_IsHome() || (who >= 0 && NovaPartyScene_IsTold())) return NovaMessage_Draw(layout); // those that are for all of them have all of it
    var left = layout.stage_left, top = layout.stage_top, width = layout.stage_width, height = layout.stage_height, sight = global.NovaSight;
    var part = who < 0 && sight != undefined && sight.moves ? NovaPartySight_PartOf(beyond_party_now()) : undefined;
    if (who >= 0) {
        var corner = NovaPartySight_Corner(bits, who);
        layout.stage_width = width / 2;
        layout.stage_left = left + corner.side * width / 2;
        if (NovaPartySight_SpeaksBeside(bits, who)) {
            layout.stage_height = height / 2;
            layout.stage_top = top + corner.row * height / 2;
        }
    } else if (part != undefined) {
        var goes = NovaPartySight_IsShared(part.before) ? 1 - sight.done : 0, side = NovaPartySight_Corner(NovaPartySight_IsShared(part.before) ? part.before : part.after, beyond_party_now()).side;
        if (NovaPartySight_IsShared(part.after)) goes = max(goes, sight.done);
        layout.stage_width = layout.world_width * (1 - goes / 2);
        layout.stage_left = layout.world_left + side * layout.world_width * goes / 2;
        layout.stage_top = layout.world_top;
        layout.stage_height = layout.world_height;
    }
    NovaMessage_Draw(layout);
    layout.stage_left = left;
    layout.stage_top = top;
    layout.stage_width = width;
    layout.stage_height = height;
}

// Below all parts, in pixels of the whole window
function NovaPartySight_Under() {
    var maps = beyond_party_left_over();
    NovaUI_Begin(0, 0, 1);
    NovaUI_Fill(0, 0, display_get_gui_width(), display_get_gui_height(), c_black);
    NovaUI_End();
    for (var i = 0; i < array_length(maps); i++) NovaPartyMap_Draw(maps[i]);
}

// In each part, in its own pixels and in the moment of whoever it is drawn for: what stands there for each of those who share it
function NovaPartySight_OverPart() {
    if (beyond_party_only() >= 0) return NovaPartySight_OverAlone(beyond_party_only());
    var before = beyond_party_now(), part = NovaPartySight_PartOf(before);
    if (part == undefined) return;
    NovaPartySight_OverGroup(global.NovaSight, before, part);
    NovaGuest_Draw(part.heroes);
}

function NovaPartySight_OverGroup(sight, before, part) {
    var group = NovaPartySight_FindGroup(sight.groups, before), picture = group < 0 ? undefined : sight.pictures[group], turned = picture == undefined ? [0, 1] : NovaPartySight_Turned(picture);
    if (!NovaPartySight_IsShared(part.heroes) && !(turned[0] > 0 && NovaPartySight_IsShared(picture.old))) return;
    var layout = NovaHUDLayout(display_get_gui_width(), display_get_gui_height()), who = NovaPartySight_Of(part.heroes), free = 1 - NovaPartySight_Covered();
    var shown = NovaEnd_Comes() || NovaBench_Runs() || (sight.moves && !part.still) ? 0 : free;
    if (turned[0] > 0 && shown > 0 && NovaPartySight_IsShared(picture.old)) NovaPartySight_DrawOldCards(layout, picture.old, shown * turned[0]);
    if (!NovaPartySight_IsShared(part.heroes)) return;
    NovaPartySight_Place(layout);
    for (var n = 0; n < array_length(who); n++) {
        beyond_party_turn(who[n]);
        with (oRender) {
            if ((!sight.moves || part.still) && turned[1] > 0) NovaPartyStatus_Draw(layout, who[n], shown * turned[1], NovaPartySight_Corner(part.heroes, who[n]));
            NovaPartySight_DrawSign(layout, sight, who[n]);
            if (instance_exists(oLink)) NovaPartyCrystal_Draw(layout, who[n], NovaPartyCrystal_Point(oLink.id), free, true);
        }
    }
    var boxes = NovaPartySight_RiderBoxes(layout, NovaStatus_Scale(layout));
    for (var n = 0; n < array_length(who); n++) { // words over all of that
        beyond_party_turn(who[n]);
        with (oRender) {
            var scale = NovaStatus_Scale(layout), others = NovaPartyWords_With(who);
            PromptBox = undefined;
            if (others != undefined) {
                NovaUI_BeginWorld(layout.world_left, layout.world_top, scale);
                NovaPrompt_DrawAction(layout, scale, others, boxes);
                NovaUI_End();
            }
            if (PromptBox != undefined) array_push(boxes, PromptBox);
            if (who[n] != before) NovaAlert_Draw(layout, !instance_exists(oDialogueBox));
            NovaPartySight_DrawWords(layout, who[n], part.heroes);
        }
    }
    beyond_party_turn(before);
}

function NovaPartySight_DrawOldCards(layout, bits, shown) {
    var before = beyond_party_now(), who = NovaPartySight_Of(bits);
    for (var n = 0; n < array_length(who); n++) if (NovaParty_Has(who[n])) {
        beyond_party_turn(who[n]);
        with (oRender) NovaPartyStatus_Draw(layout, who[n], shown, NovaPartySight_Corner(bits, who[n]));
    }
    beyond_party_turn(before);
}

// The corner of somebody in a picture that these share: 1 as `side` is the right one, `row` counts from above, and a side has so many `rows`. Two of them stand to the left and to the
// right, whoever they are. Of three and of four the first and the third are on the left, below each other
function NovaPartySight_Corner(bits, who) {
    var mine = NovaPartySight_Of(bits);
    if (array_length(mine) < 3) return {side: who == mine[0] ? 0 : 1, row: 0, rows: 1};
    return {side: who mod 2, row: who >= 2 && ((bits >> (who - 2)) & 1) ? 1 : 0, rows: 2};
}

// Whether somebody else has words on the same side of the picture that these share
function NovaPartySight_SpeaksBeside(bits, who) {
    var friend = (who + 2) mod 4;
    if (NovaPartySight_Corner(bits, who).rows < 2 || ((bits >> friend) & 1) == 0 || !NovaParty_Has(friend)) return false;
    var before = beyond_party_turn(friend), speaks = instance_exists(oDialogueBox);
    beyond_party_turn(before);
    return speaks;
}

// Over all parts, in pixels of the whole window. While pictures are on their way the cards of the old ones go where they were, and those of the new ones come where they will be
function NovaPartySight_Over() {
    if (beyond_party_only() >= 0) return;
    // The first hero has the touch screen. A friend drawn later may still be walking, but the stick must not take taps on the inventory.
    if (instance_exists(oInventory) && NovaTouch_There() && !NovaTouchPage_IsOpen()) NovaTouch_SetUse(NovaTouchUse.Page);
    var sight = global.NovaSight;
    NovaPartySight_DrawSeams(sight);
    NovaPartySight_DrawFull();
    if (!sight.moves || NovaEnd_Comes() || NovaBench_Runs()) return;
    NovaPartySight_DrawCards(sight, sight.starts, sight.goals, 1 - clamp(sight.done * 2.5, 0, 1));
    NovaPartySight_DrawCards(sight, sight.goals, sight.starts, clamp(sight.done * 2.5 - 1.5, 0, 1));
}

// Why there is none. If only this device is too slow for one more the flat view has a place for him
function NovaPartySight_Full() {
    var places = NovaParty_Places();
    if (places < beyond_party_most()) return Say("play.alert.places_here", {number: places});
    return Say("play.alert.places", {number: places});
}

// Whoever presses a button and finds no place reads why. Below in the middle of the one picture, between or above the cards of the third and the fourth, and of several on the line
// between them, where no other word stands
function NovaPartySight_DrawFull() {
    var age = (current_time - global.NovaParty.knocked) / NovaPartyKnock, shown = NovaUI_Ease(age * 8) * NovaUI_Ease((1 - age) * 4);
    if (age < 0 || age >= 1) return;
    var width = display_get_gui_width(), height = display_get_gui_height(), layout = NovaHUDLayout(width, height), scale = NovaStatus_Scale(layout), seams = beyond_party_seams();
    NovaUI_BeginWorld(0, 0, scale);
    var words = NovaPartySight_Full(), letters = NovaHint_LetterSize(), wide = NovaUI_TextWidth(words, letters);
    var x = width / 2, y = min(height - 16 * scale, NovaPartySight_LowCards(layout, wide) - 20 * scale), least = infinity;
    for (var i = 0; i < array_length(seams); i++) {
        var seam = seams[i], middle = [(seam[0] + seam[2]) / 2, (seam[1] + seam[3]) / 2], far = point_distance(middle[0], middle[1], width / 2, height / 2);
        if (far >= least) continue;
        least = far;
        x = middle[0];
        y = middle[1];
    }
    NovaUI_Breath(x / scale - wide / 2, y / scale, wide, letters, shown);
    NovaUI_Text(x / scale, y / scale - 7.5 * letters, words, letters, NovaCream, 0.5, shown);
    NovaUI_End();
}

// Where the cards in the lower corners of the one picture begin, if words of this width have no room between them
function NovaPartySight_LowCards(layout, wide) {
    var scale = NovaStatus_Scale(layout), top = infinity, parts = global.NovaSight.parts, before = beyond_party_now();
    if (array_length(parts) != 1 || NovaSides_Fit(layout) == NovaSidesHeight || layout.stage_width / scale - 2 * (NovaStatusLeft + NovaPartyCorner + 6) >= wide) return top;
    for (var i = 0; i >= 0; i = beyond_party_next(i)) {
        var corner = NovaPartySight_Corner(parts[0].heroes, i);
        if (corner.row == 0) continue;
        beyond_party_turn(i);
        with (oRender) top = min(top, layout.stage_top + NovaPartyStatus_CornerTop(Status, layout, scale, corner.row, corner.rows) * scale);
    }
    beyond_party_turn(before);
    return top;
}

// `others`: where they are at the other end of this way. A picture that is the same there has its cards all the time (NovaPartySight_OverPart)
function NovaPartySight_DrawCards(sight, pictures, others, shown) {
    shown *= 1 - NovaPartySight_Covered();
    var before = beyond_party_now();
    for (var g = 0; shown > 0 && g < array_length(pictures); g++) {
        var place = pictures[g], stays = false;
        for (var k = 0; k < array_length(others); k++) stays = stays || array_equals(place, others[k]);
        if (stays || !NovaPartySight_IsShared(place[0])) continue;
        beyond_party_draw_in(place[1], place[2], place[3], place[4]);
        var layout = NovaHUDLayout(place[3], place[4]), who = NovaPartySight_Of(place[0]);
        for (var n = 0; n < array_length(who); n++) if (NovaParty_Has(who[n])) {
            beyond_party_turn(who[n]);
            with (oRender) NovaPartyStatus_Draw(layout, who[n], shown, NovaPartySight_Corner(place[0], who[n]));
        }
        beyond_party_draw_in();
    }
    beyond_party_turn(before);
}

// On a device of his own: his card is on the left, and those of his friends on the right, one below the other. All the rest is in his picture, as in a part (NovaPicture_Draw)
function NovaPartySight_OverAlone(only) {
    var layout = NovaHUDLayout(display_get_gui_width(), display_get_gui_height()), sight = global.NovaSight, before = beyond_party_turn(only), reads = NovaPartySight_Reads();
    var home = NovaPartySight_IsHome(), shown = NovaEnd_Comes() || NovaBench_Runs() || home || reads ? 0 : 1 - NovaPartySight_Covered(), feet = array_create(NovaPartyMost, undefined);
    for (var i = 0; i >= 0; i = beyond_party_next(i)) feet[i] = NovaPartySight_Feet(global.NovaParty.heroes[i]); // as his camera sees them
    var rows = max(beyond_party_size() - 1, 1), row = 0;
    for (var i = 0; i >= 0; i = beyond_party_next(i)) {
        beyond_party_turn(i);
        with (oRender) {
            if (!home) NovaPartyStatus_Draw(layout, i, shown, i == only ? {side: 0, row: 0, rows: 1} : {side: 1, row: row, rows: rows}); // or the usual display has `Status` again
            if (i != only) row++;
            if (shown > 0 && ((sight.groups[0] >> i) & 1)) NovaPartySight_DrawSign(layout, sight, i, feet[i]);
            if (i == only) NovaPartySight_DrawWaits(layout, sight, shown);
        }
    }
    if (shown > 0) NovaGuest_Draw(1 << only);
    beyond_party_turn(before);
}

// The light at the frame says who is missing, and here nobody sits beside him who could explain it. So whoever has waited there for a moment reads what for
function NovaPartySight_DrawWaits(layout, sight, shown) {
    if (!instance_exists(oLink)) return;
    if (oLink.NovaWaits == noone || global.NovaParty.sleeps || instance_exists(oDialogueBox)) sight.since = current_time;
    if (sight.waits.part <= 0) sight.spot = NovaThing_NewSpot();
    var part = NovaUI_Move(sight.waits, current_time - sight.since > 500, 12) * shown, scale = NovaStatus_Scale(layout);
    if (part <= 0) return;
    NovaUI_BeginWorld(layout.world_left, layout.world_top, scale);
    NovaAlert_DrawBeside(beyond_party_size() > 2 ? Say("play.alert.waits_all") : Say("play.alert.waits"), sight.spot, 3, layout, scale, part);
    NovaUI_End();
}

// How much of a common picture lies under a page for all of them: that of the tent, or the end of the adventure
function NovaPartySight_Covered() {
    var before = beyond_party_now(), covered = 0;
    for (var i = 0; i >= 0; i = beyond_party_next(i)) {
        beyond_party_turn(i);
        if (instance_exists(oSave)) covered = max(covered, oSave.Alpha);
        if (instance_exists(oLinkDeath)) covered = 1;
    }
    beyond_party_turn(before);
    return covered;
}

// Where two pictures meet: a light while they move, and a thin quiet line as long as they rest. It comes and goes with the way if they are one picture before it or after it
function NovaPartySight_DrawSeams(sight) {
    var seams = beyond_party_seams(), width = display_get_gui_width(), height = display_get_gui_height(), layout = NovaHUDLayout(width, height), scale = NovaStatus_Scale(layout);
    var moves = sight.moves ? sin(sight.done * pi) : 0;
    for (var i = 0; i < array_length(seams); i++) {
        var seam = seams[i], much = seam[4] ? sight.done : (seam[5] ? 1 - sight.done : 1), there = clamp(much * 5, 0, 1), upright = seam[0] == seam[2];
        // A little further than the window where it ends there
        var before = (upright ? seam[1] : seam[0]) <= 0 ? 2 : 0, long = (upright ? seam[3] - seam[1] : seam[2] - seam[0]) / scale, after = (upright ? seam[3] >= height : seam[2] >= width) ? 2 : 0;
        NovaUI_Begin(seam[0], seam[1], scale);
        NovaPartySight_DrawLine(upright, -before, long + before + after, 1.4, c_black, there);
        NovaPartySight_DrawGlow(upright, -10 * before, long + 10 * (before + after), 3 + 13 * moves, 0.2 * there + 0.6 * moves * there);
        NovaPartySight_DrawLine(upright, -before, long + before + after, 0.4, merge_color(NovaGold, NovaWhite, moves), there * (0.55 + 0.45 * moves));
        NovaUI_End();
    }
}
function NovaPartySight_DrawLine(upright, from, long, wide, colour, alpha) {
    if (upright) NovaUI_Fill(-wide / 2, from, wide, long, colour, alpha);
    else NovaUI_Fill(from, -wide / 2, long, wide, colour, alpha);
}
function NovaPartySight_DrawGlow(upright, from, long, far, alpha) {
    if (upright) NovaUI_Shade(-0.2, from, 0.4, long, far, alpha, NovaGold);
    else NovaUI_Shade(from, -0.2, long, 0.4, far, alpha, NovaGold);
}

function NovaPartySight_Feet(hero) {
    var leans = beyond_party_size() > 2 ? NovaPartyFriends_Lean(hero) : undefined;
    return leans == undefined ? NovaHD_Point(hero.x, hero.y) : NovaHD_Point(leans[0], leans[1]);
}

// A word keeps clear of the riders too, and hearts in front of one turn clear just as they do for the one below.
function NovaPartySight_RiderBoxes(layout, scale) {
    var boxes = [];
    if (beyond_party_size() < 3) return boxes;
    var across = layout.world_x / scale, down = layout.world_y / scale;
    for (var i = 0; i >= 0; i = beyond_party_next(i)) {
        var hero = global.NovaParty.heroes[i];
        if (!instance_exists(hero) || (hero.NovaDoes != NovaPartyDoes.Rides && hero.NovaDoes != NovaPartyDoes.Flies)) continue;
        if (NovaParty_RoomOf(i) != global.CurrentRoomIndex) continue;
        var feet = NovaPartySight_Feet(hero);
        array_push(boxes, [(feet[0] - 10) * across, (feet[1] - 24) * down, 20 * across, 25 * down]);
    }
    return boxes;
}

// Who is who, as soon as they are in one picture again: a small sign over each head, one stone for the first one and one more for each after him. Under a door nobody is seen, so there
// it is gone as well, and its time goes on behind it
function NovaPartySight_DrawSign(layout, sight, who, feet = undefined) {
    if (!NovaHD_On() && NovaPlay_Plays(oNovaIce)) return;
    var comes = global.NovaParty.comes[who], age = (current_time - max(sight.heroes[who].one, comes == undefined ? 0 : comes[2])) / NovaPartyMarked;
    if (age >= 1 || !instance_exists(oLink) || NovaPartyCrystal_IsThere()) return;
    feet ??= NovaPartySight_Feet(oLink.id);
    var scale = NovaStatus_Scale(layout), shown = NovaUI_Ease(age * 8) * NovaUI_Ease((1 - age) * 4) * (1 - NovaUI_Move(sight.heroes[who].under, NovaPartySight_IsUnderDoor(), 6));
    var x = feet[0] * layout.world_x / scale, y = (feet[1] - 27 * max(feet[2], 1)) * layout.world_y / scale - 3 * NovaUI_EaseOut(age * 5);
    // When another pair of feet is over his cap, place his stones beside his face.
    if (beyond_party_size() > 2 && NovaPartyFriends_Above(oLink.id) != noone) {
        x += (feet[0] > CAM_W - 32 ? -19 : 19) * layout.world_x / scale;
        y = (feet[1] - 8 * max(feet[2], 1)) * layout.world_y / scale;
    }
    NovaUI_Begin(layout.world_left, layout.world_top, scale);
    NovaUI_BeginSign(oLink.id, 2 + who, x - 8, y - 4, 16, 8);
    NovaPartyStatus_Stones(x, y, who, shown);
    NovaUI_EndSign();
    NovaUI_End();
}
