// Play now starts a temporary party distinct from a private invitation.
// No friend name, outfit, user record or save goes over this connection.
global.NovaOpenGame = undefined;
global.NovaOpenReturn = "";

// Same order as dungeon::Act and dungeon::Peer in engine/net.
enum NovaOpenAct { Breach, Key, Door, Chest, Sale, Drop, Torch, Hit, Clear, Arena, Won, Fall, Help, Finish }
enum NovaOpenField { Available, State, Run, Term, Host, Nearby, Location, Keys, Pack, Cleared, Receipt, Me, Members, Local }

function NovaOpen_Start(row, willing, team = false) {
    if (!beyond_open_enter(row, willing)) return false;
    global.NovaOpenGame = {kept: undefined, pending: undefined, sale: undefined, pickups: [], had: {}, room: -1, regions: {}, row: row, team: team, willing: willing, matching: false, leaving: false, delivered: 0, victory: false, completed: false};
    return true;
}

// The same temporary lists as a benchmark journey. Keep ordinary preferences,
// and give the trial its own players, statistics, discoveries and stairs.
function NovaOpen_Prepare() {
    var game = global.NovaOpenGame;
    if (game.kept != undefined) return;
    game.kept = NovaBench_Keep();
    game.stairs = global.NovaStairs;
    game.explorer = global.NovaExplorer;
    var prefs = global.Users[global.UserIndex].Prefs, players = [];
    repeat (global.MaxUsers) array_push(players, new User_Create());
    array_copy(players[0].Prefs, 0, prefs, 0, array_length(prefs));
    var aliases = [Say("open.rain"), Say("open.ember"), Say("open.frost")];
    players[0].Name = aliases[game.row] + " " + string(beyond_open_info(NovaOpenField.Me));
    global.Users = players;
    global.UserIndex = 0;
    global.NovaStairs = {runs: array_create(global.MaxUsers, undefined), texts: array_create(global.MaxUsers, ""),
        tries: array_create(global.MaxUsers, 0), steps: 0, held: 0, goes: undefined, is_killed: false};
    global.StatsToAdd = array_create(global.StatCount);
    global.NovaKnown = {player: -1, uses: {}, changed: false};
    NovaBench_RenewLists();
    Draft = NovaSetup_Empty();
}

function NovaOpen_Depart() {
    var game = global.NovaOpenGame;
    if (!game.leaving) {
        game.leaving = true;
        beyond_open_leave();
    }
    return beyond_open_info(NovaOpenField.State) < 0;
}

function NovaOpen_Finish() {
    var game = global.NovaOpenGame;
    if (game.kept != undefined) {
        NovaBench_PutBack(game.kept);
        global.NovaStairs = game.stairs;
        global.NovaExplorer = game.explorer;
    }
    global.NovaOpenGame = undefined;
    beyond_open_finish();
}

function NovaOpen_Rejoin() {
    var game = global.NovaOpenGame;
    if (!game.leaving || !beyond_open_enter(game.row, game.willing)) return false;
    game.leaving = false;
    game.room = -1;
    return true;
}

function NovaOpen_Room() { return global.Level.Index * 256 + global.CurrentRoomIndex; }

// Fixed sources use coordinates relative to the generated room. A moving drop remembers
// the place at which it first became available, even if a sword later moves it.
function NovaOpen_Spot(thing) {
    return round(thing.x - global.CurrentRoomX) + 2048 * round(thing.y - global.CurrentRoomY);
}

function NovaOpen_Door(door) {
    var a = door.RoomIndex, b = door.ConnectedRoomIndex;
    return 8000000 + min(a, b) * 256 + max(a, b);
}

// A key block opens in just this room. Keep its mark apart from paired doors.
function NovaOpen_Block(thing) { return 10000000 + NovaOpen_Spot(thing); }

function NovaOpen_UnlockBlock(thing) {
    thing.alarm[0] = 6;
    audio_play_sound(Sound_DoorUnlock, 1, false);
    thing.Unlocked = true;
}

function NovaOpen_Chest(thing) {
    if (thing.ContentsObj == ItemClass.Key) NovaOpen_Request(NovaOpenAct.Key, NovaOpen_Spot(thing), thing, ItemClass.Key, 1);
    else NovaOpen_Request(NovaOpenAct.Chest, NovaOpen_Spot(thing), thing, ItemClass.Treasure, 1);
}

