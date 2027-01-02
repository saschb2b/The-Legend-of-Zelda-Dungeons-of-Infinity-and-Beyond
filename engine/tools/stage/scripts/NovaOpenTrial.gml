// The loopback harness is the only program with this script and a test relay.
// It supplies fresh anonymous players. No saved game or private invitation is loaded.
function NovaOpen_Fixture(row = 0, willing = true, point = 0, team = false) {
    if (!NovaOpen_Start(row, willing, team)) throw "open trial needs its isolated service";
    global.NovaOpenGame.mark = point;
}

// Draw the public play page without giving this test a socket or starting a search.
function NovaOpen_Notice() {
    if (!instance_exists(oMenu) || oMenu.Page != "together" || beyond_open_info(NovaOpenField.Available)) throw "expected an offline menu";
    with (oMenu) NovaOpen_Go("open-ask");
}

// The parent cuts the connection at the guest's own transaction or actual room
// transition. This works even if one of the games takes longer to start.
function NovaOpen_Watch() {
    var game = global.NovaOpenGame;
    if (!instance_exists(oGame)) {
        if (!game.matching) NovaOpen_Step();
        return;
    }
    if (global.NovaOpenFight != undefined) NovaOpen_Fights();
    NovaOpen_Audits();
    var point = game[$ "mark"] ?? 0;
    // A single transport test holds the old endpoint for a staged rejoin.
    // All other disconnects take the normal route back to the menu.
    if (point == -1 && beyond_open_info(NovaOpenField.State) < 0) {
        game.leaving = true;
        game.mark = 0;
    }
    if (point <= 0) return;
    if ((point == 1 && game.pending != undefined && game.pending.kind == NovaOpenAct.Sale) ||
        (point == 2 && game.delivered >= 2 && oCamera.RoomTransition != NONE)) {
        beyond_open_mark(point);
        game.mark = 0;
    }
}

function NovaOpen_Tell() {
    var game = global.NovaOpenGame;
    if (game == undefined && instance_exists(oMenu) && oMenu.Page == "together" && oMenu.Together.page == "open-ended") {
        show_debug_message("[open-ended] " + string(oNovaStage.Frame));
        return;
    }
    if (game == undefined || !instance_exists(oLink)) throw "no open adventure";
    var bag = global.Inventory.ItemData, potions = 0;
    for (var b = 0; b < array_length(global.Inventory.Bags); b++) {
        var pack = global.Inventory.Bags[b];
        for (var s = 0; s < pack.SlotCount; s++) {
            var slot = pack.Slots[s];
            if (slot.ItemClass == ItemClass.Potion && slot.ItemIndex == 1) potions += slot.Amount;
        }
    }
    show_debug_message("[open] " + string(oNovaStage.Frame) + " state " + string(beyond_open_info(NovaOpenField.State))
        + " term " + string(beyond_open_info(NovaOpenField.Term)) + " host " + string(beyond_open_info(NovaOpenField.Host))
        + " members " + string(beyond_open_info(NovaOpenField.Members)) + " nearby " + string(beyond_open_info(NovaOpenField.Nearby))
        + " floor " + string(global.Level.Index) + " room " + string(global.CurrentRoomIndex)
        + " x " + string(round(oLink.x - global.CurrentRoomX)) + " y " + string(round(oLink.y - global.CurrentRoomY))
        + " remote " + string(beyond_open_other(0, 0)) + " last " + string(beyond_open_info(NovaOpenField.Receipt))
        + " deliveries " + string(game.delivered) + " purse " + string(bag[ItemClass.Rupee].Amount + oHUD.AddRupees)
        + " potions " + string(potions) + " sword " + string(instance_exists(oSword))
        + " travel " + string(oCamera.RoomTransition != NONE) + " team " + string(game.team));
}

// "call NovaOpen_Late 60": from here on every answer takes that many steps longer, as over a slow line
global.NovaOpenLate = {steps: 0, from: -1};
function NovaOpen_Late(steps) { global.NovaOpenLate = {steps: steps, from: -1}; }

function NovaOpen_LateAnswer() {
    var late = global.NovaOpenLate, now = oNovaStage.Frame;
    if (late.from < 0) late.from = now;
    if (now - late.from < late.steps) return 0;
    var answer = beyond_open_answer();
    if (answer == 0) return 0;
    late.from = -1;
    NovaOpen_AuditAnswer(answer);
    return answer;
}

