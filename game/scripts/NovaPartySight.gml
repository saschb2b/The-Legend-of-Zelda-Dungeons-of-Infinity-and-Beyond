// One picture for two heroes who are together, and half of the screen for each as soon as they are not.
//
// Together the picture is the usual one, with its camera in the middle between the two. What there is to know about each of them stands on his side of it
// (NovaPartyStatus.gml). Apart each half is a window of its own, with everything that a window of this shape has. Between the two the picture slides apart along
// a seam of light and closes again, without a cut.
//
// Apart they are in two rooms, far from each other in a large one, and as long as one of them has a page open: it lies in his half, and the other one plays on.
// Through a door they keep their picture if one follows the other. It waits for him, and then it goes with both.
//
// The engine draws one part after the other (engine/app/split.h). Before each picture it calls NovaPartySight_Look, and as soon as all parts are ready
// NovaPartySight_Over for what lies over them.

#macro NovaPartyWide 208     // pixels of the game between two heroes who still have one picture in a large room, across and down
#macro NovaPartyHigh 140
#macro NovaPartyLow 210      // the last row of the picture in which somebody stands as long as the room goes on below it
#macro NovaPartyNear 0.85    // so much nearer they have to be before they get one again
#macro NovaPartyRest 12      // and for so many steps
#macro NovaPartyPace 1.5     // pixels that one of them walks in a step
#macro NovaPartyDoorway 20   // so near somebody is who is about to follow through a door
#macro NovaPartyMarked 1800  // milliseconds: so long each of them has his sign over his head then

global.NovaSight = undefined;

// `part`: how far the picture is apart, 0 to 1, and `from` how far it was when it began to open or to close. `eyes`: so far beside the camera of each of
// them the picture is, and beside the end of that one's way through a door, and `starts` where that was then. `ways`: where the picture of the game lies in
// each half while it moves, and `windows`: how large the one was that he had last. `one`: since when it is one again. `place`: where the eye of both is,
// `lag`: so far behind the first one on his way through a door, and `aside`: so far beside him when that began. `led`: whose eye it is while his friend is a light,
// or -1, and `drift`: so far it still is from there. `together`: they are in one room, although each of them has a device of his own. `crystals`: how much is there of the one in which each of them floats (NovaPartyCrystal.gml)
function NovaPartySight_New() {
    return {motion: NovaUI_NewMotion(), time: current_time, apart: false, rest: 0, part: 0, from: 0, eyes: [[0, 0, 0, 0], [0, 0, 0, 0]],
        starts: [[0, 0, 0, 0], [0, 0, 0, 0]], ways: [undefined, undefined], windows: [[0, 0], [0, 0]], one: current_time, place: undefined, lag: 0, aside: undefined, led: -1, drift: [0, 0], together: false, lead: 0,
        crystals: [NovaUI_NewMotion(), NovaUI_NewMotion()], waits: NovaUI_NewMotion(), since: current_time, spot: NovaThing_NewSpot()};
}

function NovaPartySight_IsCommon() { return NovaParty_IsOn() && (global.NovaSight == undefined || global.NovaSight.part <= 0) && !NovaPartySight_IsHome(); }

// Whether the light of the second one has gone into his friend, who sees what he would see alone (NovaParty_GoHome)
function NovaPartySight_IsHome() { return global.NovaParty.home >= NovaPartyHome; }

// Whether he has a page open. It lies in his half
function NovaPartySight_Reads() { return instance_exists(oInventory) || instance_exists(oMap) || instance_exists(oMenu_Game) || instance_exists(oChessBoard) || global.ArcadeVP_Show; }

// How much of what belongs to a half alone is there now
function NovaPartySight_Own() { return NovaParty_IsOn() && global.NovaSight != undefined && !NovaPartySight_IsHome() ? clamp(global.NovaSight.part * 2.5 - 1.5, 0, 1) : 1; }

