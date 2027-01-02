// "call NovaOpen_Audit": from here on the game says when something around Link is not as the host knows it, as soon as that has lasted for a while. It also tells what he finds in every
// room and how long he waits for an answer. engine/tests/open_bots.py reads all of it
global.NovaOpenAudit = undefined;
function NovaOpen_Audit() { global.NovaOpenAudit = {room: -1, stays: 0, since: {}, doors: {}, told: {}, asks: undefined, from: 0}; }

function NovaOpen_Audits() {
    var audit = global.NovaOpenAudit, game = global.NovaOpenGame, now = oNovaStage.Frame;
    if (audit == undefined) return;
    if (now mod 10 == 0) show_debug_message("[beat] " + string(now));
    if (audit.asks != game.pending) {
        audit.asks = game.pending;
        audit.from = now;
    }
    if (!instance_exists(oLink) || !is_struct(global.Level) || global.CurrentRoomIndex < 0 || beyond_open_info(NovaOpenField.State) != 1 || global.Paused) return;
    var where = NovaOpen_Room(), doubts = {};
    if (audit.room != where) {
        audit.room = where;
        audit.since = {};
        audit.stays = 0;
    }
    audit.stays++;
    if (game.pending != undefined) doubts[$ "no answer to a request of the kind " + string(game.pending.kind)] = 240;
    if (array_length(game.pickups) > 0) doubts[$ "what he has picked up waits"] = 300;
    if (game.chest != undefined || game.sale != undefined) doubts[$ "a chest or a shop waits"] = 600;
    if (oCamera.RoomTransition == NONE && game.room == where && beyond_open_info(NovaOpenField.Location) == where && !global.SaveLevel) {
        NovaOpen_AuditFoes(audit, where, doubts);
        NovaOpen_AuditLocks(audit, doubts);
    }
    var names = variable_struct_get_names(audit.since);
    for (var i = 0; i < array_length(names); i++) if (doubts[$ names[i]] == undefined) variable_struct_remove(audit.since, names[i]);
    names = variable_struct_get_names(doubts);
    for (var i = 0; i < array_length(names); i++) {
        var lasts = (audit.since[$ names[i]] ?? 0) + 1;
        audit.since[$ names[i]] = lasts;
        if (lasts == doubts[$ names[i]]) show_debug_message("[doubt] " + string(now) + " " + string(where) + " " + names[i]);
    }
}

// Each doubt has its steps: the answer may be on its way, and somebody may still fall
function NovaOpen_AuditFoes(audit, where, doubts) {
    var here = global.CurrentRoomIndex, place = global.NovaOpenGame.regions[$ string(where)], pack = beyond_open_info(NovaOpenField.Pack);
    if (place == undefined || global.Level.RoomIndex_Boss == here || global.Level.Index == 13) return;
    var is_cleared = beyond_open_info(NovaOpenField.Cleared), is_empty = NovaOpen_IsEmpty(here), foes = [];
    with (oEnemy) if (RoomIndex == here && variable_instance_exists(id, "NovaVital")) {
        var lost = NovaOpen_Lost(NovaVital, Energy), name = object_get_name(object_index) + ":" + string(NovaVital.spot);
        if (lost > 0 && !NovaOpen_Hides()) doubts[$ name + " has more energy than for the others"] = 120;
        array_push(foes, name + ":" + string(NovaVital.start));
    }
    if (place.pack != pack) doubts[$ "its enemies are not those of now"] = 60;
    else if (!is_cleared && audit.stays > 1) NovaOpen_AuditTells(audit, "[foes]", string(where) + ":" + string(pack), foes);
    if (is_cleared && !is_empty) doubts[$ "cleared but not empty"] = 120;
    if (!is_cleared && is_empty && place.hit) doubts[$ "empty but not cleared"] = 300;
    if (array_length(place.blows) > 0) doubts[$ "blows wait"] = 300;
}

function NovaOpen_AuditLocks(audit, doubts) {
    var here = global.CurrentRoomIndex, things = [];
    with (oDoor) if (RoomIndex == here && ConnectedRoomIndex >= 0) {
        var mark = NovaOpen_Door(id), name = "door " + string(mark), key = string(real(id)), is_open = beyond_open_route(mark);
        var is_shut = Status == DoorStatus.Locked || Status == DoorStatus.LockedHalf || Status == DoorStatus.Secret_Closed;
        if (audit.doors[$ key] == undefined) audit.doors[$ key] = is_shut;
        if (is_open && is_shut) doubts[$ name + " is open only for the others"] = 180;
        if (!is_open && !is_shut && audit.doors[$ key]) doubts[$ name + " is open only here"] = 180;
        array_push(things, name);
    }
    with (oKeyBlock) if (RoomIndex == here) {
        var name = "key block " + string(NovaOpen_Spot(id));
        if (bool(beyond_open_route(NovaOpen_Block(id))) != bool(Unlocked)) doubts[$ name + " is not as for the others"] = 180;
        array_push(things, name);
    }
    with (oTorch) if (RoomIndex == here && IsSwitch) {
        var name = "torch " + string(NovaOpen_Spot(id));
        if (bool(beyond_open_route(NovaOpen_Spot(id))) != bool(Lit)) doubts[$ name + " is not as for the others"] = 300;
        array_push(things, name);
    }
    if (global.Inventory.ItemData[ItemClass.Key].Amount != beyond_open_info(NovaOpenField.Keys)) doubts[$ "another number of keys"] = 60;
    with (oItem_Treasure) if (RoomIndex == here) array_push(things, "chest " + string(NovaOpen_Spot(id)) + (ContentsObj == ItemClass.Key ? " with the key" : ""));
    with (oTreasureLarge) if (Dungeon_GetRoomIndex(x, y) == here) array_push(things, "large chest " + string(NovaOpen_Spot(id)) + " with " + string(ContentsObj));
    with (oFloorSwitch) if (RoomIndex == here) array_push(things, "switch " + string(NovaOpen_Spot(id)));
    with (oPushBlock) if (RoomIndex == here && Action != SwitchAction.None) array_push(things, "block " + string(NovaOpen_Spot(id)));
    NovaOpen_AuditTells(audit, "[room]", string(audit.room), things);
}

// Only what he finds the first time
function NovaOpen_AuditTells(audit, kind, name, things) {
    if (audit.told[$ kind + name] != undefined) return;
    audit.told[$ kind + name] = true;
    array_sort(things, true);
    var text = "";
    for (var i = 0; i < array_length(things); i++) text += (i ? ", " : " ") + things[i];
    show_debug_message(kind + " " + string(oNovaStage.Frame) + " " + name + text);
}

function NovaOpen_AuditAnswer(answer) {
    var audit = global.NovaOpenAudit, asks = global.NovaOpenGame.pending;
    if (audit == undefined || asks == undefined || audit.asks != asks) return;
    var names = ["breach", "key", "door", "chest", "sale", "drop", "torch", "hit", "clear", "arena", "won", "fall", "help", "finish"];
    show_debug_message("[answer] " + string(oNovaStage.Frame) + " " + names[asks.kind] + " " + string(oNovaStage.Frame - audit.from) + " " + string(answer));
}
