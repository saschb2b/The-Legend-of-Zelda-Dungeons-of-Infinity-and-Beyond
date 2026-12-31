// Up to four heroes in one adventure, on one couch. Whoever picks up a further controller, or takes the keys beside a controller, and presses something steps out of
// Link beside him and plays along, without a page and without a question. The dungeon stays the one that it is.
//
// The engine says whose moment it is (engine/world/party.h): in every event oLink, global.Inventory and the like mean one hero and what is his. Here is what
// each of them has for himself, and what happens when somebody comes, goes, or takes a stair. The rest:
//
//   NovaPartyPads     who plays with which controller, or with the keys
//   NovaPartyWire     or each of them on a device of his own
//   NovaPartySight    one picture for all who are together, a part of the screen for each of these pictures otherwise
//   NovaPartyStatus   what one sees of each of them beside a common picture
//   NovaPartyLook     what each of them wears
//   NovaPartyLight    who has fallen, or whose controller is off, is a small light
//   NovaPartyCrystal  the sign in which one sees who has fallen
//   NovaPartyFriends  they push, lift and throw each other
//   NovaPartyBags     who has what, and how one gives another one something
//   NovaPartyDoors    stairs, bosses and tents wait for all of them
//   NovaPartyFoes     some enemies more where several are
//   NovaPartyScenes   whoever talks with one of them, holds him or gives him something goes on with him. And the music
//
// Each of them has a place, from 0 on. It stays his until he goes, whoever else comes and goes, and says everywhere who he is: his colour, his corner of the picture,
// his controller. The first one is always there, for it is his adventure, and whoever comes takes the first place that is empty. So
//
//   for (var i = 0; i >= 0; i = beyond_party_next(i))
//
// goes through all who are there. Alone nothing of this happens.

#macro NovaPartyMost 4       // places. How many of them are open says beyond_party_most, and how many of those on this screen beyond_party_fits
#macro NovaPartyPatience 1800 // steps that somebody who has pressed a button waits for a moment in which he can come in
#macro NovaPartySteps 20     // a third of a second: so long he steps out of his friend, and the pictures open and close
#macro NovaPartyBeside 18    // pixels to where he stands then
#macro NovaPartyHome 24      // steps in which the light of whoever steps back flies into the first one, while its picture closes
#macro NovaPartyGlow 42      // and so long that flashes up
#macro NovaPartyPocket 1200  // more places than this, eight by eight pixels each, are no pocket

// `step`: one count for all heroes, so a group in flight moves only once.
// `wish`: the slot of a controller or NovaPartyKeys, and `waits` how long it is still heard. `comes`: where each of them came in last, and when, as [x, y, time], or got up, with his colour.
// `heroes`: their oLinks by their places, or noone. `goes`: all of them go through the same door now, and `row` in which order (NovaPartyDoors.gml), of which one hears `tickets`.
// `descends`: they are on their way to the next floor. `sleeps`: all are in the tent. `lonely`: the last one has gone, and the first one may stand where only he could get him out.
// `saved`: what those had who played along when the adventure was saved, until they are there again. `calm`: for so many steps all who are in the room of this one have been there.
// `loud`: how loud the music is, 1 alone. `lit`: the slots of the controllers that shine in their colours. `song`: the fairies' one for whoever gets up, for `sings` more steps
// `knocked`: when somebody has last pressed a button for whom there was no place
global.NovaParty = {step: 0, wish: -1, waits: 0, comes: array_create(NovaPartyMost, undefined), heroes: array_create(NovaPartyMost, noone), goes: false, row: [], tickets: 0, descends: false, sleeps: false,
    lonely: false, saved: [], calm: array_create(NovaPartyMost, 0), loud: 1, lit: array_create(NovaPartyMost, -1), song: noone, sings: 0, knocked: -10000};

function NovaParty_IsOn() { return beyond_party_size() > 1; }

// The oLinks of all but the one whose moment it is, by their places
function NovaParty_Others() {
    var others = [];
    if (!NovaParty_IsOn()) return others;
    var me = beyond_party_now(), heroes = global.NovaParty.heroes;
    for (var i = 0; i >= 0; i = beyond_party_next(i)) if (i != me && heroes[i] != noone) array_push(others, heroes[i]);
    return others;
}

// Whether somebody plays at this place, and at which one this oLink does, or -1
function NovaParty_Has(who) { return who >= 0 && who < NovaPartyMost && global.NovaParty.heroes[who] != noone; }
function NovaParty_PlaceOf(hero) {
    var heroes = global.NovaParty.heroes;
    for (var i = 0; i < NovaPartyMost; i++) if (heroes[i] != noone && heroes[i] == hero) return i;
    return -1;
}

// The room in which this one is
function NovaParty_RoomOf(who) {
    var before = beyond_party_turn(who), index = global.CurrentRoomIndex;
    beyond_party_turn(before);
    return index;
}

