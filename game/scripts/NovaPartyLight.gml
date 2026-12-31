// Somebody who has fallen while another one still stands is a small light in his colour. So is somebody whose controller is off, until it is there again.
//
// A light floats, sees, and cannot be hurt, and it stays near a friend, through every door. Of several who stand in one room it follows the nearest one, so it can go over from one to
// another. If he falls in a room where nobody else is a circle closes around him there, as before the
// stairs of a house, and opens at his friend's side. Any of them gets him up: one press beside the crystal begins a second of help.
// That one gives him one of his hearts, or part of one. It flies over to him, his light grows, and the first tones of the fairies' song are there while everything goes on. A small
// fairy that one of them touches gets up the nearest, the great one and a night in the tent all of them. When everybody has fallen the adventure is over, as it is for one alone.
//
// The lights are lamps of the picture (beyond_party_shine), so they fall on floors and walls. In the flat picture they are drawn here.

#macro NovaPartyLeash 84      // pixels that a light may be away from his friend
#macro NovaPartyReach 26      // and so near one has to be to help him
#macro NovaPartyKeeps 16      // so much nearer than the friend whom it follows another one has to be before it goes over to him
#macro NovaPartyHelp 60       // steps that takes
#macro NovaPartyHeartFlies 22 // and those in which the heart is on its way
#macro NovaPartyFairy 13     // pixels: so near a small fairy has to be to a light
#macro NovaPartySong 260     // steps that her song is heard, and
#macro NovaPartySongFades 90 // in so many of them it fades
#macro NovaPartyWaking 80     // and the pendant that brings back who has fallen
#macro NovaPartyCircle 320    // pixels: so large is the circle when it begins to close
#macro NovaPartyCloses 24     // and so much smaller it is after one step
#macro NovaPartyDark 8        // steps in which it stays closed
#macro NovaPartyOpens 16      // and so much larger it is after one when it opens

enum NovaPartyShine { Comes = 0, Door = 4, Hero = 8 } // numbers of the lights: from each of these on there is one for every place

function NovaPartyLight_IsOne(hero) { return hero != noone && hero.NovaDoes == NovaPartyDoes.Floats; }

// ---- Functions of oLink, in his moment

// Whether nobody plays him now. The first one is there again as soon as he uses anything else, be it a key
function NovaPartyLight_IsAway() { return NovaAway || !beyond_party_here() || NovaPad_Lost() > 0; }

// A small light does nothing. The door that has shut behind somebody lets him go on, and he may have become one in the meantime
function NovaPartyLight_Stays(state) { return NovaParty_IsOn() && state != LinkState.Idle && variable_instance_exists(id, "NovaDoes") && NovaDoes == NovaPartyDoes.Floats; }

// His last heart is gone. True if he becomes a light and nothing else
function NovaPartyLight_Falls() {
    if (!NovaParty_IsOn()) return false;
    if (NovaDoes == NovaPartyDoes.Floats) return true;
    if (!NovaParty_PlaysOn()) { // those to whom a heart is on its way already
        var others = NovaParty_Others();
        for (var i = 0; i < array_length(others); i++) if (others[i].NovaHeart != undefined) with (others[i]) NovaPartyLight_Rise(0);
    }
    if (!NovaParty_PlaysOn()) return false;
    NovaFallen = true;
    audio_play_sound(Sound_LinkDying, 1, false);
    NovaPartyLight_Become();
    if (Inventory_ItemExists(ItemClass.Pendant, Pendant.Revival) && !Curse_Check(CurseEffects.PendantsNoWork)) NovaWakes = NovaPartyWaking;
    return true;
}

// The pendant is spent, and he stands there with all his hearts
function NovaPartyLight_Wake() {
    var burst = instance_create_depth(x, y - 12, depth - 20, oPotExplosion);
    burst.PaletteIndex = 0;
    audio_play_sound(Sound_LinkRevive, 1, false);
    Inventory_DeleteItemIndex(ItemClass.Pendant, Pendant.Revival);
    NovaPartyLight_Rise(global.Inventory.ItemData[ItemClass.HeartPiece].Amount);
}

