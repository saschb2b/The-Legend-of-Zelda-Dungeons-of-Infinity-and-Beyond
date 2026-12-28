// Somebody who has fallen while his friend still stands is a small light in his colour. So is somebody whose controller is off, until it is there again.
//
// A light floats, sees, and cannot be hurt, and it stays near his friend, through every door. If he falls in another room a circle closes around him there, as before the
// stairs of a house, and opens at his friend's side. One press beside the crystal begins a second of help.
// The friend gives him one of his hearts, or part of one. It flies over to him, his light grows, and the first tones of the fairies' song are there while everything goes on. A small
// fairy that one of them touches, the great one and a night in the tent get him up, too. When both have fallen the adventure is over, as it is for one alone.
//
// The lights are lamps of the picture (beyond_party_shine), so they fall on floors and walls. In the flat picture they are drawn here.

#macro NovaPartyLeash 84      // pixels that a light may be away from his friend
#macro NovaPartyReach 26      // and so near his friend has to be to help him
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

enum NovaPartyShine { Comes, Door, Hero } // numbers of the lights. The last ones are the heroes'

function NovaPartyLight_IsOne(hero) { return hero != noone && hero.NovaDoes == NovaPartyDoes.Floats; }

// ---- Functions of oLink, in his moment

// Whether nobody plays him now. The first one is there again as soon as he uses anything else, be it a key
function NovaPartyLight_IsAway() { return NovaAway || !beyond_party_here() || NovaPad_Lost() > 0; }

// His last heart is gone. True if he becomes a light and nothing else
function NovaPartyLight_Falls() {
    if (!NovaParty_IsOn()) return false;
    if (NovaDoes == NovaPartyDoes.Floats) return true;
    var friend = NovaParty_Other();
    if (NovaPartyLight_IsOne(friend) && friend.NovaHeart != undefined) with (friend) NovaPartyLight_Rise(0); // that heart was on its way already
    if (NovaPartyLight_IsOne(friend)) return false;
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
    var friend = NovaParty_Other();
    if (friend.ItemHolding == id) friend.ItemHolding = noone;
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
    NovaWaits = noone;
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
    var here = global.CurrentRoomIndex, before = beyond_party_turn(1 - beyond_party_now());
    NovaLeaves = global.CurrentRoomIndex == here ? 0 : 1;
    beyond_party_turn(before);
    if (NovaLeaves == 0) return;
    oRender.FadeOut();
    global.FadeRadius = NovaPartyCircle;
    global.FadeRadiusV = NovaPartyCloses;
}

// He floats where he wants, but not far from his friend, and never out of his picture. Whoever is away stays at his side, or where he is if that one is a light as well
function NovaPartyLight_Float() {
    var friend = NovaParty_Other(), away = NovaPartyLight_IsAway();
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
        var goes = beyond_party_now() > 0 && global.NovaParty.parts, beside = goes ? 0 : (friend.Facing == LEFT ? 15 : -15), haste = goes ? 0.16 : 0.08; // home, or only to his side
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
    var before = beyond_party_turn(1 - beyond_party_now()), left = oCamera.X, top = oCamera.Y, rests = oCamera.RoomTransition == NONE;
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
    var friend = NovaParty_Other(), before = beyond_party_turn(1 - beyond_party_now()), to = global.TransitionRoomIndex != -1 ? global.TransitionRoomIndex : global.CurrentRoomIndex;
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
    if (NovaLeaves > 0) {
        NovaPartyLight_Follow();
        global.FadeOut = false;
        NovaPartyLight_Arrive();
    }
    var friend = NovaParty_Other(), to = [x, y];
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
        global.NovaParty.comes = [to[0], to[1], current_time, NovaPartyLook_Colour(beyond_party_now())];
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

// From foot to foot so it reaches as far from each side. Once somebody has begun, he finishes with the same friend.
function NovaPartyLight_Near() {
    if (ItemHolding != noone || LinkHealth <= 0) return noone;
    if (NovaHelps != noone) return NovaHelps;
    var nearest = noone, reach = NovaPartyReach;
    for (var i = 0; i < beyond_party_size(); i++) {
        var friend = global.NovaParty.heroes[i];
        if (!NovaPartyLight_IsOne(friend) || !friend.NovaFallen || friend.NovaLeaves > 0 || friend.NovaHeart != undefined || friend.NovaWakes > 0 || friend.NovaHelper != noone) continue;
        var far = point_distance(x, y, friend.x, friend.y);
        if (far <= reach) {
            nearest = friend;
            reach = far;
        }
    }
    return nearest;
}

function NovaPartyLight_CanRaise() { return NovaPartyLight_Near() != noone; }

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
    friend.NovaHeart = {gift: cost > 0 ? cost : 1, cost: cost, left: NovaPartyHeartFlies, x: x, y: y};
}