// Whether another one plays on while the one whose moment it is has a page open
function NovaParty_PlaysOn() {
    var others = NovaParty_Others();
    for (var i = 0; i < array_length(others); i++) if (!NovaPartyLight_IsOne(others[i])) return true;
    return false;
}

// Whether somebody steps back right now
function NovaParty_Parts() {
    var heroes = global.NovaParty.heroes;
    for (var i = 1; i < NovaPartyMost; i++) if (heroes[i] != noone && heroes[i].NovaParts) return true;
    return false;
}

// The one of this place steps back. The first one sends home all whom nobody plays
function NovaParty_Part(who) {
    var parts = who == 0 ? NovaParty_WhoIsAway() : (NovaParty_Has(who) ? [who] : []);
    for (var i = 0; i < array_length(parts); i++) global.NovaParty.heroes[parts[i]].NovaParts = true;
}

// The places of those whom nobody plays, unless they are on their way home already
function NovaParty_WhoIsAway() {
    var before = beyond_party_now(), away = [];
    for (var i = beyond_party_next(0); i >= 0; i = beyond_party_next(i)) {
        beyond_party_turn(i);
        with (oLink) if (!NovaParts && NovaPartyLight_IsAway()) array_push(away, i);
    }
    beyond_party_turn(before);
    return away;
}

// In each step, in the moment of each hero, before anything else of his
function NovaParty_Step() {
    if (global.NovaOpenGame != undefined) {
        NovaOpen_Step();
        return;
    }
    if (beyond_party_now() == 0 && NovaParty_IsOn()) global.NovaParty.step++;
    NovaPartyScene_Step();
    if (NovaParty_IsOn()) {
        NovaPartyPads_Shine();
        if (beyond_party_now() > 0) {
            NovaPartyPads_Step();
            NovaGuest_Step();
        }
        // If nobody else plays on the game stops for the first one, as it does for somebody who is alone (NovaLost.gml)
        if (beyond_party_now() > 0 || NovaParty_PlaysOn()) with (oLink) if (NovaDoes != NovaPartyDoes.Floats && NovaPartyLight_IsAway() && NovaPartyLight_CanBecome()) NovaPartyLight_Become();
    }
    if (beyond_party_now() > 0) return;
    if (!instance_exists(oLink) || !is_struct(global.Level) || NovaBench_Runs()) return;
    var party = global.NovaParty;
    for (var i = beyond_party_next(0); i >= 0; i = beyond_party_next(i)) if (party.heroes[i].NovaParts) NovaParty_GoHome(i);
    if (party.lonely && !NovaParty_IsOn() && NovaParty_IsCalm()) NovaParty_LetOut();
    NovaPartyFoes_Step();
    if (array_length(party.saved) > 0) {
        NovaParty_Come(-1);
        return;
    }
    if (beyond_party_size() < NovaParty_Places() || NovaPartyPads_FindEmpty() >= 0) NovaParty_Listen(!NovaParty_IsOn() && instance_exists(oMenu_Game), NovaPartyPads_Quiet());
    else {
        party.wish = -1;
        if (beyond_party_knocks()) party.knocked = current_time; // one more than there are places for (NovaPartySight_DrawFull)
    }
    if (party.wish < 0) return;
    var empty = NovaPartyPads_FindEmpty();
    if (empty >= 0) {
        var before = beyond_party_turn(empty);
        NovaPartyPads_Take(party.wish);
        with (oLink) NovaAway = false;
        beyond_party_turn(before);
        party.wish = -1;
    } else for (var i = 0; i >= 0 && party.wish >= 0; i = beyond_party_next(i)) { // out of the first one, or of another one as long as something holds him
        beyond_party_turn(i);
        if (NovaParty_Come(party.wish) >= 0) party.wish = -1;
        beyond_party_turn(0);
    }
}

// In each step in which somebody may press something on a further controller, or on the keys, to come in. That begins on the way into an adventure (NovaFirst, NovaFlight, NovaReturn): there he
// is too early, but he has pressed it, and whoever began the adventure keeps his own controller. `in_page`: somebody who is alone has the pause page open, where he may take up
// another one, or go on with keys
function NovaParty_Listen(in_page = false, invite = false) {
    beyond_party_open(in_page, invite);
    var light = global.NovaInvitation;
    light.quiet = invite && beyond_party_invitation() >= 0;
    if (light.quiet) {
        if (light.age++ == 0) light.spot = NovaThing_NewSpot();
        NovaPartyPads_Count(false);
    } else light.age = 0;
    if (global.NovaParty.wish >= 0 && --global.NovaParty.waits <= 0) global.NovaParty.wish = -1;
    var slot = beyond_party_newcomer();
    if (slot < 0) return;
    if (slot != NovaPartyKeys && slot != NovaPartyWire && global.NovaParty.wish != slot) NovaPulse(0.15, 0.4, slot);
    global.NovaParty.wish = slot;
    global.NovaParty.waits = NovaPartyPatience;
}