// Before each picture, in the moment of the first one
function NovaPartySight_Look() {
    if (global.NovaSight == undefined) global.NovaSight = NovaPartySight_New();
    if (beyond_party_only() >= 0) return NovaPartySight_LookAlone(global.NovaSight, beyond_party_only());
    var sight = global.NovaSight, heroes = NovaPartySight_Ask(), apart = NovaPartySight_AreApart(heroes, sight.apart);
    var passed = clamp((current_time - sight.time) * 0.06, 0, 6);
    sight.time = current_time;
    if (apart) sight.rest = global.NovaParty.parts ? 0 : NovaPartyRest;
    else if (sight.rest > 0) {
        sight.rest -= passed;
        apart = sight.apart;
    }
    if (apart != sight.apart) {
        sight.apart = apart;
        sight.from = sight.part;
        sight.starts = [sight.eyes[0], sight.eyes[1]];
    }
    var before = sight.part;
    sight.part = NovaUI_Move(sight.motion, apart, NovaPartySteps);
    if (sight.part <= 0 && before > 0) sight.one = current_time;
    NovaPartySight_MoveEyes(sight, heroes, passed);
    NovaPartySight_MoveParts(sight, heroes[0].floats && !NovaPartySight_IsHome() ? 1 : 0);
    NovaPartyLight_Share();
    NovaPartyLight_Shine();
}

// Each of them has a device of his own, and this one shows the picture of `only`: in all of the window and with his own camera, wherever his friend is. What stands
// beside it is that of a picture for both. Two pages are for both, but only one of them has it: that of the tent, and the end of the adventure
function NovaPartySight_LookAlone(sight, only) {
    var before = beyond_party_now(), rooms = [0, 0], whose = only;
    sight.time = current_time;
    sight.apart = false;
    sight.part = 0;
    sight.place = undefined;
    for (var i = 0; i < 2; i++) {
        beyond_party_turn(i);
        beyond_party_eye(0, 0, 0, 0);
        rooms[i] = global.CurrentRoomIndex;
        if (instance_exists(oLinkDeath) || instance_exists(oSave)) whose = i;
    }
    beyond_party_turn(whose);
    NovaPartySight_Tell(sight, whose, display_get_gui_width(), display_get_gui_height());
    beyond_party_turn(before);
    if (rooms[0] == rooms[1] && !sight.together) sight.one = current_time;
    sight.together = rooms[0] == rooms[1];
    beyond_party_sight(1, whose);
    NovaPartyLight_Share();
    NovaPartyLight_Shine();
}

// What each of them does
function NovaPartySight_Ask() {
    var heroes = [], before = beyond_party_now();
    for (var i = 0; i < beyond_party_size(); i++) {
        beyond_party_turn(i);
        array_push(heroes, {room: global.CurrentRoomIndex, x: oLink.x, y: oLink.y, camera: [oCamera.X, oCamera.Y], way: NovaPartySight_Way(),
            told: NovaPartyScene_IsTold(), floats: oLink.NovaDoes == NovaPartyDoes.Floats && oLink.NovaLeaves != 1, reads: NovaPartySight_Reads(),
            dark: global.FadeIn || global.FadeOut || global.RoomFadeBlackOut || global.MosaicDo});
    }
    beyond_party_turn(before);
    return heroes;
}

// His way through a door, or undefined: to which room, in which direction, and how many pixels of it his camera has behind it and before it, and steps
function NovaPartySight_Way() {
    if (oCamera.RoomTransition == NONE || global.TransitionRoomIndex == -1) return undefined;
    var across = oCamera.TransitionEndX - oCamera.X, down = oCamera.TransitionEndY - oCamera.Y, whole = across != 0 ? 256 : 240, left = abs(across) + abs(down);
    return {to: global.TransitionRoomIndex, across: sign(across), down: sign(down), whole: whole, gone: max(whole - left, 0), steps: left / oCamera.MoveSpeed};
}

function NovaPartySight_AreApart(heroes, were_apart) {
    var one = heroes[0], other = heroes[1], near = were_apart ? NovaPartyNear : 1;
    if (global.NovaParty.sleeps) return false; // the page about it is for both
    if (one.reads || other.reads) return true;
    if (one.floats || other.floats) return false; // a light is always with its friend
    if (one.told || other.told) return one.room != other.room;
    if (one.dark != other.dark) return true;
    if (one.way != undefined || other.way != undefined) return were_apart || NovaPartySight_DoorParts(one, other);
    return one.room != other.room || NovaPartySight_AreFar(heroes, near);
}

// Whether they are too far from each other for one picture. In a room that is no larger than that they never are
function NovaPartySight_AreFar(heroes, near) {
    var place = global.CurrentRoom, across = abs(heroes[0].x - heroes[1].x), down = abs(heroes[0].y - heroes[1].y);
    return (place.width > CAM_W && across > NovaPartyWide * near) || (place.height > 256 && down > NovaPartyHigh * near);
}