// Whether nothing carries him from one place to another right now
function NovaPartyLight_CanBecome() {
    return oCamera.RoomTransition == NONE && State != LinkState.AutoMove && State != LinkState.Descending && State != LinkState.Warping && State != LinkState.Dead && !global.FadeIn && !global.FadeOut
        && !global.RoomFadeBlackOut && !global.MosaicDo && !global.LinkDead;
}

function NovaPartyLight_Become() {
    var others = NovaParty_Others();
    for (var i = 0; i < array_length(others); i++) if (others[i].ItemHolding == id) with (others[i]) NovaPartyFriends_FreeHands();
    NovaHeldBy = noone;
    if (ItemHolding != noone) LinkThrow();
    ItemHolding = noone;
    NovaParty_ClosePages();
    with (oCape) instance_destroy();
    with (oSword) instance_destroy();
    StarActive = false;
    LanternPlace = undefined;
    y = y_base ?? y; // the ground below him, if he is over it
    y_base = undefined;
    NovaFlight = undefined;
    NovaPartyDoors_LeaveLine();
    NovaTent = noone;
    NovaFollows = 0;
    NovaPartyLight_StopHelping();
    NovaGlow = 0;
    global.Paused = false;
    UpdateState(LinkState.Idle);
    NovaPartyFriends_Spare();
    alarm[6] = -1;
    NovaDoes = NovaPartyDoes.Floats;
    NovaLit = current_time;
    beyond_party_light(true);
    NovaLeaves = 0;
    NovaLed = -1;
    NovaPartyLight_Choose();
}

// Whom the light follows. In one room it is whoever stands nearest, and if nobody stands there any more somebody who does elsewhere. Then a circle closes around it. Whoever steps back
// goes to the first one
function NovaPartyLight_Choose() {
    var me = beyond_party_now(), heroes = global.NovaParty.heroes, led = NovaLed, is_led = NovaParty_Has(led) && led != me;
    if (NovaParts && led == 0) return;
    var here = is_led && !NovaParts ? NovaParty_RoomOf(led) : global.CurrentRoomIndex, best = -1, nearest = infinity, elsewhere = -1;
    if (NovaParts) best = 0;
    else {
        if (is_led && beyond_party_size() == 2) return; // there is nobody else
        for (var i = 0; i >= 0; i = beyond_party_next(i)) {
            if (i == me || NovaPartyLight_IsOne(heroes[i])) continue;
            if (NovaParty_RoomOf(i) != here) {
                if (elsewhere < 0) elsewhere = i;
                continue;
            }
            var far = point_distance(x, y, heroes[i].x, heroes[i].y) - (i == led ? NovaPartyKeeps : 0);
            if (far >= nearest) continue;
            nearest = far;
            best = i;
        }
        if (best < 0) best = elsewhere;
        if (best < 0 && is_led) return; // nobody stands any more
        if (best < 0) best = me == 0 ? beyond_party_next(0) : 0;
    }
    if (best == led) return;
    NovaLed = best;
    if (NovaLeaves > 0 || NovaParty_RoomOf(best) == global.CurrentRoomIndex) return;
    NovaLeaves = 1;
    oRender.FadeOut();
    global.FadeRadius = NovaPartyCircle;
    global.FadeRadiusV = NovaPartyCloses;
}

// How many other lights that nobody moves wait at the side of the same friend before this one
function NovaPartyLight_Beside() {
    var me = beyond_party_now(), before = 0;
    for (var i = 0; i >= 0 && i < me; i = beyond_party_next(i)) {
        var hero = global.NovaParty.heroes[i];
        if (NovaPartyLight_IsOne(hero) && hero.NovaLed == NovaLed && !hero.NovaFallen) before++;
    }
    return before;
}