// "call NovaOpen_Stay" keeps his place, and "call NovaOpen_Return" puts him there again from wherever he has gone
global.NovaOpenStay = undefined;
function NovaOpen_Stay() { global.NovaOpenStay = {place: global.CurrentRoomIndex, px: oLink.x - global.CurrentRoomX, py: oLink.y - global.CurrentRoomY, level: oLink.FloorLevel}; }

function NovaOpen_Return() {
    var stay = global.NovaOpenStay;
    oNovaStage.GoRoom(stay.place);
    oNovaStage.PlaceAt(stay.px, stay.py, stay.level);
    oLink.Facing = UP;
}

// "call NovaOpen_Loose": a key lies openly on the floor, as __Dungeon_Draw_SpecialObjs makes it
function NovaOpen_Loose() { instance_create_layer(oLink.x + 40, oLink.y, "Objs_" + oLink.FloorLevelStr, oItem_Key); }

// "call NovaOpen_ToKey": Link goes to the nearest key that lies here, if there is one
function NovaOpen_ToKey() {
    var one = instance_nearest(oLink.x, oLink.y, oItem_Key);
    if (one != noone) oNovaStage.PlaceAt(one.x - global.CurrentRoomX, one.y - global.CurrentRoomY, -1);
}

// "call NovaOpen_Clears": as if somebody else had beaten everybody in this room
function NovaOpen_Clears() { if (!NovaOpen_Request(NovaOpenAct.Clear, 0)) throw "the line is busy"; }

// "call NovaOpen_Elsewhere 27": as if somebody else had just cleared that room of this floor, or solved its puzzle with "0 9000001". For a moment the host sees him there
function NovaOpen_Elsewhere(place, act = NovaOpenAct.Clear, spot = 0) {
    var where = global.Level.Index * 256 + place, acts = act == NovaOpenAct.Clear ? [NovaOpenAct.Hit, act] : [act];
    for (var i = 0; i < array_length(acts); i++) {
        repeat (4) beyond_open_step(where, 128, 128, 0, 0);
        if (!beyond_open_ask(acts[i], where, spot, 0, 0, 0, 0)) throw "the line is busy";
        repeat (4) beyond_open_step(where, 128, 128, 0, 0);
        if (beyond_open_answer() != 1) throw "the host has refused it";
    }
}

// "call NovaOpen_Look 6": whether the host counts that room as cleared. For a moment it sees him there
function NovaOpen_Look(place) {
    repeat (4) beyond_open_step(global.Level.Index * 256 + place, 128, 128, 0, 0);
    show_debug_message("[look] " + string(oNovaStage.Frame) + " " + string(beyond_open_info(NovaOpenField.Cleared)));
    repeat (4) beyond_open_step(NovaOpen_Room(), 128, 128, 0, 0);
}

// "call NovaOpen_Raid 27": as if somebody else had beaten one enemy of that room of this floor and had struck another one
function NovaOpen_Raid(place) {
    var before = global.CurrentRoomIndex, where = global.Level.Index * 256 + place, struck = [];
    Dungeon_RoomActivate(place);
    oCamera.SetCurrentRoom(place);
    with (oEnemy) if (RoomIndex == place && array_length(struck) < 2) array_push(struck, [NovaOpen_Foe({pack: 1}), Energy * 256]);
    oCamera.SetCurrentRoom(before);
    Dungeon_RoomDeActivate(place);
    for (var i = 0; i < array_length(struck); i++) {
        repeat (4) beyond_open_step(where, 128, 128, 0, 0);
        if (!beyond_open_ask(NovaOpenAct.Hit, where, struck[i][0], struck[i][1], i == 0 ? struck[i][1] : 128, 1, 0)) throw "the line is busy";
        repeat (4) beyond_open_step(where, 128, 128, 0, 0);
        if (beyond_open_answer() != 1) throw "the host has refused it";
    }
}

// "call NovaOpen_Peek 27": whether Link is on his way there, how many enemies he sees in that room, how many of them fly back or come out of a cloud, and how far the nearest one is
function NovaOpen_Peek(place) {
    var foes = 0, moved = 0, least = 1000;
    with (oEnemy) if (RoomIndex == place && NovaOpen_Counts(object_index)) {
        foes++;
        moved += State == EnemyState.KnockBack;
        least = min(least, point_distance(x, y, oLink.x, oLink.y));
    }
    with (oPoof) moved += Dungeon_GetRoomIndex(x, y) == place;
    show_debug_message("[peek] " + string(oNovaStage.Frame) + " " + string(oCamera.RoomTransition != NONE) + " " + string(foes) + " " + string(moved) + " " + string(round(least)));
}