// ---- What each of them has for himself

#macro NovaPartyObjects [oLink, oCamera, oDialogueBox, oDialogueBox_Msg, oDialogueBox_Chess, oInventory, oInventoryFull, oMap, oMenu_Game, oLinkDeath, oLinkRevive, oPendantAlert, oSave, oChessBoard]
// Whatever runs around on the screen of a machine that he plays
#macro NovaPartyPlays [oPitfall_Harry, oPitfall_Bat, oPitfall_Eagle, oPitfall_Frog, oPitfall_Scorpion, oPitfall_Gold, oPitfall_Ring, oZerberk_Hero, oZerberk_Laser, oZerberk_Robot, oZerberk_Robot_Destroyed, oZerberk_MiniArcade, oZerberk_MiniArcade_Game, oZerberk_MiniArcade_Ship, oZerberk_MiniArcade_Laser, oZerberk_MiniArcade_Explosion, oZerberk_MiniArcade_Alien1, oZerberk_MiniArcade_Alien2, oZerberk_MiniArcade_Alien3, oZerberk_MiniArcade_Alien4]

// Before the second one comes. Everything begins for whoever comes as it is for the one out of whom he steps
function NovaParty_Begin() {
    beyond_party_own("Inventory", "CurrentRoom", "CurrentRoomIndex", "CurrentRoomX", "CurrentRoomY", "CurrentRoomW", "CurrentRoomH", "TransitionRoom", "TransitionRoomIndex",
        "Paused", "InventoryInst", "MapInst", "MenuInst", "DB_Inst", "DB_ExitCode", "DB_MsgBoxQueue", "LinkDead", "InWaterSprite", "MapHidden",
        "Cursed", "CurseTask", "CurseTaskCount", "CurseTaskItem", "CurseTaskStr", "CurseEffect", "CurseEffectStr", "CurseLastEffect", "CurseLastTask", "CurseLastTaskItem",
        "Arcade_ActiveInst", "ArcadeVP_Show", "ArcadeVP_Surface", "ArcadeVP_Sizes", "ArcadeCam_W", "ArcadeCam_H", "ArcadeVP_RenderX", "ArcadeVP_RenderY", "ArcadeVP_RenderW", "ArcadeVP_RenderH", "FadeIn", "FadeOut", "FadeRadius", "FadeRadiusV", "RoomFadeBlackOut", "MosaicDo", "LinkLight_Pos", "LinkLight_RGB",
        "LinkCharacterPal", "NovaKnown", "NovaPulsePad", "NovaPulseEnd");
    beyond_party_own("NovaMenuPage", "NovaMenuMotion", "NovaMenuLight", "NovaMenuDialog", "NovaMenuLast"); // all of them may have a page open,
    NovaUI_Init();
    beyond_party_own_in(global.NovaUI, "backdrop", "backdrop_ends"); // each before his own room
    beyond_party_own_in(global.ItemData[ItemClass.Arrows], "Type"); // they lie in the bag until somebody has a quiver
    beyond_party_own_in(global.ItemData[ItemClass.Bombs], "Type");
    beyond_party_own_in(oRender.id, "Mosaic_SizeIndex", "Mosaic_Size", "Mosaic_SizeDir", "Mosaic_Speed", "Mosaic_Type", "Mosaic_Warp", "HeatDo", "HeatIndex", "HeatIndexDir",
        "NovaShownWidth", "NovaShownHeight", "NovaShownLeft", "NovaShownTop", "NovaTransitionHUD", "NovaContext", "Message", "Status", "Known", "Sides", "PlaceAbove", "PlaceFloor",
        "Over", "Prices", "Alerts", "Claw", "Tube", "PromptBox", "Passing", "PlaceMotion");
    beyond_party_own_in(oHUD.id, "AddHealth", "AddHealthSoundCounter", "AddMagic", "AddMagicSoundCounter", "AddRupees", "AddRupeesCount", "HealthLowPulse", "HealthLowPulseDir",
        "HealthLowPulseColor", "RupeesStr", "CheckPendentSecret", "MagicW", "AttackColor", "DefenseColor", "ArrowsColor", "BombsColor", "MapOwned", "CompassOwned", "DirectionPendant",
        "DrawMap", "DrawCompass");
    NovaPartyPads_Own();
    oRender.Sides.open = global.Users[global.UserIndex].Prefs[Pref.HUD];
    var objects = NovaPartyObjects, plays = NovaPartyPlays;
    for (var i = 0; i < array_length(objects); i++) beyond_party_object(objects[i]);
    for (var i = 0; i < array_length(plays); i++) beyond_party_object(plays[i]);
    beyond_party_turns(oGame, oRender, oHUD);
    // What he makes of these is his. All else that lies in a room or runs around there is everybody's
    var tools = [oLink_HitBox, oSword, oSwordBeam, oBoomerang, oHookshot, oRod_Cane, oRodBeam, oCaneBeam, oCape, oArrow, oPowder, oMedallion, oFireTower_MultiExplosion, oFireTower, oMultiExplosion_Large, oNovaDraught];
    for (var i = 0; i < array_length(tools); i++) beyond_party_tools(tools[i]);
    objects = array_concat(objects, tools);
    for (var i = 0; i < array_length(objects); i++) with (objects[i]) beyond_party_give(id, 0);
    beyond_party_hero(0, oLink.id);
}