// How far such a heart has come, from 0 to 1, and how high over the straight way it is
function NovaPartyLight_HeartWay(flies) {
    var part = 1 - flies.left / NovaPartyHeartFlies;
    return [part * part * (3 - 2 * part), sin(part * pi)];
}

// Of oLink: a fairy helps, or a night in the tent. True if his friend had fallen and stands there again
function NovaPartyLight_RaiseWith(hearts, sings = true) {
    if (!NovaParty_IsOn()) return false;
    var friend = NovaParty_Other();
    if (!NovaPartyLight_IsOne(friend) || !friend.NovaFallen) return false;
    with (friend) NovaPartyLight_Rise(hearts);
    if (sings) NovaPartyLight_Sing();
    return true;
}

// A fairy is there for both who are with her
function NovaPartyLight_HealWith(hearts) {
    if (!NovaParty_IsOn()) return;
    NovaPartyLight_RaiseWith(hearts);
    var here = global.CurrentRoomIndex, before = beyond_party_turn(1 - beyond_party_now());
    if (global.CurrentRoomIndex == here) HealthAdd(hearts, false);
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

// Before each picture: there is one lamp, and whoever has none is seen in the light of his friend's as long as both are in one room. His own numbers are the same then,
// and a fourth one says that they are not his
function NovaPartyLight_Share() {
    var before = beyond_party_now(), heroes = [];
    for (var i = 0; i < beyond_party_size(); i++) {
        beyond_party_turn(i);
        array_push(heroes, {has: global.Inventory.ItemData[ItemClass.Lamp].Index != -1, room: global.CurrentRoomIndex, place: global.LinkLight_Pos, colour: global.LinkLight_RGB});
    }
    beyond_party_turn(before);
    for (var i = 0; i < 2; i++) {
        var hero = heroes[i], friend = heroes[1 - i], borrows = !hero.has && friend.has && hero.room == friend.room;
        hero.place[3] = borrows;
        if (!borrows) continue;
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
    var comes = global.NovaParty.comes, before = beyond_party_now();
    if (comes != undefined) {
        var rises = array_length(comes) > 3, age = (current_time - comes[2]) / (rises ? 1300 : 700); // whoever gets up does so in his colour
        if (age < 1) beyond_party_shine(NovaPartyShine.Comes, comes[0], comes[1], GetFloorLevelID(comes[0], comes[1]) == LOWER, 14, rises ? 150 : 110, merge_color(c_white, rises ? comes[3] : NovaGold, 0.6),
            2.6 * sqr(1 - age), 9 * (1 - age));
    }
    for (var i = 0; i < beyond_party_size(); i++) {
        beyond_party_turn(i);
        var colour = NovaPartyLook_Colour(i), hero = oLink.id;
        if (hero.NovaDoes == NovaPartyDoes.Floats && !(i > 0 && NovaPartySight_IsHome())) {
            var over = 15 + 2 * sin(current_time / 340 + i), raised = hero.NovaHeart != undefined ? 1 : hero.NovaGlow, flares = 0;
            with (hero) flares = NovaPartyLight_Flares();
            beyond_party_shine(NovaPartyShine.Hero + i, hero.x, hero.y, hero.FloorLevel == LOWER, over, 52 + 30 * raised + 40 * flares, merge_color(colour, c_white, max(0.6 * raised, 0.4 * flares)),
                1.1 + 0.9 * raised + 1.3 * flares, 3.6 + 2.5 * raised + 5 * flares);
        }
        // At the frame of the door in which one waits glows the light of the other one
        if (hero.NovaWaits != noone && instance_exists(hero.NovaWaits)) {
            var place = NovaPartyDoors_Frame(hero.NovaWaits);
            beyond_party_shine(NovaPartyShine.Door, place[0], place[1], hero.FloorLevel == LOWER, 17 + sin(current_time / 300), 44, NovaPartyLook_Colour(1 - i), 1.0 + 0.2 * sin(current_time / 230), 3.4);
        }
    }
    beyond_party_turn(before);
}

// Of oLink: the pendant over him, and in the flat picture himself
function NovaPartyLight_Draw() {
    if (NovaWakes > 0) draw_sprite(sItem_Pendant, Pendant.Revival, x + 4, y - 14 - 12 * (1 - NovaWakes / NovaPartyWaking));
    if (NovaHD_On() || (beyond_party_now() > 0 && NovaPartySight_IsHome())) return;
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
