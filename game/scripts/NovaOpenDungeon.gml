// Play now starts a temporary party distinct from a private invitation.
// No friend name, outfit, user record or save goes over this connection.
global.NovaOpenGame = undefined;
global.NovaOpenReturn = "";

// Same order as dungeon::Act and dungeon::Peer in engine/net.
enum NovaOpenAct { Breach, Key, Door, Chest, Sale, Drop, Torch, Hit, Clear, Arena, Won, Fall, Help, Finish }
enum NovaOpenField { Available, State, Run, Term, Host, Nearby, Location, Keys, Pack, Cleared, Receipt, Me, Members, Local, Arena }

function NovaOpen_Start(row, willing, team = false) {
    if (!beyond_open_enter(row, willing)) return false;
    global.NovaOpenGame = {kept: undefined, pending: undefined, sale: undefined, chest: undefined, left: undefined, pickups: [], had: {}, room: -1, regions: {}, behind: [], row: row, team: team, willing: willing, matching: false, leaving: false, delivered: 0, victory: false, completed: false};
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

// A room has one key at the most. It may fall out of a pot here and lie under a soldier there, and it is the same one
#macro NovaOpenKey 1
function NovaOpen_KeyIsTaken() { return beyond_open_route(16777216 + NovaOpenKey); }

// A room has one puzzle at the most. Whoever steps on its switch or moves its block has solved it for everybody, also for those who come later
#macro NovaOpenPuzzle 9000001
function NovaOpen_Puzzle(here) {
    var is_known = beyond_open_route(NovaOpenPuzzle), is_solved = false;
    with (oFloorSwitch) if (RoomIndex == here) {
        if (ActivatedDone) is_solved = true;
        else if (is_known) Activated = true; // as if he had stepped on it
    }
    with (oPushBlock) if (RoomIndex == here && Action != SwitchAction.None) {
        if (Moved) is_solved = true;
        else if (is_known && !Move_Start) { // it stays where it is, and what it hides is there
            Moved = true;
            Switch_Activate(Action, HiddenObjInst);
        }
    }
    if (is_solved && !is_known) NovaOpen_Request(NovaOpenAct.Breach, NovaOpenPuzzle);
}

// A key block opens in just this room. Keep its mark apart from paired doors.
function NovaOpen_Block(thing) { return 10000000 + NovaOpen_Spot(thing); }

function NovaOpen_UnlockBlock(thing, ahead) {
    thing.alarm[0] = 6;
    if (!ahead) audio_play_sound(Sound_DoorUnlock, 1, false);
    thing.Unlocked = true;
}

// He presses once, and at that moment something else may be on its way. So the chest waits for its turn, as long as he stands before it
function NovaOpen_Chest(thing) { global.NovaOpenGame.chest = thing; }

function NovaOpen_Open() {
    var game = global.NovaOpenGame, chest = game.chest;
    if (chest == undefined) return;
    if (!instance_exists(chest) || chest.image_index != 0 || distance_to_object(chest) > 16) game.chest = undefined;
    else if (variable_instance_exists(chest, "NovaGranted")) {
        if (!NovaOpen_HandsFree()) return;
        game.chest = undefined;
        UpdateState(LinkState.TreasureOpening);
        if (chest.object_index == oTreasureLarge) TreasureLarge_Open(chest); else Treasure_Open(chest);
    } else {
        var is_key = chest.ContentsObj == ItemClass.Key;
        NovaOpen_Request(is_key ? NovaOpenAct.Key : NovaOpenAct.Chest, is_key ? NovaOpenKey : NovaOpen_Spot(chest), chest, is_key ? ItemClass.Key : ItemClass.Treasure, 1);
    }
}

// Of Link. He takes nothing while he walks through a door, or the room would wait for him for good
function NovaOpen_HandsFree() {
    return (State == LinkState.Standing || State == LinkState.Walking || State == LinkState.Pushing) && !instance_exists(ItemHolding) && global.DB_Inst == noone && oCamera.RoomTransition == NONE;
}

// Where Link is: the room, and the place in it in the same numbers as a spot
function NovaOpen_Stands() { return {where: NovaOpen_Room(), spot: clamp(round(oLink.x - global.CurrentRoomX), 0, 2047) + 2048 * clamp(round(oLink.y - global.CurrentRoomY), 0, 2047)}; }

// `stood`: where he was when he touched it. The host goes by that, for until it hears of it he walks on, also through a door
function NovaOpen_Request(kind, spot, thing = noone, item = 0, amount = 0, price = 0, stood = NovaOpen_Stands()) {
    var game = global.NovaOpenGame;
    if (game.pending != undefined || game.leaving || game.room != NovaOpen_Room() || beyond_open_info(NovaOpenField.State) != 1) return false;
    if (!beyond_open_ask(kind, stood.where, spot, item, amount, price, stood.spot)) return false;
    game.pending = {kind: kind, thing: thing, where: stood.where, spot: spot, amount: amount, pickups: []};
    return true;
}

// Whether the host has a say in it. What somebody has put down himself is his. A key that the floor was made with lies there without saying where it comes from
function NovaOpen_IsFind(thing) { return !variable_instance_exists(thing, "From") || thing.From != ItemFrom.Inventory; }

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
    var game = global.NovaOpenGame, kind = thing.Class;
    if (variable_instance_exists(thing, "NovaGranted")) {
        NovaOpen_Hand(thing);
        return;
    }
    if (game.leaving || game.room != NovaOpen_Room() || beyond_open_info(NovaOpenField.State) != 1 || array_length(game.pickups) >= 64) return;
    if (NovaOpen_Waits(game.pickups, thing) || (game.pending != undefined && NovaOpen_Waits(game.pending.pickups, thing))) return;
    if (!variable_instance_exists(thing, "NovaSource")) thing.NovaSource = kind == ItemClass.Key ? NovaOpenKey : NovaOpen_Spot(thing);
    var is_small = kind == ItemClass.Rupee || kind == ItemClass.Heart || kind == ItemClass.Magic; // used up at once, and a pile has many
    array_push(game.pickups, {thing: thing, kind: kind, index: thing.Index, amount: amount, sound: thing.Get_Sound, spot: thing.NovaSource, stood: NovaOpen_Stands(), is_small: is_small});
    if (is_small) instance_deactivate_object(thing);
}