function NovaOpen_Request(kind, spot, thing = noone, item = 0, amount = 0, price = 0) {
    var game = global.NovaOpenGame;
    if (game.pending != undefined || game.leaving || game.room != NovaOpen_Room() || beyond_open_info(NovaOpenField.State) != 1) return false;
    if (!beyond_open_ask(kind, spot, item, amount, price)) return false;
    game.pending = {kind: kind, thing: thing, where: game.room, spot: spot, amount: amount, pickup: undefined};
    return true;
}

// Whether he can carry it. What the host has given once it does not give again, so it is only asked for what the bag then takes
function NovaOpen_Fits(thing, amount) {
    var kind = thing.Class, type = global.ItemData[kind].Type;
    if (kind == ItemClass.Arrows && type == ItemType.Pickup) return global.Inventory.ItemData[kind].Amount[0] < Inventory_MaxAmount(kind); // with a quiver
    if (kind == ItemClass.Treasure || type == ItemType.Pickup) return true;
    var slot = Inventory_FindAvailableSlot(kind, thing.Index, amount);
    if (slot[0] < 0 || slot[1] < 0) return false;
    return (type != ItemType.Inv_Stk && type != ItemType.Inv_NoStk) || global.Inventory.Bags[slot[0]].Slots[slot[1]].Amount < Inventory_MaxAmount(kind, thing.Index);
}

// Only for what fits. Anything else stays where it is, and the game says so as it always does
function NovaOpen_Pick(thing, amount) {
    if (!variable_instance_exists(thing, "NovaSource")) thing.NovaSource = NovaOpen_Spot(thing);
    if (thing.Class == ItemClass.Rupee || thing.Class == ItemClass.Heart || thing.Class == ItemClass.Magic) {
        var game = global.NovaOpenGame, asked = game.pending == undefined || game.pending.pickup == undefined ? [] : game.pending.pickup;
        if (game.leaving || game.room != NovaOpen_Room() || beyond_open_info(NovaOpenField.State) != 1 || array_length(game.pickups) >= 64) return;
        for (var i = 0; i < array_length(asked); i++) if (asked[i].thing == thing) return; // he has left and come back before the answer
        array_push(game.pickups, {thing: thing, kind: thing.Class, index: thing.Index, amount: amount, sound: thing.Get_Sound, spot: thing.NovaSource});
        instance_deactivate_object(thing);
        return;
    }
    var kind = thing.Class == ItemClass.Key ? NovaOpenAct.Key : NovaOpenAct.Drop;
    NovaOpen_Request(kind, thing.NovaSource, thing, thing.Class + 256 * max(0, thing.Index), amount);
}

function NovaOpen_Mark(where, one) { return string(where) + ":" + string(one.kind) + ":" + string(one.spot); }

// Only one request travels at a time, and a pile has many rupees. So everything that Link has touched in the meantime goes in the next one, under the name of
// whatever lies nearest to him. Until the answer it sleeps, and what has not gone when he leaves the room wakes with it
function NovaOpen_Collect() {
    var game = global.NovaOpenGame, waiting = game.pickups, goes = [], face = undefined, nearest = 48, sum = 0; // pixels: so far the host reaches
    if (game.pending != undefined) return;
    for (var i = 0; i < array_length(waiting); i++) {
        var one = waiting[i];
        if (game.had[$ NovaOpen_Mark(game.room, one)] != undefined) { // the same thing once more pays nothing
            instance_activate_object(one.thing);
            instance_destroy(one.thing);
            continue;
        }
        var far = point_distance(round(x - global.CurrentRoomX), round(y - global.CurrentRoomY), one.spot mod 2048, floor(one.spot / 2048));
        if (far <= nearest) {
            nearest = far;
            face = one;
        }
        array_push(goes, one);
    }
    game.pickups = [];
    for (var i = 0; i < array_length(goes); i++) {
        if (face == undefined) instance_activate_object(goes[i].thing); // he has run on without them
        else if (goes[i].kind == face.kind) sum += goes[i].amount; // rupee colours are denominations of the same currency
    }
    if (face == undefined) return;
    if (NovaOpen_Request(NovaOpenAct.Drop, face.spot, noone, face.kind, min(sum, 9999))) game.pending.pickup = goes;
    else game.pickups = goes;
}