// Whoever goes through a door can do nothing for a second, and sees nothing yet of what is behind it. For so long his friend may follow him, and both of them
// keep their picture. It opens as soon as he can't come along any more
function NovaPartySight_DoorParts(one, other) {
    if (one.way != undefined && other.way != undefined) return one.way.to != other.way.to;
    var goes = one.way != undefined ? one : other, stays = one.way != undefined ? other : one;
    if (goes.way.to == stays.room) return false; // he is the one who follows
    if (goes.room != stays.room) return true;
    return point_distance(goes.x, goes.y, stays.x, stays.y) > NovaPartyDoorway + max(goes.way.steps - NovaPartySteps, 0) * NovaPartyPace;
}

// Where the camera is that has both of them in its picture: like that of one hero who stands in the middle between them, and low enough for the lower one
function NovaPartySight_Between(heroes) {
    var place = global.CurrentRoom, x = (heroes[0].x + heroes[1].x) / 2 - CAM_W / 2, low = max(heroes[0].y, heroes[1].y);
    var y = max((heroes[0].y + heroes[1].y) / 2 - CAM_H / 2 - 22, low - NovaPartyLow);
    return [clamp(x, place.x, max(place.x, place.x + place.width - CAM_W)), clamp(y, place.y, max(place.y, place.y + place.height - 16 - CAM_H))];
}

// So far it goes in this picture, never faster than one can follow
function NovaPartySight_Glide(far, passed) {
    var most = max(4, abs(far) / 8) * passed;
    return clamp(far, -most, most);
}

// The eye that both share goes there. A light has the eye of its friend, and that one goes with him wherever he is
function NovaPartySight_MoveBoth(sight, heroes, passed) {
    var led = heroes[1].floats ? 0 : (heroes[0].floats ? 1 : -1);
    if (led >= 0) {
        var eye = heroes[led].camera;
        if (led != sight.led) sight.drift = sight.place == undefined ? [0, 0] : [sight.place[0] - eye[0], sight.place[1] - eye[1]];
        for (var i = 0; i < 2; i++) sight.drift[i] -= NovaPartySight_Glide(sight.drift[i], passed);
        sight.led = led;
        sight.place = [eye[0] + sight.drift[0], eye[1] + sight.drift[1]];
        sight.aside = undefined;
        sight.lag = 0;
        return;
    }
    sight.led = -1;
    var first = heroes[0], friend = heroes[1], way = first.way;
    if (way == undefined) {
        var to = NovaPartySight_Between(heroes);
        sight.aside = undefined;
        sight.lag = 0;
        if (sight.place == undefined || point_distance(sight.place[0], sight.place[1], to[0], to[1]) > NovaPartyWide) sight.place = to;
        for (var i = 0; i < 2; i++) sight.place[i] += NovaPartySight_Glide(to[i] - sight.place[i], passed);
        return;
    }
    // Through a door it goes with the first one, twice as fast until it has reached him. As long as the friend is still in the old room it waits
    var from = [first.camera[0] - way.across * way.gone, first.camera[1] - way.down * way.gone];
    if (sight.aside == undefined) sight.aside = sight.place == undefined ? [0, 0] : [sight.place[0] - from[0], sight.place[1] - from[1]];
    sight.lag = friend.way == undefined && friend.room == first.room ? way.gone : max(sight.lag - oCamera.MoveSpeed * passed, 0);
    var gone = way.gone - sight.lag, rest = 1 - gone / way.whole;
    sight.place = [from[0] + way.across * gone + sight.aside[0] * rest, from[1] + way.down * gone + sight.aside[1] * rest];
}

// So far beside his camera it is, and beside the end of his way
function NovaPartySight_Beside(sight, hero, is_first) {
    var across = sight.place[0] - hero.camera[0], down = sight.place[1] - hero.camera[1], way = hero.way;
    if (way == undefined) return [across, down, across, down];
    var behind = is_first ? sight.lag : clamp(-across * way.across - down * way.down, 0, way.gone);
    return [across, down, across + way.across * behind, down + way.down * behind];
}

// Together the eye of each of them is where that of both is, apart at his own camera. Each way begins where the eye is
function NovaPartySight_MoveEyes(sight, heroes, passed) {
    var before = beyond_party_now(), way = sight.apart ? 1 - sight.from : sight.from;
    var done = way <= 0 ? 1 : clamp((sight.part - sight.from) / (sight.apart ? way : -way), 0, 1);
    if (sight.apart) sight.place = undefined;
    else NovaPartySight_MoveBoth(sight, heroes, passed);
    for (var i = 0; i < 2; i++) {
        var from = sight.starts[i], to = sight.apart ? [0, 0, 0, 0] : NovaPartySight_Beside(sight, heroes[i], i == 0), eye = array_create(4, 0);
        for (var n = 0; n < 4; n++) eye[n] = lerp(from[n], to[n], done);
        sight.eyes[i] = eye;
        beyond_party_turn(i);
        beyond_party_eye(eye[0], eye[1], eye[2], eye[3]);
    }
    beyond_party_turn(before);
}