function NovaOpen_Waits(list, thing) {
    for (var i = 0; i < array_length(list); i++) if (list[i].thing == thing) return true;
    return false;
}

function NovaOpen_Mark(where, one) { return string(where) + ":" + string(one.kind) + ":" + string(one.spot); }

// Only one request travels at a time, and a pile has many rupees. So everything small that Link has touched in the meantime goes in the next one, under the name of
// the first. Until the answer it sleeps
function NovaOpen_Collect() {
    var game = global.NovaOpenGame, waiting = game.pickups, goes = [], stays = [], sum = 0;
    if (game.pending != undefined) return;
    for (var i = 0; i < array_length(waiting); i++) {
        var one = waiting[i], where = one.stood.where;
        if (!one.is_small && where == game.room && (!instance_exists(one.thing) || !one.thing.Get_WhenLinkCollides)) continue;
        if (game.had[$ NovaOpen_Mark(where, one)] != undefined) { // the same thing once more pays nothing
            instance_activate_object(one.thing);
            instance_destroy(one.thing);
            continue;
        }
        if (array_length(goes) && !(one.is_small && goes[0].is_small && where == goes[0].stood.where)) {
            array_push(stays, one);
            continue;
        }
        array_push(goes, one);
    }
    game.pickups = stays;
    if (array_length(goes) == 0) return;
    var face = goes[0];
    for (var i = 0; i < array_length(goes); i++) if (goes[i].kind == face.kind) sum += goes[i].amount; // rupee colours are denominations of the same currency
    var act = face.kind == ItemClass.Key ? NovaOpenAct.Key : NovaOpenAct.Drop, item = face.kind + (face.is_small ? 0 : 256 * max(0, face.index));
    if (NovaOpen_Request(act, face.spot, noone, item, clamp(sum, 1, 9999), 0, face.stood)) game.pending.pickups = goes;
    else game.pickups = array_concat(goes, stays);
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
    var is_here = pending.where == NovaOpen_Room();
    if (pending.thing != noone) { // a chest. He may have gone on, and then it is his when he comes back
        if (answer == 1) NovaOpen_Keep(pending.thing); else game.chest = undefined;
    }
    for (var i = 0; i < array_length(pending.pickups); i++) {
        var one = pending.pickups[i], mark = NovaOpen_Mark(pending.where, one);
        if (answer == 1) {
            game.had[$ mark] = true;
            if (!one.is_small) {
                NovaOpen_Keep(one.thing);
                if (is_here && instance_exists(one.thing) && State != LinkState.AutoMove && oCamera.RoomTransition == NONE) NovaOpen_Hand(one.thing);
                continue;
            }
            // Only a receipt can pay, even across a doorway
            instance_activate_object(one.thing);
            instance_destroy(one.thing);
            Item_Get(one.kind, one.index, one.amount);
            if (i == 0 && one.sound != noone) audio_play_sound(one.sound, 1, false); // one for all of them, as in the game itself
            game.delivered++;
        } else if (is_here) instance_activate_object(one.thing); // it lies there again
    }
}