// Called in the hero's turn. The game still supplies the pickup, animation and sound.
function NovaOpen_Deliver() {
    var game = global.NovaOpenGame, pending = game.pending;
    if (pending == undefined) return;
    var answer = beyond_open_answer();
    if (answer == 0) return;
    game.pending = undefined;
    if (pending.kind == NovaOpenAct.Sale) {
        if (answer == 1) game.sale.granted = true; else game.sale = undefined;
        return;
    }
    if (pending.kind == NovaOpenAct.Won) game.completed = answer == 1;
    // Only a receipt can pay, even across a doorway. What the host has not given lies there again
    if (pending.pickup != undefined) {
        for (var i = 0; i < array_length(pending.pickup); i++) {
            var one = pending.pickup[i];
            if (answer == 1 || pending.where == NovaOpen_Room()) instance_activate_object(one.thing);
            if (answer < 0) continue;
            instance_destroy(one.thing);
            game.had[$ NovaOpen_Mark(pending.where, one)] = true;
            Item_Get(one.kind, one.index, one.amount);
            if (i == 0 && one.sound != noone) audio_play_sound(one.sound, 1, false); // one for all of them, as in the game itself
            game.delivered++;
        }
        return;
    }
    var thing = pending.thing;
    if (pending.where != NovaOpen_Room() || !instance_exists(thing)) return;
    var keyChest = pending.kind == NovaOpenAct.Key && (thing.object_index == oItem_Treasure || thing.object_index == oTreasureLarge);
    if (answer < 0) {
        if (!keyChest && (pending.kind == NovaOpenAct.Drop || pending.kind == NovaOpenAct.Key)) instance_destroy(thing);
        return;
    }
    switch (keyChest ? NovaOpenAct.Chest : pending.kind) {
        case NovaOpenAct.Chest:
            UpdateState(LinkState.TreasureOpening);
            if (thing.object_index == oTreasureLarge) TreasureLarge_Open(thing); else Treasure_Open(thing);
            break;
        case NovaOpenAct.Key:
        case NovaOpenAct.Drop:
            if (pending.kind == NovaOpenAct.Key || Item_Get(thing.Class, thing.Index, pending.amount)) {
                if (thing.Get_Sound != noone) audio_play_sound(thing.Get_Sound, 1, false);
                instance_destroy(thing);
                game.delivered++;
            }
            break;
    }
}

function NovaOpen_Locks() {
    var here = global.CurrentRoomIndex;
    global.Inventory.ItemData[ItemClass.Key].Amount = beyond_open_info(NovaOpenField.Keys);
    // Only the opener plays the animation. Everyone sees the spent chest.
    with (oItem_Treasure) if (RoomIndex == here && ContentsObj == ItemClass.Key && image_index == 0 && beyond_open_route(16777216 + NovaOpen_Spot(id))) image_index = 1;
    with (oTreasureLarge) if (ContentsObj == ItemClass.Key && image_index == 0 && Dungeon_GetRoomIndex(x, y) == here && beyond_open_route(16777216 + NovaOpen_Spot(id))) image_index = 1;
    with (oKeyBlock) if (RoomIndex == here && !Unlocked && beyond_open_route(NovaOpen_Block(id))) NovaOpen_UnlockBlock(id);
    with (oCastleWallDoor) {
        if (beyond_open_route(9000000)) Opened = true;
        else if (Opened) NovaOpen_Request(NovaOpenAct.Breach, 9000000);
    }
    with (oDoor) if (RoomIndex == here && ConnectedRoomIndex >= 0) {
        var mark = NovaOpen_Door(id);
        if (beyond_open_route(mark)) {
            if (Status == DoorStatus.Locked && !Unlock) {
                Unlock = true;
                audio_play_sound(Sound_DoorUnlock, 1, false);
            }
            if (Status == DoorStatus.Secret_Closed) {
                Status = DoorStatus.Secret_Open;
                UpdateStatus = true;
            }
        } else if (Status == DoorStatus.Secret_Open) {
            NovaOpen_Request(NovaOpenAct.Breach, mark, noone, global.Level.Index * 256 + ConnectedRoomIndex);
        }
    }
    with (oTorch) if (RoomIndex == here && IsSwitch) {
        var mark = NovaOpen_Spot(id);
        if (beyond_open_route(mark)) {
            if (!Lit) Lighting = true;
        } else if (Lit) NovaOpen_Request(NovaOpenAct.Torch, mark);
    }
}