// He begins with nothing open, and nothing holds him
function NovaParty_Clear() {
    global.Paused = false;
    global.InventoryInst = noone;
    global.MapInst = noone;
    global.MenuInst = noone;
    global.DB_Inst = noone;
    global.DB_ExitCode = 0;
    global.DB_MsgBoxQueue = ds_queue_create();
    global.LinkDead = false;
    global.Cursed = false;
    global.Arcade_ActiveInst = noone;
    global.ArcadeVP_Show = false;
    global.ArcadeVP_Surface = -1;
    global.ArcadeVP_Sizes = array_create(4);
    global.TransitionRoom = -1;
    global.TransitionRoomIndex = -1;
    global.FadeIn = false;
    global.FadeOut = false;
    global.RoomFadeBlackOut = false;
    global.MosaicDo = false;
    global.LinkLight_Pos = [global.LinkLight_Pos[0], global.LinkLight_Pos[1], 0, false];
    global.LinkLight_RGB = [0, 0, 0];
    global.NovaMenuPage = "";
    global.NovaMenuMotion = undefined;
    global.NovaMenuLight = undefined;
    global.NovaMenuDialog = undefined;
    global.NovaMenuLast = {picture: -1, motion: undefined, leaves: false};
    global.NovaUI.backdrop = -1;
    global.NovaUI.backdrop_ends = false;
    global.NovaPulsePad = -1;
    oHUD.AddHealth = 0; // what is still being counted for his friend is not his
    oHUD.AddMagic = 0;
    oHUD.AddRupees = 0;
    global.NovaKnown = {player: global.UserIndex, uses: {}, changed: false}; // the hints begin anew for him, and nobody keeps what he knows
}

// ---- Somebody comes in

// Whether somebody can step out of the hero of this moment: he goes where he wants, and nothing holds him or carries him away
function NovaParty_IsCalm() {
    if (global.Paused || global.LinkDead || global.DisableMenus || global.ArcadeVP_Show || global.FadeIn || global.FadeOut || global.RoomFadeBlackOut || global.MosaicDo) return false;
    if (oCamera.RoomTransition != NONE || global.TransitionRoomIndex != -1 || instance_exists(oDialogueBox) || instance_exists(oLinkDeath) || instance_exists(oLinkRevive)) return false;
    return (oLink.State == LinkState.Standing || oLink.State == LinkState.Walking) && !oLink.InDoor && oLink.InDoorPassage == 0 && !oLink.HoldBossCrystal;
}

function NovaParty_IsPit(px, py, level) {
    if (global.Level.Index == DungeonLevel.Start) return false; // the forest has none, and its tiles for them have no numbers
    var upper = tilemap_get_at_pixel(global.TMID_Floor_Upper, px, py), lower = tilemap_get_at_pixel(global.TMID_Floor_Lower, px, py);
    if (upper == 0 && lower == 0) return !(level == UPPER && position_meeting(px, py, oDrawBridgeArea));
    var edges = [global.HoleTileID_TL, global.HoleTileID_ITL, global.HoleTileID_TM, global.HoleTileID_TR, global.HoleTileID_ITR, global.HoleTileID_ML,
        global.HoleTileID_MR, global.HoleTileID_BL, global.HoleTileID_IBL, global.HoleTileID_BM, global.HoleTileID_BR, global.HoleTileID_IBR];
    return array_contains(edges, level == UPPER ? upper : lower);
}

// Of oLink: whether he can stand there, on this floor. Below a walkway there are two of them, and the tiles don't say whether the lower one goes on under the upper one
// or ends at it. `beside`: he comes there from the lower one, and no wall is in between, so it does
function NovaParty_CanStand(px, py, level = FloorLevel, beside = false) {
    return !NovaParty_IsPit(px, py, level) && (GetFloorLevelID(px, py) == level || (beside && level == LOWER)) && NovaParty_IsFree(px, py, level);
}