// What the host has given him is his, also if he was gone before the answer came. Then it waits for him in its room
function NovaOpen_Keep(thing) {
    var sleeps = !instance_exists(thing);
    instance_activate_object(thing);
    if (!instance_exists(thing)) return;
    thing.NovaGranted = true;
    if (sleeps) instance_deactivate_object(thing);
}

// Of Link. A key is on the ring already
function NovaOpen_Hand(thing) {
    var amount = global.ItemData[thing.Class].Type == ItemType.Inv_Chrg ? thing.Amount : max(thing.Amount, 1);
    if (thing.Class != ItemClass.Key && !Item_Get(thing.Class, thing.Index, amount)) return;
    if (thing.Get_Sound != noone) audio_play_sound(thing.Get_Sound, 1, false);
    instance_destroy(thing);
    global.NovaOpenGame.delivered++;
}

// `ahead`: of the room that he comes to next. What is open there is open without a sound, and what a switch or a torch sets off waits until he is in
function NovaOpen_Locks(ahead = false) {
    var here = global.CurrentRoomIndex;
    global.Inventory.ItemData[ItemClass.Key].Amount = beyond_open_info(NovaOpenField.Keys);
    if (NovaOpen_KeyIsTaken()) NovaOpen_KeyGoes(here);
    with (oKeyBlock) if (RoomIndex == here && !Unlocked && beyond_open_route(NovaOpen_Block(id))) NovaOpen_UnlockBlock(id, ahead);
    with (oDoor) if (RoomIndex == here && ConnectedRoomIndex >= 0) {
        var mark = NovaOpen_Door(id);
        if (beyond_open_route(mark)) {
            if (Status == DoorStatus.Locked && !Unlock) {
                Unlock = true;
                if (!ahead) audio_play_sound(Sound_DoorUnlock, 1, false);
            }
            if (Status == DoorStatus.Secret_Closed) {
                Status = DoorStatus.Secret_Open;
                UpdateStatus = true;
            }
        } else if (Status == DoorStatus.Secret_Open) {
            NovaOpen_Request(NovaOpenAct.Breach, mark, noone, global.Level.Index * 256 + ConnectedRoomIndex);
        }
    }
    if (ahead) return;
    NovaOpen_Puzzle(here);
    with (oCastleWallDoor) {
        if (beyond_open_route(9000000)) Opened = true;
        else if (Opened) NovaOpen_Request(NovaOpenAct.Breach, 9000000);
    }
    with (oTorch) if (RoomIndex == here && IsSwitch) {
        var mark = NovaOpen_Spot(id);
        if (beyond_open_route(mark)) {
            if (!Lit) Lighting = true;
        } else if (Lit) NovaOpen_Request(NovaOpenAct.Torch, mark);
    }
}