// The generated starting point, kind and pack identify a foe even after it moves.
// Apply only the part of another player's blow that the local game has not seen yet.
function NovaOpen_Combat(place) {
    var here = global.CurrentRoomIndex;
    with (oEnemy) if (RoomIndex == here && variable_instance_exists(id, "Reset_StartX") &&
        (Enemy_GoodForSpecialAttack(object_index) || Enemy_CanBeHidden(object_index) || Enemy_IsBoss(object_index))) {
        if (!variable_instance_exists(id, "NovaVital") || NovaVital.pack != place.pack) {
            var px = clamp(round(Reset_StartX - global.CurrentRoomX), 0, 2047);
            var py = clamp(round(Reset_StartY - global.CurrentRoomY), 0, 2047);
            var mark = (object_index mod 1024) * 4194304 + py * 2048 + px;
            NovaVital = {spot: mark, pack: place.pack, start: Energy, last: Energy};
        }
        var life = NovaVital;
        if (life.last > Energy) NovaOpen_Blow(place, life, life.last - max(0, Energy));
        var target = max(0, life.start - beyond_open_damage(life.spot) / 256);
        if (Energy > target && target < life.start && (target <= 0 || !NovaOpen_Hides())) {
            if (target <= 0 && Enemy_CanBeHidden(object_index)) for (var i = 0; i < 4; i++) alarm[i] = -1; // none of these brings it back while it falls
            Enemy_Hit_KnockBack(false, Energy - target);
        }
        life.last = Energy;
    }
    while (array_length(place.blows) > 0) {
        var blow = place.blows[0];
        if (!NovaOpen_Request(NovaOpenAct.Hit, blow.life.spot, noone, round(blow.life.start * 256), round(min(blow.life.start, blow.due) * 256), blow.life.pack)) break;
        place.reported = true;
        array_shift(place.blows);
    }
}

// Of a foe. Some lie in the ground or cannot be seen, and there nothing reaches them. So a friend's blow waits until they come out. Only the last one finds them where they are
function NovaOpen_Hides() { return Enemy_CanBeHidden(object_index) && (State == EnemyState.Idle || State == EnemyState.Wake || State == EnemyState.Sleep); }

// What a foe has lost waits here until the line is free. The foe may be gone long before, and for everybody else it has to fall as well
function NovaOpen_Blow(place, life, amount) {
    for (var i = 0; i < array_length(place.blows); i++) if (place.blows[i].life == life) {
        place.blows[i].due += amount;
        return;
    }
    array_push(place.blows, {life: life, due: amount});
}

// Of a foe that falls. Fire, ice and magic take it away with all the energy that it still has
function NovaOpen_Falls() {
    var game = global.NovaOpenGame;
    if (game == undefined || RoomIndex != global.CurrentRoomIndex || !variable_instance_exists(id, "NovaVital") || NovaVital.last <= 0) return;
    var place = game.regions[$ string(game.room)];
    if (place == undefined || NovaVital.pack != place.pack) return;
    NovaOpen_Hit();
    NovaOpen_Blow(place, NovaVital, NovaVital.last);
    NovaVital.last = 0;
}

// Who has to fall before a room is cleared. A chicken does not fight, and out of an emitter there always comes another one
function NovaOpen_Counts(kind) { return Enemy_GoodForSpecialAttack(kind) && !Enemy_IsBoss(kind) && kind != oEnemy_Chicken && kind != oEnemy_Kyameron_Moving; }

function NovaOpen_IsEmpty(room_index) {
    with (oEnemy) if (RoomIndex == room_index && NovaOpen_Counts(object_index)) return false;
    return true;
}

function NovaOpen_Encounter() {
    var game = global.NovaOpenGame, here = global.CurrentRoomIndex, key = string(game.room);
    var place = game.regions[$ key], pack = beyond_open_info(NovaOpenField.Pack);
    if (place == undefined) {
        place = {pack: pack, kinds: NovaPartyFoes_Kinds(here), hit: false, reported: false, arena: false, blows: []};
        game.regions[$ key] = place;
    }
    if (global.Level.RoomIndex_Boss == here || global.Level.Index == 13) {
        if (place.arena) NovaOpen_Combat(place);
        if (!place.arena) place.arena = NovaOpen_Request(NovaOpenAct.Arena, game.team ? 0 : beyond_open_info(NovaOpenField.Me));
        else if (place.hit && !place.reported) place.reported = NovaOpen_Request(NovaOpenAct.Hit, 0);
        else if (game.victory && place.reported && !game.completed) {
            if (NovaOpen_Request(NovaOpenAct.Won, 0)) game.victory = false;
        } else if (game.completed && global.Level.Index == 13) {
            if (NovaOpen_Request(NovaOpenAct.Finish, 0)) game.completed = false;
        }
        return;
    }
    if (pack != place.pack) {
        place.pack = pack;
        place.blows = [];
        place.hit = false;
        place.reported = false;
        if (NovaOpen_IsEmpty(here)) {
            for (var i = 0; i < array_length(place.kinds); i++) NovaPartyFoes_Come(here, global.CurrentRoom, place.kinds[i]);
        }
    }
    NovaOpen_Combat(place);
    if (place.hit && !place.reported) place.reported = NovaOpen_Request(NovaOpenAct.Hit, 0);
    if (beyond_open_info(NovaOpenField.Cleared)) {
        with (oEnemy) if (RoomIndex == here && NovaOpen_Counts(object_index)) instance_destroy();
    } else if (place.reported && NovaOpen_IsEmpty(here)) NovaOpen_Request(NovaOpenAct.Clear, 0);
}