// And whether no wall is there
function NovaParty_IsFree(px, py, level = FloorLevel) {
    var walls = ds_list_create(), count = instance_place_list(px, py, oWall, walls, false), free = true;
    for (var i = 0; i < count; i++) if (walls[| i].BlockLink && Collision_CheckFloorLevel(level, walls[| i])) free = false;
    ds_list_destroy(walls);
    return free;
}

// Where he stands, or will when he has stepped out of another one: [x, y]
function NovaParty_GoalOf(hero) {
    var left = hero.State == LinkState.AutoMove ? max(hero.AutoMoveFrames, 0) * hero.AutoMoveSpeed : 0;
    return [hero.x + hero.AutoMoveDirX * left, hero.y + hero.AutoMoveDirY * left];
}

// A free place beside a hero, as the way to it: [across, down]. Where somebody else stands only if there is no other one
function NovaParty_WayOut(hero) {
    var ways = [[1, 0], [-1, 0], [0, 1], [0, -1]], others = NovaParty_Others(), taken = undefined;
    with (hero) for (var i = 0; i < 4; i++) {
        var px = x + ways[i][0] * NovaPartyBeside, py = y + ways[i][1] * NovaPartyBeside;
        if (!NovaParty_CanStand(px, py, FloorLevel, true) || NovaPartyFriends_IsWall(px, py)) continue;
        var is_free = true;
        for (var n = 0; n < array_length(others); n++) {
            var goal = NovaParty_GoalOf(others[n]);
            if (others[n] != id && point_distance(px, py, goal[0], goal[1]) < 12) is_free = false;
        }
        if (is_free) return ways[i];
        taken ??= ways[i];
    }
    return taken;
}

// So many can play here. A device that is too slow for three or four pictures at once in HD-2D has fewer places. Over the internet each of them has a screen of his own
function NovaParty_Places() { return beyond_party_apart() || !global.NovaHDView ? beyond_party_most() : beyond_party_fits(); }

// Somebody steps out of the hero of this moment and plays with the controller in this slot. -1: nobody plays him yet, or the computer does. Whoever was there when the
// adventure was saved comes first, to his old place. Gives his place, or -1 if it can't be now
function NovaParty_Come(slot) {
    if (beyond_party_size() >= beyond_party_most() || !NovaParty_IsCalm()) return -1;
    var party = global.NovaParty, from = oLink.id, way = NovaParty_WayOut(from), saved = array_length(party.saved) > 0 ? party.saved[0] : undefined;
    if (way == undefined) return -1;
    if (!NovaParty_IsOn()) {
        NovaParty_Begin();
        party.heroes[0] = from;
        NovaPartyFriends_Begin(from);
    }
    NovaPartyBags_Pile();
    var index = global.CurrentRoomIndex, bag = global.Inventory, hearts = max(ChallengeMax_StartingHearts, floor(LinkHealth));
    var who = saved == undefined ? beyond_party_join() : beyond_party_join(saved.Place), before = beyond_party_turn(who);
    NovaParty_Clear();
    NovaPartyLook_Dress();
    var camera = instance_create_layer(0, 0, "System", oCamera);
    beyond_party_give(camera, who);
    camera.SetCurrentRoom(index);
    var hero = NovaParty_MakeHero(who, from);
    if (saved == undefined) NovaPartyBags_Fill(hearts);
    else NovaPartyBags_Unpack(saved);
    NovaPartyBags_Pile();
    NovaPartyBags_Share(bag);
    NovaPartyPads_Take(slot);
    party.heroes[who] = hero;
    NovaPartyFriends_Begin(hero);
    hero.NovaCame = saved == undefined ? {hearts: hearts, slots: NovaPartyBags_OpenSlots()} : saved.Came;
    hero.NovaAway = saved != undefined; // until somebody takes him
    if (saved != undefined) array_delete(party.saved, 0, 1);
    with (oRender) {
        NovaPicture_InitEach();
        Status = NovaStatus_New(0); // whoever goes on with a saved adventure doesn't have everything
    }
    with (hero) {
        Link_SetAutoMove(way[0], way[1], NovaPartyBeside / NovaPartySteps, NovaPartySteps);
        Invincible = true;
        alarm[4] = 60;
    }
    camera.Cam_UpdatePos();
    party.comes[who] = [from.x, from.y, current_time];
    audio_play_sound(Sound_FairyGet, 1, false);
    beyond_party_turn(before);
    return who;
}