// "call NovaOpen_Solved": whether the host knows that the puzzle of this room is solved, whether it is so here, how many doors are shut and how many chests hidden
function NovaOpen_Solved() {
    var here = global.CurrentRoomIndex, solved = 0, shut = 0, hidden = 0;
    with (oFloorSwitch) if (RoomIndex == here) solved += ActivatedDone;
    with (oPushBlock) if (RoomIndex == here && Action != SwitchAction.None) solved += Moved;
    with (oDoor) if (RoomIndex == here && Status == DoorStatus.Closed) shut++;
    with (oItem_Treasure) if (RoomIndex == here && IsSwitchTreasure) hidden++;
    show_debug_message("[solved] " + string(oNovaStage.Frame) + " " + string(beyond_open_route(9000001)) + " " + string(solved) + " " + string(shut) + " " + string(hidden));
}

// "call NovaOpen_Through 27": he goes through the door that leads there, as if he had walked
function NovaOpen_Through(place) {
    var way = noone;
    with (oDoor) if (RoomIndex == global.CurrentRoomIndex && ConnectedRoomIndex == place) way = id;
    if (way == noone) throw "no door leads there";
    oNovaStage.WalkThrough(way);
}

// "call NovaOpen_Foes oEnemy_Popo": five of a kind stand around Link and wait for him. With a 1 behind it they do as they like
global.NovaOpenFoes = [];
function NovaOpen_Foes(name, free = 0) {
    var kind = asset_get_index(string_replace_all(name, " ", "_")); // the stage takes the lines out of a word
    var at = [[-64, -40], [64, -40], [-64, 40], [64, 40], [0, -64]];
    for (var i = 0; i < array_length(at); i++) {
        var one = instance_create_layer(oLink.x + at[i][0], oLink.y + at[i][1], "Objs_Upper", kind, {FloorLevel: UPPER, RoomIndex: oLink.RoomIndex, SectionID: 0, ItemHolding: -1});
        with (one) {
            if (!free) {
                State = EnemyState.Stunned;
                StunCounter = 100000;
            }
            EnergyMax = 8;
            Energy = 8;
        }
        array_push(global.NovaOpenFoes, {foe: one, spot: 0});
    }
}

// "call NovaOpen_Carry": each of them has the key of this room
function NovaOpen_Carry() { for (var i = 0; i < array_length(global.NovaOpenFoes); i++) with (global.NovaOpenFoes[i].foe) ItemHolding = ItemClass.Key; }

// "call NovaOpen_Strike": all fall within a moment, three by a sword, one by fire and one as ice
function NovaOpen_Strike() {
    for (var i = 0; i < array_length(global.NovaOpenFoes); i++) with (global.NovaOpenFoes[i].foe) {
        global.NovaOpenFoes[i].spot = NovaVital.spot;
        if (i == 3) Enemy_UpdateState(EnemyState.OnFire);
        else {
            if (i == 4) Enemy_UpdateState(EnemyState.Frozen);
            Enemy_Hit_KnockBack(false, i == 4 ? 1 : Energy);
        }
    }
}

// "call NovaOpen_Scratch": one of them is hit a little
function NovaOpen_Scratch(over = 1, under = 1) {
    with (global.NovaOpenFoes[0].foe) {
        if (variable_instance_exists(id, "NovaVital")) global.NovaOpenFoes[0].spot = NovaVital.spot;
        Enemy_Hit_KnockBack(false, over / under);
    }
}

// "call NovaOpen_Ally 3": somebody else has struck each of them so much. The host tells everybody the same, whoever it was
function NovaOpen_Ally(amount) {
    var game = global.NovaOpenGame;
    for (var i = 0; i < array_length(global.NovaOpenFoes); i++) with (global.NovaOpenFoes[i].foe) if (variable_instance_exists(id, "NovaVital")) {
        global.NovaOpenFoes[i].spot = NovaVital.spot;
        NovaOpen_Blow(game.regions[$ string(game.room)], {spot: NovaVital.spot, pack: NovaVital.pack, start: NovaVital.start}, amount);
    }
}

// "call NovaOpen_Rise": the first two come out
function NovaOpen_Rise() {
    for (var i = 0; i < 2; i++) with (global.NovaOpenFoes[i].foe) Enemy_UpdateState(object_index == oEnemy_Wizzrobe ? EnemyState.Shooting : EnemyState.Walking);
}