function NovaOpen_Hit() {
    var game = global.NovaOpenGame, place = game.regions[$ string(game.room)];
    if (place != undefined) place.hit = true;
}

function NovaOpen_Victory() {
    var game = global.NovaOpenGame;
    if (game == undefined) return;
    NovaOpen_Hit();
    game.victory = true;
}

function NovaOpen_Step() {
    var game = global.NovaOpenGame;
    // A transfer can pause briefly. Leave only when the connection has actually ended.
    if (!game.leaving && beyond_open_info(NovaOpenField.State) < 0 && instance_exists(oGame) && !instance_exists(oQuit)) {
        global.NovaOpenReturn = "open-ended";
        instance_create_layer(0, 0, "System", oQuit, {QuitTo: 1});
        return;
    }
    if (!instance_exists(oLink) || !is_struct(global.Level) || global.CurrentRoomIndex < 0 || !is_struct(global.CurrentRoom)) {
        beyond_open_step(0, 0, 0, 0, 0);
        return;
    }
    var where = NovaOpen_Room();
    var px = round(oLink.x - global.CurrentRoomX), py = round(oLink.y - global.CurrentRoomY);
    var frame = oLink.State == LinkState.Walking ? 1 + floor(oLink.image_index) : 0;
    beyond_open_step(where, clamp(px, 0, 2047), clamp(py, 0, 2047), clamp(oLink.Facing - 1, 0, 3), frame);
    if (beyond_open_info(NovaOpenField.State) != 1 || beyond_open_info(NovaOpenField.Location) != where || game.leaving) return;
    if (game.room != where) {
        game.pickups = [];
        game.completed = false;
        game.victory = false;
        if (game.regions[$ string(where)] != undefined) game.regions[$ string(where)].arena = false;
    }
    game.room = where;
    with (oLink) {
        NovaOpen_Deliver();
        NovaOpen_Trade();
        NovaOpen_Collect();
    }
    if (!global.SaveLevel && oCamera.RoomTransition == NONE) {
        NovaOpen_Locks();
        NovaOpen_Encounter();
    }
}

// Bystanders are pictures, never collision objects. Draw them behind the local hero.
// One faint figure stands for a cluster and none covers the player at the doorway.
function NovaOpen_Draw() {
    var game = global.NovaOpenGame;
    if (game.room != NovaOpen_Room() || beyond_open_info(NovaOpenField.State) != 1 || game.leaving) return;
    var count = beyond_open_info(NovaOpenField.Nearby);
    if (count < 1) return;
    var shown = [], stand = [global.LinkSpr_Stand_Up, global.LinkSpr_Stand_Down, global.LinkSpr_Stand_Left, global.LinkSpr_Stand_Right];
    var walk = [global.LinkSpr_Walk_Up, global.LinkSpr_Walk_Down, global.LinkSpr_Walk_Left, global.LinkSpr_Walk_Right];
    for (var i = 0; i < count; i++) {
        var px = global.CurrentRoomX + beyond_open_other(i, 0), py = global.CurrentRoomY + beyond_open_other(i, 1);
        var distance = point_distance(x, y, px, py);
        if (distance < 7) continue;
        var overlaps = false;
        for (var j = 0; j < array_length(shown); j++) if (point_distance(shown[j][0], shown[j][1], px, py) < 11) { overlaps = true; break; }
        if (overlaps) continue;
        array_push(shown, [px, py]);
        var dir = beyond_open_other(i, 2) - 1, frame = beyond_open_other(i, 3);
        var opacity = distance < 20 ? 0.26 : (count > 7 ? 0.46 : 0.8);
        draw_sprite_ext(frame ? walk[dir] : stand[dir], max(0, frame - 1), px, py, 1, 1, 0, c_white, opacity);
    }
}
