// What a floor is like that has just been made, in one line of the log for engine/tests/stairs.py: its rooms and doors, everything on it, the dice after
// that, and what he carries. "call NovaFloorTold_On 1" begins it, and with a 2 every thing has a line of its own, and what he carries another one. A second
// hero (engine/docs/PARTY.md) has a line of his own, "[friend]", there and whenever somebody calls NovaFloorTold_Friend.
global.NovaFloorTold = {much: 0, falls: false, level: undefined};

function NovaFloorTold_On(much) { global.NovaFloorTold.much = much; }

// Of the game, as soon as the floor is complete and before anything moves on it. tools/stage.py puts the call into Link_SetStartingPos
function NovaFloorTold_Made() {
    var much = global.NovaFloorTold.much, rooms = global.Level.Rooms, plan = "", things = [];
    if (much == 0 || global.NovaFloorTold.level == global.Level) return; // the second hero comes out of the same door, when most of it sleeps already
    global.NovaFloorTold.level = global.Level;
    var before = beyond_party_turn(0), carries = string(global.Inventory) + string(global.ItemData); // as JSON a number would be another one after it was read from a file
    for (var i = 0; i < array_length(rooms); i++) {
        plan += NovaFloorTold_Of(rooms[i]);
        for (var j = 0; j < array_length(rooms[i].Doors); j++) plan += NovaFloorTold_Of(rooms[i].Doors[j]);
    }
    // These are there before the floor, or are no part of it, like the weather of the forest that he comes from
    var others = [oLink, oLink_HitBox, oCamera, oRender, oHUD, oGame, oMusic, oNovaScreen, oNovaStage, oIntro, oDepthDrawObjs, oRainDrop, oRainSplash, oLeaf_Outside];
    with (all) if (!array_contains(others, object_index)) array_push(things, object_get_name(object_index) + NovaFloorTold_Of(id));
    array_sort(things, true);
    if (much > 1) for (var i = 0; i < array_length(things); i++) show_debug_message("[thing] " + things[i]);
    if (much > 1) show_debug_message("[carries] " + carries);
    show_debug_message("[floor] " + (global.SaveLevel ? "tent " : "") + string(global.Level.Index) + ": " + string(array_length(rooms)) + " rooms " + md5_string_utf8(plan)
        + ", " + string(array_length(things)) + " things " + md5_string_utf8(string_join_ext("\n", things)) + ", dice " + md5_string_utf8(json_stringify(NovaDice_State()))
        + ", hearts " + string(global.Inventory.ItemData[ItemClass.Heart].Amount) + " rupees " + string(global.Inventory.ItemData[ItemClass.Rupee].Amount)
        + " carries " + md5_string_utf8(carries) + ", counts " + string(global.StatsToAdd));
    beyond_party_turn(before);
    NovaFloorTold_Friend();
}

function NovaFloorTold_Friend() {
    if (!NovaParty_IsOn()) return show_debug_message("[friend] nobody");
    var before = beyond_party_now();
    for (var i = beyond_party_next(0); i >= 0; i = beyond_party_next(i)) {
        beyond_party_turn(i);
        var items = global.Inventory.ItemData;
        show_debug_message("[friend] " + (i > 1 ? string(i) + " " : "") + "hearts " + string(items[ItemClass.Heart].Amount) + " of " + string(items[ItemClass.HeartPiece].Amount) + " rupees " + string(items[ItemClass.Rupee].Amount)
            + " bombs " + string(items[ItemClass.Bombs].Amount[0]) + " carries " + md5_string_utf8(string(global.Inventory)));
    }
    beyond_party_turn(before);
}

// All of its numbers and words by their names. What is a list, a grid or a sound is left out: its number only says how many others there were before.
// A number of an enum is a whole one until it has been in a file, then it is a real
function NovaFloorTold_Of(owner) {
    var names = is_struct(owner) ? variable_struct_get_names(owner) : variable_instance_get_names(owner), text = "";
    var others = ["SpawnAreas", "DB_Script", "Deck", "Script", "SoundID"];
    array_sort(names, true);
    for (var i = 0; i < array_length(names); i++) {
        if (string_ends_with(names[i], "List") || array_contains(others, names[i])) continue;
        var value = is_struct(owner) ? owner[$ names[i]] : variable_instance_get(owner, names[i]);
        if (is_real(value) || is_int64(value) || is_string(value) || is_bool(value)) text += " " + names[i] + "=" + string(value);
    }
    return text + (is_struct(owner) ? "" : " at " + string(owner.x) + " " + string(owner.y)) + ";";
}

// In every End Step
function NovaFloorTold_Watch() {
    var told = global.NovaFloorTold, falls = instance_exists(oLinkDeath);
    if (told.much == 0 || told.falls == falls) return;
    told.falls = falls;
    show_debug_message(told.falls ? "[floor] he falls" : "[floor] he stands");
}