// He floats where he wants, but not far from his friend, and never out of his picture. Whoever is away stays at his side, or where he is if that one is a light as well
function NovaPartyLight_Float() {
    NovaPartyLight_Choose();
    var friend = global.NovaParty.heroes[NovaLed], away = NovaPartyLight_IsAway();
    HitBox.x = -1000;
    HitBox.y = -1000;
    if (NovaHeart != undefined && --NovaHeart.left <= 0) {
        NovaPartyLight_Rise(0);
        return NovaPartyLight_Sing();
    }
    if (NovaLeaves == 1 && global.FadeOut) return;
    NovaPartyLight_Follow();
    if (NovaLeaves > 0 && ++NovaLeaves <= NovaPartyDark) return;
    if (NovaLeaves > 0) NovaPartyLight_Arrive();
    if (!NovaFallen && !away) return NovaPartyLight_Rise(LinkHealth);
    if (NovaWakes > 0) {
        if (NovaWakes == NovaPartyWaking - 20) audio_play_sound(Sound_RevivalPendant, 1, false);
        if (--NovaWakes == 0) return NovaPartyLight_Wake();
    }
    if (NovaPartyLight_FindsFairy()) return;
    if (NovaHelper != noone || NovaHeart != undefined) return;
    NovaGlow = max(0, NovaGlow - 1 / 14);
    if (away) {
        if (NovaPartyLight_IsOne(friend)) return;
        var far = 15 + 11 * NovaPartyLight_Beside(), beside = NovaParts ? 0 : (friend.Facing == LEFT ? far : -far), haste = NovaParts ? 0.16 : 0.08; // home, or only to his side
        x = lerp(x, friend.x + beside, haste);
        y = lerp(y, friend.y - 2, haste);
        return;
    }
    if (!global.Paused) {
        x += (input_check("right") - input_check("left")) * 1.75;
        y += (input_check("down") - input_check("up")) * 1.75;
    }
    var distance = point_distance(friend.x, friend.y, x, y);
    if (distance > NovaPartyLeash) {
        x = friend.x + (x - friend.x) * NovaPartyLeash / distance;
        y = friend.y + (y - friend.y) * NovaPartyLeash / distance;
    }
    var before = beyond_party_turn(NovaLed), left = oCamera.X, top = oCamera.Y, rests = oCamera.RoomTransition == NONE;
    beyond_party_turn(before);
    if (!rests) return;
    x = clamp(x, left + 10, left + CAM_W - 10);
    y = clamp(y, top + 18, top + CAM_H);
}

// A small fairy that he touches gets him up. True if there was one
function NovaPartyLight_FindsFairy() {
    var fairy = NovaFallen ? instance_nearest(x, y, oItem_Fairy) : noone;
    if (fairy == noone || !fairy.Get_Allowed || fairy.ShopItem || point_distance(x, y, fairy.x, fairy.y) > NovaPartyFairy) return false;
    instance_destroy(fairy);
    NovaPartyLight_Rise(8);
    NovaPartyLight_Sing();
    return true;
}

// Where his friend is, or goes, he is as well
function NovaPartyLight_Follow() {
    var friend = global.NovaParty.heroes[NovaLed], before = beyond_party_turn(NovaLed), to = global.TransitionRoomIndex != -1 ? global.TransitionRoomIndex : global.CurrentRoomIndex;
    beyond_party_turn(before);
    FloorLevel = friend.FloorLevel;
    layer = friend.layer;
    if (NovaLeaves > 0) {
        var far = point_distance(friend.x, friend.y, x, y), share = far > NovaPartyLeash ? NovaPartyLeash / far : 1; // he comes from there
        x = lerp(friend.x, x, share);
        y = lerp(friend.y, y, share);
    }
    if (to == global.CurrentRoomIndex || to < 0) return;
    var from = global.CurrentRoomIndex;
    oCamera.SetCurrentRoom(to);
    if (global.Level.Index != DungeonLevel.Start) Dungeon_RoomDeActivate(from);
}