// oLink gives his things to whoever is there first. So this one gets a bag of his own before
function NovaParty_MakeHero(who, from) {
    var limits = [], gear = global.StartingGear;
    for (var i = 0; i < ItemClasses; i++) limits[i] = global.ItemData[i][$ "LimitCount"];
    global.StartingGear = StartingGear.None;
    global.ItemData[ItemClass.Arrows].Type = ItemType.Inv_Stk;
    global.ItemData[ItemClass.Bombs].Type = ItemType.Inv_Stk;
    Inventory_InitData();
    var hero = instance_create_layer(from.x, from.y, from.layer, oLink);
    beyond_party_hero(who, hero);
    beyond_party_give(hero.HitBox, who);
    global.StartingGear = gear;
    for (var i = 0; i < ItemClasses; i++) if (limits[i] != undefined) global.ItemData[i].LimitCount = limits[i];
    var same = ["FloorLevel", "FloorLevelStr", "LampDim", "Facing", "FallSpawnX", "FallSpawnY", "FallSpawnFloorLevel", "FallSpawnFacing",
        "House_Inside", "House_RoomIndex", "House_OldRoomIndex", "House_X", "House_Y", "House_OldX", "House_OldY", "House_DoorInst"];
    for (var i = 0; i < array_length(same); i++) variable_instance_set(hero, same[i], variable_instance_get(from, same[i]));
    return hero;
}

// In the room of this one, if there is more than one of us
function NovaParty_IsHere(thing) { return !NovaParty_IsOn() || Dungeon_GetRoomIndex(thing.x, thing.y) == global.CurrentRoomIndex; }

// A crystal moves the blocks of the whole floor, also those beside his friends in other rooms, which are not there for him
function NovaParty_MoveBlocks() {
    var before = beyond_party_now();
    for (var i = 0; i >= 0; i = beyond_party_next(i)) if (i != before) {
        beyond_party_turn(i);
        with (oSwitchBlock) Toggle = true;
    }
    beyond_party_turn(before);
}

// The rooms in which his friends are or will be in a moment, and whether this lies there. Whoever leaves a room clears up behind himself and passes over everything there:
// an arrow in the air, and the little cloud of a beaten enemy, in which the key still is that it has held
function NovaParty_FriendsRooms() {
    var before = beyond_party_now(), rooms = [];
    for (var i = 0; i >= 0; i = beyond_party_next(i)) if (i != before) {
        beyond_party_turn(i);
        array_push(rooms, global.CurrentRoomIndex);
        if (global.TransitionRoomIndex >= 0) array_push(rooms, global.TransitionRoomIndex);
    }
    beyond_party_turn(before);
    return rooms;
}
function NovaParty_IsFriends(thing, rooms) { return array_length(rooms) > 0 && array_contains(rooms, Dungeon_GetRoomIndex(thing.x, thing.y)); }

// A room goes to sleep behind the last one of us, and he may be in its door still. Whoever fights with a friend next door may reach over here just now: the ball of a
// soldier does. Asleep it would outlive him
function NovaParty_KeepAwake() {
    instance_activate_object(oLink);
    instance_activate_object(oLink_HitBox);
    instance_activate_object(oCape);
    var before = beyond_party_now();
    for (var i = 0; i >= 0; i = beyond_party_next(i)) if (i != before) {
        beyond_party_turn(i);
        if (global.CurrentRoomIndex >= 0) Dungeon_RoomActivate(global.CurrentRoomIndex);
        if (oCamera.RoomTransition != NONE && global.TransitionRoomIndex >= 0) Dungeon_RoomActivate(global.TransitionRoomIndex);
        with (oEnemy) if (variable_instance_exists(id, "WeaponInst")) instance_activate_object(WeaponInst);
    }
    beyond_party_turn(before);
}

// ---- They go

// Whatever he has open, in his moment
function NovaParty_ClosePages() {
    with (oDialogueBox) instance_destroy();
    with (oInventory) instance_destroy();
    with (oMap) instance_destroy();
    with (oMenu_Game) instance_destroy();
    with (oChessBoard) instance_destroy();
    if (global.ArcadeVP_Show && instance_exists(global.Arcade_ActiveInst)) global.Arcade_ActiveInst.State = ArcadeState.Unload;
    global.DB_Inst = noone;
    global.InventoryInst = noone;
    global.MapInst = noone;
    global.MenuInst = noone;
}

// This one steps back into the first one, the way he came: a light, and a flash. He is a small light first, as if his controller were off, and that one flies home
// while his picture closes. If the first one has a page open, which lies in his own part of the screen, it waits for him, and whoever wants to walk on meanwhile stays. If each
// of them has a device he goes at once, for nobody moves him any more, and there are no parts. In the
// flash he is gone. If he was the last one, what one sees from then on is what somebody sees who plays alone
function NovaParty_GoHome(who) {
    var party = global.NovaParty, friend = party.heroes[who];
    if (NovaParty_CanPart(who)) friend.NovaAway = true;
    if (!friend.NovaAway || !NovaPartyLight_IsOne(friend) || friend.NovaLeaves > 0 || friend.NovaLed != 0) return;
    if (friend.NovaHome == NovaPartyHome - 1 && global.NovaPartyWire.gone[who] < 0 && NovaPartySight_Reads()) {
        beyond_party_turn(who);
        var stays = NovaPartyPads_WalksOn();
        beyond_party_turn(0);
        if (!stays) return;
        friend.NovaAway = false;
        friend.NovaParts = false;
        friend.NovaHome = 0;
        return;
    }
    if (++friend.NovaHome == NovaPartyHome) {
        party.comes[0] = [oLink.x, oLink.y, current_time];
        audio_play_sound(Sound_FairyGet, 1, false);
    }
    var rests = false;
    with (oLink) rests = NovaPartyLight_CanBecome();
    if (friend.NovaHome >= NovaPartyHome + NovaPartyGlow && rests && NovaParty_CanPart(who)) NovaParty_TakeBack(who);
}