// Each half begins as this half of the common picture and ends as a window of its own. That one is drawn in the moment of `lead`. The engine hears of this way also while
// nothing moves, so that all is ready for it as soon as they part (app/split.h)
function NovaPartySight_MoveParts(sight, lead) {
    var width = display_get_gui_width(), height = display_get_gui_height(), whole = NovaLayout_StageIn(width, height), before = beyond_party_now();
    sight.lead = lead;
    beyond_party_sight(sight.part > 0 ? 2 : 1, lead);
    for (var i = 0; i < 2; i++) {
        beyond_party_turn(i);
        var left = floor(width * i / 2), wide = floor(width * (i + 1) / 2) - left, own = NovaLayout_StageIn(wide, height);
        NovaPartySight_Tell(sight, i, sight.part > 0 ? wide : width, height);
        var way = beyond_party_way(wide, height, whole.x - left, whole.y, whole.w, whole.h, own.x, own.y, own.w, own.h, sight.part);
        sight.ways[i] = sight.part > 0 && sight.part < 1 ? way : undefined;
    }
    beyond_party_turn(before);
}

// The view asks how large the room is shown and where, and the script that draws it only says so afterwards. So the first picture in another window hears it before
function NovaPartySight_Tell(sight, who, width, height) {
    if (array_equals(sight.windows[who], [width, height])) return;
    sight.windows[who] = [width, height];
    var stage = NovaLayout_StageIn(width, height);
    with (oRender) {
        NovaShownWidth = stage.w;
        NovaShownHeight = stage.h;
        NovaShownLeft = stage.x;
        NovaShownTop = stage.y;
    }
}

// The layout of the half that is drawn now: what stands at a thing in the room goes with the picture on its way
function NovaPartySight_Place(layout) {
    var way = NovaParty_IsOn() && global.NovaSight != undefined ? global.NovaSight.ways[beyond_party_now()] : undefined;
    if (way == undefined) return;
    layout.world_left = way[0];
    layout.world_top = way[1];
    layout.world_width = way[2];
    layout.world_height = way[3];
    layout.world_x = way[2] / 256;
    layout.world_y = way[3] / 224;
}

// Words stand in the middle of his side: that is a half of the common picture, and on the way from there all of his own. `who` is whose half of the common one it is
function NovaPartySight_DrawWords(layout, who = -1) {
    if (!NovaParty_IsOn() || NovaPartySight_IsHome() || (who >= 0 && NovaPartyScene_IsTold())) return NovaMessage_Draw(layout); // those that are for both have all of it
    var left = layout.stage_left, top = layout.stage_top, width = layout.stage_width, height = layout.stage_height, part = who < 0 ? NovaUI_Ease(global.NovaSight.part) : 0;
    if (who >= 0) {
        layout.stage_width = width / 2;
        layout.stage_left = left + who * width / 2;
    } else if (part < 1) {
        var window = layout.screen_width, whole = NovaLayout_StageIn(window * 2, layout.screen_height), half = whole.w / 2;
        layout.stage_left = lerp(whole.x + beyond_party_now() * (half - window), left, part);
        layout.stage_width = lerp(half, width, part);
        layout.stage_top = lerp(whole.y, top, part);
        layout.stage_height = lerp(whole.h, height, part);
    }
    NovaMessage_Draw(layout);
    layout.stage_left = left;
    layout.stage_top = top;
    layout.stage_width = width;
    layout.stage_height = height;
}

// Over all parts, in pixels of the whole window
function NovaPartySight_Over() {
    if (beyond_party_only() >= 0) return NovaPartySight_OverAlone(beyond_party_only());
    var layout = NovaHUDLayout(display_get_gui_width(), display_get_gui_height()), sight = global.NovaSight, common = NovaPartySight_IsCommon(), before = beyond_party_now();
    NovaPartySight_DrawSeam(layout, sight);
    var free = 1 - NovaPartySight_Covered(), shown = NovaEnd_Comes() || NovaBench_Runs() || NovaPartySight_IsHome() ? 0 : (1 - clamp(sight.part * 2.5, 0, 1)) * free;
    for (var i = 0; i < 2; i++) {
        beyond_party_turn(i);
        with (oRender) {
            NovaPartyStatus_Draw(layout, i, shown);
            if (!common) continue;
            NovaPartySight_DrawSign(layout, sight, i);
            if (instance_exists(oLink)) NovaPartyCrystal_Draw(layout, i, NovaPartyCrystal_Point(oLink.id), free);
        }
    }
    for (var i = 0; common && i < 2; i++) { // words over all of that
        beyond_party_turn(i);
        with (oRender) {
            var scale = NovaStatus_Scale(layout);
            NovaUI_BeginWorld(layout.world_left, layout.world_top, scale);
            NovaPrompt_DrawAction(layout, scale);
            NovaUI_End();
            if (i != sight.lead) NovaAlert_Draw(layout, !instance_exists(oDialogueBox));
            NovaPartySight_DrawWords(layout, i);
        }
    }
    beyond_party_turn(before);
}