// The circle opens around him at his friend's side
function NovaPartyLight_Arrive() {
    NovaLeaves = 0;
    oRender.FadeIn();
    global.FadeRadiusV = NovaPartyOpens;
}

// He is himself again, with so many hearts and the one that is on its way to him, where his light is or beside his friend
function NovaPartyLight_Rise(hearts) {
    NovaPartyLight_Choose();
    if (NovaLeaves > 0) {
        NovaPartyLight_Follow();
        global.FadeOut = false;
        NovaPartyLight_Arrive();
    }
    var friend = global.NovaParty.heroes[NovaLed], to = [x, y];
    FloorLevel = friend.FloorLevel;
    if (!NovaParty_CanStand(x, y) || NovaPartyFriends_IsWall(x, y)) {
        var way = NovaParty_WayOut(friend);
        to = way == undefined ? [friend.x, friend.y] : [friend.x + way[0] * NovaPartyBeside, friend.y + way[1] * NovaPartyBeside];
    }
    beyond_party_light(false);
    if (NovaFallen) {
        var items = global.Inventory.ItemData;
        items[ItemClass.Heart].Amount = min(hearts + (NovaHeart == undefined ? 0 : NovaHeart.gift), items[ItemClass.HeartPiece].Amount);
        audio_play_sound(Sound_FairyGet, 1, false);
        global.NovaParty.comes[beyond_party_now()] = [to[0], to[1], current_time, NovaPartyLook_Colour(beyond_party_now())];
        NovaRose = current_time;
    }
    NovaHeart = undefined;
    NovaHelper = noone;
    NovaFallen = false;
    NovaWakes = 0;
    NovaPartyFriends_Stand(to[0], to[1]);
    FallSpawnX = friend.FallSpawnX;
    FallSpawnY = friend.FallSpawnY;
    FallSpawnFloorLevel = friend.FallSpawnFloorLevel;
    FallSpawnFacing = friend.FallSpawnFacing;
    LinkEnableFlashing();
}

// ---- The friend helps

// The nearest of those whom he could get up now, or noone. From foot to foot so it reaches as far from each side. Once he has begun, he finishes with the same friend.
function NovaPartyLight_Near() {
    if (ItemHolding != noone || LinkHealth <= 0) return noone;
    if (NovaHelps != noone) return NovaHelps;
    var others = NovaParty_Others(), nearest = noone, reach = NovaPartyReach;
    for (var i = 0; i < array_length(others); i++) {
        var friend = others[i];
        if (!NovaPartyLight_IsOne(friend) || !friend.NovaFallen || friend.NovaLeaves > 0 || friend.NovaHeart != undefined || friend.NovaWakes > 0 || friend.NovaHelper != noone) continue;
        if (array_length(others) > 1 && NovaParty_RoomOf(NovaParty_PlaceOf(friend)) != global.CurrentRoomIndex) continue;
        var far = point_distance(x, y, friend.x, friend.y);
        if (far <= reach) {
            nearest = friend;
            reach = far;
        }
    }
    return nearest;
}

// One heart, or half of what he still has, in whole quarters. His last quarter stays with him.
function NovaPartyLight_Gift() { return LinkHealth > 1 ? 1 : floor(LinkHealth * 2) / 4; }

function NovaPartyLight_BeginHelp(friend) {
    if (NovaRaises > 0) return;
    var dx = friend.x - x, dy = friend.y - y;
    Facing = abs(dx) > abs(dy) ? (dx < 0 ? LEFT : RIGHT) : (dy < 0 ? UP : DOWN);
    UpdateSprites();
    NovaHelps = friend;
    friend.NovaHelper = id;
    NovaRaises = 1;
    NovaPartyLight_Grow();
}

function NovaPartyLight_StopHelping() {
    if (NovaHelps != noone) NovaHelps.NovaHelper = noone;
    NovaHelps = noone;
    NovaRaises = 0;
}