// As soon as he has no page open and nothing carries him
function NovaParty_CanPart(who) {
    if (!NovaParty_Has(who)) return false;
    var before = beyond_party_turn(who), can = !global.Paused && oCamera.RoomTransition == NONE && oLink.State != LinkState.AutoMove && oLink.State != LinkState.Descending
        && oLink.State != LinkState.Warping && !global.FadeIn && !global.FadeOut && !global.MosaicDo;
    beyond_party_turn(before);
    return can;
}

// What he had is the first one's. In the moment of that one
function NovaParty_TakeBack(who) {
    beyond_party_turn(who);
    var friend = oLink.id, bag = global.Inventory, hearts = bag.ItemData[ItemClass.HeartPiece].Amount - friend.NovaCame.hearts, slots = NovaPartyBags_OpenSlots() - friend.NovaCame.slots;
    var gift = NovaPartyLight_Gift();
    bag.ItemData[ItemClass.Rupee].Amount += oHUD.AddRupees;
    if (friend.ItemHolding != noone) with (friend) LinkThrow();
    with (oSword) instance_destroy();
    with (oHookshot) instance_destroy();
    with (oRod_Cane) instance_destroy();
    with (oCape) instance_destroy();
    for (var i = 0; i >= 0; i = beyond_party_next(i)) if (i != who) {
        beyond_party_turn(i);
        with (oLink) NovaPartyFriends_End(friend, gift);
    }
    beyond_party_turn(0);
    NovaParty_Leave(who, true);
    NovaPartyBags_TakeOver(bag, hearts, slots);
    global.NovaParty.lonely = !NovaParty_IsOn();
}

// He and everything that only he sees are gone. `goes_on`: the room is still there
function NovaParty_Leave(who, goes_on) {
    beyond_party_turn(who);
    NovaPulseStop();
    with (oRender) NovaPicture_FreeEach();
    while (!ds_queue_empty(global.DB_MsgBoxQueue)) ds_queue_dequeue(global.DB_MsgBoxQueue); // nobody reads them any more
    if (surface_exists(global.ArcadeVP_Surface)) surface_free(global.ArcadeVP_Surface);
    if (goes_on) {
        NovaParty_ClosePages();
        if (global.Level.Index != DungeonLevel.Start) Dungeon_RoomDeActivate(global.CurrentRoomIndex); // unless one of his friends is in it
        with (oCamera) instance_destroy();
        with (oLink) instance_destroy();
    }
    ds_queue_destroy(global.DB_MsgBoxQueue);
    NovaUI_FreeBackdrop();
    NovaMenu_FreeLast();
    beyond_party_turn(0);
    var party = global.NovaParty, is_last = beyond_party_size() == 2;
    if (global.NovaSight != undefined) {
        if (is_last) NovaPartySight_Tell(global.NovaSight, 0, display_get_gui_width(), display_get_gui_height());
        else NovaPartySight_Forget(global.NovaSight, who);
    }
    beyond_party_leave(who);
    party.heroes[who] = noone;
    NovaGuest_Clear(who);
    party.lit[who] = -1;
    NovaPartyLook_Free(who);
    if (!is_last) return;
    global.LinkLight_Pos[3] = false; // his lamp is his own again
    NovaPartyLight_EndSong();
    party.loud = 1;
    party.sleeps = false; // he may have gone while both lay in the tent
    party.row = [];
    if (oMusic.State == MusicState.Playing) _Music_SetGain(oMusic.SongPlaying_Gain);
    global.NovaSight = undefined;
    party.heroes[0] = noone;
}

// Friends throw each other over low walls, and the last one goes home. If the first one finds no way on foot from there to the place where he came into this room, he
// stands there again, as after a fall
function NovaParty_LetOut() {
    global.NovaParty.lonely = false;
    with (oLink) if (NovaParty_IsLockedIn()) {
        var burst = instance_create_depth(x, y - 12, depth - 20, oPotExplosion);
        burst.PaletteIndex = 0;
        x = FallSpawnX;
        y = FallSpawnY;
        FloorLevel = FallSpawnFloorLevel;
        FloorLevelStr = GetFloorLevelString(FloorLevel);
        LampDim = FloorLevel;
        Facing = FallSpawnFacing;
        HitBox.x = x;
        HitBox.y = y;
        UpdateState(LinkState.Standing);
    }
}