// Somebody has the key of this room, and it is on the ring of all. So nobody finds it a second time. The chest is open, and nothing falls out of a pot or a soldier.
// Only whoever has it from the chest still opens it and holds it up
function NovaOpen_KeyGoes(here) {
    with (oItem_Treasure) if (RoomIndex == here && ContentsObj == ItemClass.Key && !variable_instance_exists(id, "NovaGranted")) image_index = 1;
    with (oTreasureLarge) if (ContentsObj == ItemClass.Key && Dungeon_GetRoomIndex(x, y) == here && !variable_instance_exists(id, "NovaGranted")) image_index = 1;
    with (oPickupObj) if (RoomIndex == here && ContentsObj == ItemClass.Key) ContentsObj = -1;
    with (oEnemy) if (RoomIndex == here && ItemHolding == ItemClass.Key) ItemHolding = -1;
    with (oItem_Key) if (!ShopItem && SpawnType != ItemSpawnType.Float && Dungeon_GetRoomIndex(x, y) == here) instance_destroy();
}

// Of a foe: by what the host knows it. In the first pack everybody meets the same ones at the same places, so their starting point says who they are, also after they have
// moved. A pack that comes back stands somewhere else in every game. There the second rat of one is the second rat of all
function NovaOpen_Foe(place) {
    var kind = (object_index mod 1024) * 4194304;
    if (place.pack < 2) return kind + clamp(round(Reset_StartY - global.CurrentRoomY), 0, 2046) * 2048 + clamp(round(Reset_StartX - global.CurrentRoomX), 0, 2047);
    if (!variable_instance_exists(id, "NovaNumber") || NovaNumber.pack != place.pack) {
        var name = string(object_index), number = place.numbers[$ name] ?? 0;
        place.numbers[$ name] = number + 1;
        NovaNumber = {pack: place.pack, number: number};
    }
    array_push(SaveVariables, "NovaNumber"); // Enemy_Reset makes a new one of it whenever he comes in
    return kind + 2047 * 2048 + NovaNumber.number;
}

// Starting point or number, kind and pack identify a foe even after it moves.
// Apply only the part of another player's blow that the local game has not seen yet.
// `ahead`: Link is not there yet. He did not see the blows either, so whoever has fallen is simply gone
function NovaOpen_Combat(place, ahead) {
    var here = global.CurrentRoomIndex;
    with (oEnemy) if (RoomIndex == here && variable_instance_exists(id, "Reset_StartX") &&
        (Enemy_GoodForSpecialAttack(object_index) || Enemy_CanBeHidden(object_index))) {
        if (!variable_instance_exists(id, "NovaVital") || NovaVital.pack != place.pack) NovaVital = {spot: NovaOpen_Foe(place), pack: place.pack, start: Energy, last: Energy};
        var life = NovaVital;
        if (life.last > Energy) NovaOpen_Blow(place, life, life.last - max(0, Energy));
        var lost = NovaOpen_Lost(life, Energy), falls = Energy - lost <= EnemyEnergyConsideredDead;
        if (lost > 0 && ahead) {
            if (falls) NovaOpen_Gone(); else Energy -= lost;
        } else if (lost > 0 && (falls || !NovaOpen_Hides())) {
            if (falls && Enemy_CanBeHidden(object_index)) for (var i = 0; i < 4; i++) alarm[i] = -1; // none of these brings it back while it falls
            Enemy_Hit_KnockBack(false, lost);
        }
        life.last = Energy;
    }
    NovaOpen_Report(place);
}

// Of a foe whom the others have beaten. Nobody has the key that it carried yet, and the locked door needs it
function NovaOpen_Gone() {
    if (ItemHolding == ItemClass.Key) Enemy_DestroySpawnItem(ItemHolding, Size, ItemSpawnType.DropShort, false);
    instance_destroy();
}

// How much of `energy` the others have taken from somebody, beyond what this game knows already. The host counts in 1/256 hearts, so a little remains of one's own blows. That is
// none of theirs, and a foe that flew back once would do it again. But whoever is dead for them falls here as well
function NovaOpen_Lost(life, energy) {
    var target = max(0, life.start - beyond_open_damage(life.spot) / 256);
    if (target >= life.start) return 0; // nobody has struck. A curse may have made it stronger
    return energy - target > EnemyEnergyConsideredDead || (energy > EnemyEnergyConsideredDead && target <= EnemyEnergyConsideredDead) ? energy - target : 0;
}