// A little light and the first sound in the very step of the press.
function NovaPartyLight_Grow() {
    var part = NovaRaises / NovaPartyHelp;
    NovaHelps.NovaGlow = max(NovaHelps.NovaGlow, 0.25 + 0.75 * part);
    if ((NovaRaises - 1) mod 15 == 0) audio_play_sound(Sound_NovaFair_Note, 1, false, 0.35, 0, 0.8 + part * 0.75);
}

function NovaPartyLight_Raise() {
    if (NovaRaises <= 0) return;
    var friend = NovaHelps;
    if (!NovaPartyLight_IsOne(friend) || friend.NovaHelper != id || State == LinkState.Hit || State == LinkState.Falling || ItemHolding != noone
        || LinkHealth <= 0 || point_distance(x, y, friend.x, friend.y) > NovaPartyReach) return NovaPartyLight_StopHelping();
    NovaRaises++;
    NovaPartyLight_Grow();
    if (NovaRaises < NovaPartyHelp) return;
    NovaPartyLight_StopHelping();
    var cost = NovaPartyLight_Gift();
    if (cost > 0) HealthAdd(-cost);
    friend.NovaHeart = {gift: cost > 0 ? cost : 1, cost: cost, left: NovaPartyHeartFlies, x: x, y: y, from: beyond_party_now()};
    friend.NovaLed = beyond_party_now();
}

// How far such a heart has come, from 0 to 1, and how high over the straight way it is
function NovaPartyLight_HeartWay(flies) {
    var part = 1 - flies.left / NovaPartyHeartFlies;
    return [part * part * (3 - 2 * part), sin(part * pi)];
}

// Of oLink: a small fairy helps whoever has fallen in his room and is nearest, or `everybody` the great one and a night in the tent. True if somebody had, and stands there again
function NovaPartyLight_RaiseWith(hearts, everybody = false, sings = true) {
    var others = NovaParty_Others(), here = global.CurrentRoomIndex, found = [];
    for (var i = 0; i < array_length(others); i++) {
        var friend = others[i];
        if (!NovaPartyLight_IsOne(friend) || !friend.NovaFallen || !NovaParty_Has(friend.NovaLed) || NovaParty_RoomOf(friend.NovaLed) != here) continue;
        var far = point_distance(x, y, friend.x, friend.y), place = 0;
        while (place < array_length(found) && found[place].far <= far) place++;
        array_insert(found, place, {hero: friend, far: far});
    }
    if (array_length(found) == 0) return false;
    if (!everybody) array_resize(found, 1);
    for (var i = 0; i < array_length(found); i++) with (found[i].hero) NovaPartyLight_Rise(hearts);
    if (sings) NovaPartyLight_Sing();
    return true;
}

// A fairy is there for everybody who is with her
function NovaPartyLight_HealWith(hearts) {
    if (!NovaParty_IsOn()) return;
    NovaPartyLight_RaiseWith(hearts, true);
    var here = global.CurrentRoomIndex, before = beyond_party_now();
    for (var i = 0; i >= 0; i = beyond_party_next(i)) if (i != before) {
        beyond_party_turn(i);
        if (global.CurrentRoomIndex == here) HealthAdd(hearts, false);
    }
    beyond_party_turn(before);
}

// The first tones of the fairies' song. The one of the room is quiet as long as they are there (NovaPartyScene_SetLoudness), and where the fairies live it is their own
function NovaPartyLight_Sing() {
    var party = global.NovaParty;
    if (oMusic.SongPlaying_Index == SongIndex.Fairy) return;
    if (party.sings > 0) audio_stop_sound(party.song);
    party.song = audio_play_sound(Music_Fairy_Intro, 1, false);
    party.sings = NovaPartySong;
}