// "call NovaOpen_Energy": how much each of them still has, and nothing for whoever is gone
function NovaOpen_Energy() {
    var text = "[energy] " + string(oNovaStage.Frame);
    for (var i = 0; i < array_length(global.NovaOpenFoes); i++) text += " " + (instance_exists(global.NovaOpenFoes[i].foe) ? string(global.NovaOpenFoes[i].foe.Energy) : "-");
    show_debug_message(text);
}

// "call NovaOpen_Beat": Link has beaten everybody who lives in this room, or only so many of them
function NovaOpen_Beat(most = 1000) { with (oEnemy) if (RoomIndex == global.CurrentRoomIndex && most-- > 0) Enemy_Hit_KnockBack(false, Energy); }

// "call NovaOpen_Minute": so long he stands where he is, and the clock of the host goes on
function NovaOpen_Minute() { repeat (61 * 60) beyond_open_step(NovaOpen_Room(), round(oLink.x - global.CurrentRoomX), round(oLink.y - global.CurrentRoomY), 0, 0); }

// "call NovaOpen_Fight 1": from here on he strikes the boss whenever it can be struck. With a 0 he only stands there. Every ten steps the game says how much energy is left
global.NovaOpenFight = undefined;
function NovaOpen_Fight(strikes) { global.NovaOpenFight = {strikes: strikes, over: false}; }

function NovaOpen_Fights() {
    var fight = global.NovaOpenFight, frame = oNovaStage.Frame, left = 0, parts = 0;
    if (fight.over) return;
    if (fight.strikes && frame mod 10 == 5) with (oEnemy) {
        if (object_index != oBoss_Armos && object_index != oBoss_Lanmola && object_index != oBoss_Moldorm_Tail && (object_index != oBoss_Aghanim || Intro || GravityBall)) continue;
        if (Hit_Allowed && Enemy_LinkWeaponHit(object_index == oBoss_Aghanim ? LinkWeaponClass.Bomb : LinkWeaponClass.Sword, 0, id, x, y, 0)) break;
    }
    with (oBoss_Armos) if (Energy > 0) { left += Energy; parts++; }
    with (oBoss_Lanmola_C) for (var i = 0; i < 3; i++) if (!Destroyed[i]) { left += Energy[i]; parts++; }
    with (oBoss_Moldorm) { left += Energy; parts++; }
    with (oBoss_Aghanim) { left += Energy; parts++; }
    fight.over = instance_exists(oBossHeartCrystal) || global.GameBeaten;
    if (fight.over || frame mod 10 == 0) show_debug_message("[boss] " + string(frame) + " " + string(left) + " " + string(parts) + (fight.over ? " over" : ""));
}

// "call NovaOpen_Names": how far the nearest enemy in this room is from Link, by what the host knows all of them, and of which pack they are
function NovaOpen_Names() {
    var names = [], least = 1000;
    with (oEnemy) if (RoomIndex == global.CurrentRoomIndex && variable_instance_exists(id, "NovaVital")) {
        array_push(names, string(NovaVital.pack) + ":" + string(NovaVital.spot));
        least = min(least, point_distance(x, y, oLink.x, oLink.y));
    }
    array_sort(names, true);
    var text = "[names] " + string(oNovaStage.Frame) + " " + string(round(least));
    for (var i = 0; i < array_length(names); i++) text += " " + names[i];
    show_debug_message(text);
}

// "call NovaOpen_Wounds": who of them still stands, and how much of its energy the host knows to be gone
function NovaOpen_Wounds() {
    var text = "[wounds] " + string(oNovaStage.Frame);
    for (var i = 0; i < array_length(global.NovaOpenFoes); i++) {
        var one = global.NovaOpenFoes[i];
        text += " " + string(instance_exists(one.foe)) + ":" + string(beyond_open_damage(one.spot) / 256);
    }
    show_debug_message(text);
}

function NovaOpen_Coins(px = 0) {
    var pile = NovaRules_Thing("Rupee", px, 0, UPPER);
    pile.Amount = 60;
}

function NovaOpen_Admit() {
    if (global.NovaOpenGame.delivered != 2) throw "the host has not finished shopping";
    beyond_open_mark(3);
}

function NovaOpen_Back() {
    global.NovaOpenGame.leaving = true;
    if (!NovaOpen_Rejoin()) throw "the former host could not rejoin";
}

function NovaOpen_Part() {
    global.NovaOpenGame.leaving = true;
    beyond_open_leave();
}