// Tells the host of all blows that wait here, as soon as the line is free. They go together: one after the other, those of a long fight would get there seconds later
function NovaOpen_Report(place) {
    for (var told = 0; array_length(place.blows) > 0; told++) {
        var blow = place.blows[0], energy = round(blow.life.start * 256), loss = round(min(blow.life.start, blow.due) * 256);
        if (told == 0 ? !NovaOpen_Request(NovaOpenAct.Hit, blow.life.spot, noone, energy, loss, blow.life.pack, place) : !beyond_open_also(blow.life.spot, energy, loss)) break;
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

// With `falling`, whoever has no energy left or burns does not stand in the way any more
function NovaOpen_IsEmpty(room_index, falling = false) {
    with (oEnemy) if (RoomIndex == room_index && NovaOpen_Counts(object_index) && !(falling && (Energy <= EnemyEnergyConsideredDead || State == EnemyState.OnFire))) return false;
    return true;
}

function NovaOpen_Encounter(ahead = false) {
    var game = global.NovaOpenGame, here = global.CurrentRoomIndex, where = NovaOpen_Room(), key = string(where);
    var place = game.regions[$ key], pack = beyond_open_info(NovaOpenField.Pack);
    if (place == undefined) {
        place = {where: where, spot: 0, pack: pack, kinds: NovaPartyFoes_Kinds(here), hit: false, reported: false, beaten: false, arena: false, lives: {}, blows: [], numbers: {}};
        game.regions[$ key] = place;
    }
    if (global.Level.RoomIndex_Boss == here || global.Level.Index == 13) {
        if (ahead) return;
        if (place.arena && game.team) NovaOpen_Bosses(place); // whoever fights alone has his boss for himself, as in any other adventure
        if (!place.arena) NovaOpen_Challenge(place);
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
        place.numbers = {};
        place.hit = false;
        place.reported = false;
        NovaOpen_Refill(place, here, !ahead);
    }
    NovaOpen_Combat(place, ahead);
    if (place.hit && !place.reported) place.reported = NovaOpen_Request(NovaOpenAct.Hit, 0);
    place.beaten = false;
    if (beyond_open_info(NovaOpenField.Cleared)) {
        with (oEnemy) if (RoomIndex == here && NovaOpen_Counts(object_index)) NovaOpen_Gone();
    } else {
        if (place.reported && NovaOpen_IsEmpty(here)) NovaOpen_Request(NovaOpenAct.Clear, 0);
        place.beaten = (place.hit || place.reported || array_length(place.blows) > 0) && NovaOpen_IsEmpty(here, true);
    }
}

// He has walked on, and of his last room the host does not know everything yet: the blows that wait, and that he has beaten everybody there
function NovaOpen_Left() {
    var game = global.NovaOpenGame, place = game.left;
    if (place == undefined || game.pending != undefined) return;
    if (array_length(place.blows) > 0) NovaOpen_Report(place);
    else if (place.hit && !place.reported) place.reported = NovaOpen_Request(NovaOpenAct.Hit, 0, noone, 0, 0, 0, place);
    else {
        if (place.beaten) NovaOpen_Request(NovaOpenAct.Clear, 0, noone, 0, 0, 0, place);
        place.beaten = false;
        game.left = undefined;
    }
}

// Of a pack that comes back. Whoever went before everybody had fallen still has some of the last one. Only the others come, so all players meet as many
function NovaOpen_Refill(place, here, cloud) {
    var there = NovaPartyFoes_Kinds(here);
    for (var i = 0; i < array_length(place.kinds); i++) {
        var at = array_get_index(there, place.kinds[i]);
        if (at < 0) NovaPartyFoes_Come(here, global.Level.Rooms[here], place.kinds[i], cloud); else array_delete(there, at, 1);
    }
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
    // In a doorway he is in the next room already. So its state is here before he can strike or take anything there
    var where = NovaOpen_Room(), goes = where, around = global.CurrentRoom;
    if (oCamera.RoomTransition != NONE) {
        goes = NovaOpen_Next();
        around = global.TransitionRoom;
    }
    var px = round(oLink.x - around.x), py = round(oLink.y - around.y);
    var frame = oLink.State == LinkState.Walking ? 1 + floor(oLink.image_index) : 0;
    beyond_open_step(goes, clamp(px, 0, 2047), clamp(py, 0, 2047), clamp(oLink.Facing - 1, 0, 3), frame);
    var known = beyond_open_info(NovaOpenField.Location);
    if (beyond_open_info(NovaOpenField.State) != 1 || (known != where && known != goes) || game.leaving) return;
    if (game.room != where) {
        // What is small and a key come after him. Anything that has to go into his bag waits there until he is back
        game.pickups = array_filter(game.pickups, function(one) { return one.is_small || one.kind == ItemClass.Key; });
        game.left = game.regions[$ string(game.room)];
        if (game.left != undefined && game.left.arena) game.left = undefined; // the boss of a fight that is over
        game.chest = undefined;
        game.completed = false;
        game.victory = false;
        if (game.regions[$ string(where)] != undefined) game.regions[$ string(where)].arena = false;
    }
    game.room = where;
    with (oLink) {
        NovaOpen_Deliver();
        NovaOpen_Open();
        NovaOpen_Trade();
        NovaOpen_Collect();
        NovaOpen_Left();
    }
    if (global.SaveLevel) return;
    if (goes == where) {
        NovaOpen_Locks();
        NovaOpen_Encounter();
    } else if (known == goes && oCamera.RoomTransitionInit && !oCamera.ResetEnemies) NovaOpen_Ahead();
}

function NovaOpen_Next() { return global.Level.Index * 256 + global.TransitionRoomIndex; }

// Link still is in the doorway. He finds the next room as the others have left it, and nobody falls or vanishes there before his eyes
function NovaOpen_Ahead() {
    var before = global.CurrentRoomIndex;
    oCamera.SetCurrentRoom(global.TransitionRoomIndex);
    NovaOpen_Locks(true);
    NovaOpen_Encounter(true);
    oCamera.SetCurrentRoom(before);
}

// Bystanders are pictures, never collision objects. Draw them behind the local hero.
// One faint figure stands for a cluster and none covers the player at the doorway.
function NovaOpen_Draw() {
    var game = global.NovaOpenGame, known = beyond_open_info(NovaOpenField.Location), is_here = known == NovaOpen_Room();
    if (beyond_open_info(NovaOpenField.State) != 1 || game.leaving || (!is_here && (oCamera.RoomTransition == NONE || known != NovaOpen_Next()))) return;
    var around = is_here ? global.CurrentRoom : global.TransitionRoom, people = [], count = beyond_open_info(NovaOpenField.Nearby), met = {};
    for (var i = 0; i < count; i++) {
        var who = beyond_open_other(i, 4);
        met[$ string(who)] = true;
        array_push(people, [around.x + beyond_open_other(i, 0), around.y + beyond_open_other(i, 1), beyond_open_other(i, 2) - 1, beyond_open_other(i, 3), who]);
    }
    // In a doorway he sees those of the next room already. Whoever he leaves behind stands still, like everything else there, unless he comes after him
    if (is_here) game.behind = people;
    else for (var i = 0; i < array_length(game.behind); i++) if (met[$ string(game.behind[i][4])] == undefined) array_push(people, game.behind[i]);
    var shown = [], stand = [global.LinkSpr_Stand_Up, global.LinkSpr_Stand_Down, global.LinkSpr_Stand_Left, global.LinkSpr_Stand_Right];
    var walk = [global.LinkSpr_Walk_Up, global.LinkSpr_Walk_Down, global.LinkSpr_Walk_Left, global.LinkSpr_Walk_Right];
    for (var i = 0; i < array_length(people); i++) {
        var px = people[i][0], py = people[i][1];
        var distance = point_distance(x, y, px, py);
        if (distance < 7) continue;
        var overlaps = false;
        for (var j = 0; j < array_length(shown); j++) if (point_distance(shown[j][0], shown[j][1], px, py) < 11) { overlaps = true; break; }
        if (overlaps) continue;
        array_push(shown, [px, py]);
        var dir = people[i][2], frame = people[i][3];
        var opacity = distance < 20 ? 0.26 : (count > 7 ? 0.46 : 0.8);
        draw_sprite_ext(frame ? walk[dir] : stand[dir], max(0, frame - 1), px, py, 1, 1, 0, c_white, opacity);
    }
}