// In each step
function NovaPartyLight_GoOnSinging() {
    var party = global.NovaParty;
    if (party.sings <= 0) return;
    if (--party.sings == 0) return audio_stop_sound(party.song);
    if (!audio_is_playing(party.song)) {
        party.song = audio_play_sound(Music_Fairy_Main, 1, false);
        if (party.sings < NovaPartySongFades) audio_sound_gain(party.song, party.sings / NovaPartySongFades, 0);
    }
    if (party.sings <= NovaPartySongFades) audio_sound_gain(party.song, party.sings / NovaPartySongFades, 0);
}

function NovaPartyLight_EndSong() {
    if (global.NovaParty.sings > 0) audio_stop_sound(global.NovaParty.song);
    global.NovaParty.sings = 0;
}

// ---- What one sees of them

// Before each picture: there is one lamp, and whoever has none is seen in the light of a friend's as long as both are in one room. His own numbers are the same then,
// and a fourth one says that they are not his
function NovaPartyLight_Share() {
    var before = beyond_party_now(), heroes = [];
    for (var i = 0; i >= 0; i = beyond_party_next(i)) {
        beyond_party_turn(i);
        array_push(heroes, {has: global.Inventory.ItemData[ItemClass.Lamp].Index != -1, room: global.CurrentRoomIndex, place: global.LinkLight_Pos, colour: global.LinkLight_RGB});
    }
    beyond_party_turn(before);
    for (var i = 0; i < array_length(heroes); i++) {
        var hero = heroes[i], friend = undefined;
        for (var n = 0; !hero.has && friend == undefined && n < array_length(heroes); n++) if (heroes[n].has && heroes[n].room == hero.room) friend = heroes[n];
        hero.place[3] = friend != undefined;
        if (friend == undefined) continue;
        array_copy(hero.place, 0, friend.place, 0, 3);
        array_copy(hero.colour, 0, friend.colour, 0, 3);
    }
}

// How much of himself somebody without a lamp sees in the dark, wherever his friend is
function NovaPartyLight_Least() {
    var least = NovaParty_IsOn() && global.Inventory.ItemData[ItemClass.Lamp].Index == -1 ? 0.5 : 0;
    return [least, least, least];
}

// Of a light: it flares up as he becomes it, 1 to 0
function NovaPartyLight_Flares() { return sqr(clamp(1 - (current_time - NovaLit) / 420, 0, 1)); }

// Before each picture, in the moment of the first one
function NovaPartyLight_Shine() {
    var before = beyond_party_now();
    for (var i = 0; i < NovaPartyMost; i++) {
        var comes = global.NovaParty.comes[i];
        if (comes == undefined) continue;
        var rises = array_length(comes) > 3, age = (current_time - comes[2]) / (rises ? 1300 : 700); // whoever gets up does so in his colour
        if (age < 1) beyond_party_shine(NovaPartyShine.Comes + i, comes[0], comes[1], GetFloorLevelID(comes[0], comes[1]) == LOWER, 14, rises ? 150 : 110, merge_color(c_white, rises ? comes[3] : NovaGold, 0.6),
            2.6 * sqr(1 - age), 9 * (1 - age));
    }
    for (var i = 0; i >= 0; i = beyond_party_next(i)) {
        beyond_party_turn(i);
        var colour = NovaPartyLook_Colour(i), hero = oLink.id;
        if (hero.NovaDoes == NovaPartyDoes.Floats && hero.NovaHome < NovaPartyHome) {
            var over = 15 + 2 * sin(current_time / 340 + i), raised = hero.NovaHeart != undefined ? 1 : hero.NovaGlow, flares = 0;
            with (hero) flares = NovaPartyLight_Flares();
            beyond_party_shine(NovaPartyShine.Hero + i, hero.x, hero.y, hero.FloorLevel == LOWER, over, 52 + 30 * raised + 40 * flares, merge_color(colour, c_white, max(0.6 * raised, 0.4 * flares)),
                1.1 + 0.9 * raised + 1.3 * flares, 3.6 + 2.5 * raised + 5 * flares);
        }
        // At the frame of the door in which one waits glow the lights of those who are missing, one over the other
        if (hero.NovaWaits == noone || !instance_exists(hero.NovaWaits)) continue;
        var line = NovaPartyDoors_Line(hero.NovaWaits);
        if (line[0] != hero) continue;
        var place = NovaPartyDoors_Frame(hero.NovaWaits), missing = NovaPartyDoors_Missing(hero.NovaWaits);
        for (var n = 0; n < array_length(missing); n++) beyond_party_shine(NovaPartyShine.Door + missing[n], place[0], place[1], hero.FloorLevel == LOWER, 17 + 11 * n + sin(current_time / 300 + n), 44,
            NovaPartyLook_Colour(missing[n]), 1.0 + 0.2 * sin(current_time / 230 + n), 3.4);
    }
    beyond_party_turn(before);
}