// On a device of his own: his card is on the left, and that of his friend on the right. All the rest is in his picture, as in a half (NovaPicture_Draw)
function NovaPartySight_OverAlone(only) {
    var layout = NovaHUDLayout(display_get_gui_width(), display_get_gui_height()), sight = global.NovaSight, before = beyond_party_turn(only), reads = NovaPartySight_Reads();
    var shown = NovaEnd_Comes() || NovaBench_Runs() || NovaPartySight_IsHome() || reads ? 0 : 1 - NovaPartySight_Covered(), feet = [undefined, undefined];
    for (var i = 0; i < 2; i++) feet[i] = NovaHD_Point(global.NovaParty.heroes[i].x, global.NovaParty.heroes[i].y); // as his camera sees them
    for (var i = 0; i < 2; i++) {
        beyond_party_turn(i);
        with (oRender) {
            NovaPartyStatus_Draw(layout, i, shown, i == only ? 0 : 1);
            if (shown > 0 && (i == only || sight.together)) NovaPartySight_DrawSign(layout, sight, i, feet[i]);
            if (i == only) NovaPartySight_DrawWaits(layout, sight, shown);
        }
    }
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
    NovaAlert_DrawBeside(Say("play.alert.waits"), sight.spot, 3, layout, scale, part);
    NovaUI_End();
}

// How much of the common picture lies under a page for both: that of the tent, or the end of the adventure
function NovaPartySight_Covered() {
    var before = beyond_party_now(), covered = 0;
    for (var i = 0; i < beyond_party_size(); i++) {
        beyond_party_turn(i);
        if (instance_exists(oSave)) covered = max(covered, oSave.Alpha);
        if (instance_exists(oLinkDeath)) covered = 1;
    }
    beyond_party_turn(before);
    return covered;
}

// Where the two halves meet: a light while they move, and a thin quiet line as long as they rest
function NovaPartySight_DrawSeam(layout, sight) {
    if (sight.part <= 0) return;
    var there = clamp(sight.part * 5, 0, 1), moves = sin(sight.part * pi), scale = NovaStatus_Scale(layout), high = layout.screen_height / scale;
    NovaUI_Begin(layout.screen_width / 2, 0, scale);
    NovaUI_Fill(-0.7, -2, 1.4, high + 4, c_black, there);
    NovaUI_Shade(-0.2, -20, 0.4, high + 40, 3 + 13 * moves, 0.2 * there + 0.6 * moves, NovaGold);
    NovaUI_Fill(-0.2, -2, 0.4, high + 4, merge_color(NovaGold, NovaWhite, moves), there * (0.55 + 0.45 * moves));
    NovaUI_End();
}

// Who is who, as soon as they are in one picture again: a small sign over each head, one stone for the first one and two for the second
function NovaPartySight_DrawSign(layout, sight, who, feet = undefined) {
    var age = (current_time - max(sight.one, global.NovaParty.comes == undefined ? 0 : global.NovaParty.comes[2])) / NovaPartyMarked;
    if (age >= 1 || !instance_exists(oLink) || NovaPartyCrystal_IsThere()) return;
    feet ??= NovaHD_Point(oLink.x, oLink.y);
    var scale = NovaStatus_Scale(layout), shown = NovaUI_Ease(age * 8) * NovaUI_Ease((1 - age) * 4);
    var x = feet[0] * layout.world_x / scale, y = (feet[1] - 27) * layout.world_y / scale - 3 * NovaUI_EaseOut(age * 5);
    NovaUI_Begin(layout.world_left, layout.world_top, scale);
    NovaUI_BeginSign(oLink.id, 2 + who, x - 8, y - 4, 16, 8);
    NovaPartyStatus_Stones(x, y, who, shown);
    NovaUI_EndSign();
    NovaUI_End();
}