// Of oLink. He looks around himself, eight pixels at a time, until he is there or knows every place to which he can walk
function NovaParty_IsLockedIn() {
    var places = [[0, 0]], known = {};
    for (var i = 0; i < array_length(places); i++) {
        var place = places[i];
        if (i >= NovaPartyPocket || point_distance(x + place[0], y + place[1], FallSpawnX, FallSpawnY) < 12) return false;
        for (var way = 0; way < 360; way += 90) {
            var across = place[0] + round(lengthdir_x(8, way)), down = place[1] + round(lengthdir_y(8, way)), name = string(across) + "," + string(down);
            if (variable_struct_exists(known, name)) continue;
            known[$ name] = true;
            if (NovaParty_CanStand(x + across, y + down, GetFloorLevelID(x + across, y + down))) array_push(places, [across, down]);
        }
    }
    return true;
}

// Before the game is left: only the first one is there then
function NovaParty_End() {
    var party = global.NovaParty;
    party.wish = -1;
    global.NovaInvitation.counted = false;
    party.saved = [];
    party.descends = false;
    party.lonely = false;
    for (var i = NovaPartyMost - 1; i > 0; i--) if (NovaParty_Has(i)) NovaParty_Leave(i, false);
}

// ---- From floor to floor

// Before a floor is thrown away: nobody is in any room of it any more
function NovaParty_Leaves() {
    if (!NovaParty_IsOn()) return;
    global.NovaParty.descends = true;
    beyond_party_all(true);
    var who = beyond_party_now();
    for (var i = 0; i >= 0; i = beyond_party_next(i)) if (i != who) {
        beyond_party_turn(i);
        NovaPartyBags_LeaveFloor();
        global.CurrentRoomIndex = -1;
    }
    beyond_party_turn(who);
}

// After the next one is made they come out of its door in the order in which they went in (NovaPartyDoors_Row). In the moment of whoever makes it: on the stairs
// he was the first one, and in the castle's wall the last one
function NovaParty_Arrives() {
    if (!NovaParty_IsOn()) return;
    global.NovaParty.descends = false;
    beyond_party_all(false);
    var who = beyond_party_now(), first = oLink.id, by_wall = first.NovaBreach != noone, circle = [global.FadeIn, global.FadeOut, global.FadeRadius, global.FadeRadiusV, global.RoomFadeBlackOut];
    var row = NovaPartyDoors_Row(first, by_wall);
    for (var i = 0; i >= 0; i = beyond_party_next(i)) if (i != who) {
        beyond_party_turn(i);
        NovaParty_ClosePages();
        with (oSword) instance_destroy();
        oCamera.RoomTransition = NONE;
        oCamera.RoomTransitionInit = false;
        oCamera.OpenTransition = false;
        global.Paused = false;
        global.LinkDead = false;
        global.FadeIn = circle[0];
        global.FadeOut = circle[1];
        global.FadeRadius = circle[2];
        global.FadeRadiusV = circle[3];
        global.RoomFadeBlackOut = circle[4];
        Link_SetStartingPos();
        with (oLink) {
            DescendingPhase = 0;
            InitNewDungeon = false; // two may go down in the same step
            NovaWaits = noone;
            NovaBreach = noone;
            NovaFollows = 0;
            GoingThruClosedDoor = false;
            var ahead = global.Level.StartDir == DOWN ? 1 : -1;
            FallSpawnX = x;
            FallSpawnY = y + 34 * ahead;
            FallSpawnFacing = global.Level.StartDir;
            FallSpawnFloorLevel = FloorLevel;
            if (NovaDoes == NovaPartyDoes.Floats) y += 28 * ahead;
            else NovaPartyDoors_ComeOut(first, NovaPartyDoors_Late(row, id));
            HitBox.x = x;
            HitBox.y = y;
        }
    }
    beyond_party_turn(who);
    if (by_wall) with (first) {
        NovaBreach = noone;
        NovaLate = NovaPartyDoors_Late(row, id);
    }
    global.NovaParty.row = [];
}

// A door that shuts behind whoever comes in shuts behind the last one. Whether another one of us is still on his way through this one
function NovaParty_OnTheWay(door) {
    var before = beyond_party_now(), found = false;
    for (var i = 0; i >= 0; i = beyond_party_next(i)) if (i != before) {
        beyond_party_turn(i);
        if ((door.Entrance && NovaPartyDoors_IsComing(oLink)) || (oLink.GoingThruClosedDoor && oLink.GoingThruClosedDoorID == door)) found = true;
    }
    beyond_party_turn(before);
    return found;
}