// Of oLink: the pendant over him, and in the flat picture himself
function NovaPartyLight_Draw() {
    if (NovaWakes > 0) draw_sprite(sItem_Pendant, Pendant.Revival, x + 4, y - 14 - 12 * (1 - NovaWakes / NovaPartyWaking));
    if (NovaHD_On() || NovaHome >= NovaPartyHome) return;
    var colour = NovaPartyLook_Colour(beyond_party_now()), over = 15 + 2 * sin(current_time / 340), large = 1 + 0.8 * NovaPartyLight_Flares();
    gpu_set_blendmode(bm_add);
    for (var i = 0; i < 5; i++) {
        draw_set_alpha(0.16 + 0.1 * i);
        draw_set_color(i < 4 ? colour : c_white);
        draw_circle(x, y - over, (11 - 2.2 * i) * large, false);
    }
    draw_set_alpha(1);
    draw_set_color(c_white);
    gpu_set_blendmode(bm_normal);
}

// The light that waits belongs to the picture alone. Like the crystal it follows the hero's feet in either view.
function NovaPartyLight_Invite(layout) {
    var light = global.NovaInvitation, slot = beyond_party_invitation();
    if (slot < 0 || !light.quiet || NovaParty_IsOn() || NovaContextBlocked()) return;
    var scale = NovaStatus_Scale(layout), feet = NovaHD_Point(oLink.x, oLink.y);
    var x = feet[0] * layout.world_x / scale, y = feet[1] * layout.world_y / scale;
    NovaUI_BeginWorld(layout.world_left, layout.world_top, scale);
    var hints = [NovaHint_Join(slot)], size = NovaHint_StripSize(hints);
    var there = NovaThing_Join(layout, scale, size, x, y);
    if (there <= 0) {
        NovaUI_End();
        return;
    }
    var box = light.box, to_x = box[0] + box[2] / 2, to_y = box[1] + size[1] + 12;
    var out = NovaUI_Ease(clamp(min(light.age, beyond_party_remaining()) / 30, 0, 1));
    var breath = sin(current_time / 330), colour = NovaPartyLook_Colour(beyond_party_size());
    x = lerp(x, to_x + 1.5 * sin(current_time / 570), out);
    y = lerp(y - 12, to_y - 2 * breath, out) - 9 * sin(pi * out);
    global.NovaUI.alpha = out * there;
    NovaUI_Shade(x, y, 0, 0, 18 + breath, 0.48, colour);
    NovaUI_Shade(x, y, 0, 0, 10, 0.92, colour);
    gpu_set_blendmode(bm_add);
    NovaUI_Shade(x, y, 0, 0, 7, 1, colour);
    NovaUI_Shade(x, y, 0, 0, 4.5, 1, c_white);
    gpu_set_blendmode(bm_normal);
    global.NovaUI.alpha = there * NovaUI_Ease(max(0, 2 * out - 1));
    NovaHint_DrawStrip(hints, box[0] + size[0], box[1] + size[1] / 2, size[0]);
    NovaUI_End();
}
