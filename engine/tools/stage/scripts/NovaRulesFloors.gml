// What the laboratory (NovaRules.gml) counts of whole floors: whether the doors of every plan stay as they are when the game turns it, and what the
// rooms of a floor cost and hold.

// A door belongs to the wall that it is in. Two doors that lead to each other lie on both sides of the same wall, and are of the same kind
function NovaRules_Plans() {
    var kinds = ["Castle", "CastleBasement", "CastleJails", "CatacombsSewers", "BossesRuins", "Aghanim", "Special"], turns = ["None", "FlipH", "FlipV", "FlipHV", "RotateCW", "RotateCCW", "FlipHRotateCW", "FlipHRotateCCW"];
    var words = ["open", "closed", "locked", "entrance", "exit"], beside = {Top: [0, -1], Bottom: [0, 1], Left: [-1, 0], Right: [1, 0]};
    for (var kind = 0; kind < array_length(global.Templates_Dungeon); kind++) {
        var plans = array_length(global.Templates_Dungeon[kind]), as_drawn = "", other = [], places = 0;
        for (var turn = 0; turn < (kind == DungeonClass.Special ? 1 : 8); turn++) {  // the places that exist once are never turned
            var counts = array_create(5, 0), rooms = 0, meet = 0, lead = 0, alike = 0, on_top = 0, keys = 0, behind = 0;
            for (var i = 0; i < plans; i++) {
                var plan = Dungeon_TransformedTemplate(kind, turn, i), was = global.Templates_Dungeon[kind][i], taken = {};
                for (var j = 0; j < array_length(plan.Rooms); j++) {
                    var here = plan.Rooms[j];
                    rooms++;
                    for (var gx = here.GridX; gx < here.GridX + here.GridW; gx++) for (var gy = here.GridY; gy < here.GridY + here.GridH; gy++) {
                        var place = string(gx) + "," + string(gy);
                        if (variable_struct_exists(taken, place)) on_top++;
                        taken[$ place] = true;
                    }
                    if (here.SpecialObj == SpecialDungeonObj.Key && was.Rooms[j].SpecialObj == SpecialDungeonObj.Key) keys++;
                    for (var k = 0; k < array_length(here.Doors); k++) {
                        var door = here.Doors[k], away = beside[$ door.Location];
                        if (door.Status < 5) counts[door.Status]++;
                        if (door.ConnectedRoomIndex < 0 || door.ConnectedRoomIndex >= array_length(plan.Rooms)) continue;  // out of this floor
                        lead++;
                        var there = plan.Rooms[door.ConnectedRoomIndex];
                        for (var n = 0; n < array_length(there.Doors); n++) {
                            var back = there.Doors[n];
                            if (back.ConnectedRoomIndex != j || back.Position != door.ConnectedDoorPos || door.Position != back.ConnectedDoorPos) continue;
                            // Straight through the wall, and not further than both of them are thick
                            var dx = there.x + back.x - here.x - door.x, dy = there.y + back.y - here.y - door.y;
                            if (away[0] == 0 ? abs(dx) <= 16 && sign(dy) == away[1] && abs(dy) <= 112 : abs(dy) <= 16 && sign(dx) == away[0] && abs(dx) <= 112) meet++;
                            if (back.Status == door.Status) alike++;
                            break;
                        }
                    }
                }
            }
            var text = [];
            for (var i = 0; i < 5; i++) array_push(text, string(counts[i]) + " " + words[i]);
            text = string(rooms) + " rooms, " + string(on_top) + " on top of each other; doors: " + NovaRules_Row(text) + "; " + string(meet) + " of " + string(lead) + " meet, " + string(alike) + " are alike on both sides; " + string(keys) + " rooms with a key";
            if (turn == 0) as_drawn = text;
            else if (text != as_drawn) array_push(other, turns[turn] + ": " + text);
        }
        NovaRules_Tell("the " + string(plans) + " plans of " + kinds[kind] + " as they are drawn", as_drawn);
        if (kind != DungeonClass.Special) NovaRules_Tell("the " + string(plans) + " plans of " + kinds[kind] + " in the seven other turns", array_length(other) == 0 ? "the same" : string_join_ext("; ", other));
    }
}
// Of the floor on which he is
function NovaRules_Floor() {
    var least = infinity, most = 0, foes = 0, rooms = global.Level.Rooms, awake = [], asleep = [];
    for (var i = 0; i < array_length(rooms); i++) {
        least = min(least, rooms[i].ShopPriceMultiplier);
        most = max(most, rooms[i].ShopPriceMultiplier);
    }
    with (oEnemy) array_push(awake, id);
    instance_activate_object(oEnemy);
    with (oEnemy) { foes++; if (!array_contains(awake, id)) array_push(asleep, id); }
    for (var i = 0; i < array_length(asleep); i++) instance_deactivate_object(asleep[i]);
    NovaRules_Tell("floor " + string(global.Level.Index) + " with challenge " + string(global.ChallengeOptions[ChallengeOption.Enemies]) + " of the enemies", string(array_length(rooms)) + " rooms, " + string(foes) + " enemies, prices times " + string(least) + " to " + string(most));
}
