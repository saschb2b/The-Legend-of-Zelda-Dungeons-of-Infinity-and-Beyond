// The laboratory of engine/tests/rules.py: an empty hall in which the game's own scripts run, hands that hold the buttons of a trial, and eyes that tell
// after every step what the trial asks for. What the numbers have to be stands in engine/tests/rules/, not here.
//   rules hall                     makes flat ground of the room that Link is in, with nobody and nothing on it
//   rules fresh X Y WAY            Link stands there, in pixels from the middle of the room, with nothing going on, and chance begins anew
//   rules gear SWORD TUNIC SHIELD GLOVES     what he wears, each from 0 on, -1 is nothing
//   rules friend [DX DY WAY]       another hero steps out of him, or stands there at once, in pixels from Link. "as 1 rules hold ..." are the buttons of the first of them
//   rules hold up&B                he holds these buttons until the next such line, "none" is no button, "on" goes on through the door of "through"
//   rules sees NAME ...            from now on tells these after every step: oLink.x, oEnemy.Energy (of the first one), #oArrow (how many there are),
//                                  ~Sound_SwordCharge (whether it plays), bag.Heart (how much he has of it, bag.Coupon.2 is the third kind), global.Paused, "nothing": no more.
//                                  friend:oLink.x and the like: the same of the second one, friend2: of the third and friend3: of the fourth
//   rules read NAME ...            tells the same once
//   rules probe OBJECT DX DY [LEVEL]     somebody of this kind stands still beside him, with an energy of 1000
//   rules ground KIND X Y W H      lays other ground, in tiles of 8 pixels from the middle of the room: hole, water, spikes, flat
//   rules wall X Y W H             a wall there, in the same tiles
//   rules stairs X Y W H           stairs inside of the room there, as far as his feet know them
//   rules pot X Y                  a pot, in pixels from Link to its middle
//   rules thing NAME X Y LEVEL [INDEX]     such a thing lies there, in pixels from Link, on his floor (1) or the lower one (0)
//   rules shop NAME INDEX PRICE    a counter before him with one such thing on it
//   rules pond X Y W H             the pond of the gems, in the tiles of the ground
//   rules earn N                   that many rupees run into his purse
//   rules apply V0,V1,...          the twelve rows of the challenges
//   rules assist 0|1 0|1           the help with hearts (0) or rupees (1) is off or on
//   rules through FAR BUTTON       he stands so far before an open door of this room, looks at it and goes there, with this button too
//   rules through FAR BUTTON BESIDE BEHIND     the same with a friend, who goes there so many pixels beside and behind him
//   rules through FAR BUTTON BESIDE BEHIND shuts     and the door shuts behind whoever has come through it
//   rules leaves                   the room of this hero falls asleep, as it does behind whoever leaves it
//   rules falls DX DY              a beaten enemy that had a key is a little cloud there, in pixels from Link
//   rules challenge NAME 0|1       WallMaster, NoFood and NoMap
//   rules begin                    a new bag, chance begins anew, and the next floors are the first of their kind
//   rules drop NAME                he drops it, as the bag does it
//   rules gives NAME               he gives it to his friend, as the bag does it
//   rules hands N [HEROES]         a game of chance with all that two or more have (NovaRulesHands.gml)
//   rules save / rules load        his adventure goes into the file, and comes from there into a bag of somebody else
//   rules again                    this adventure ends, and the next begins at once
//   rules status WORDS             tells as a rule what he has then
//   rules table NAME               what a function NovaRules_NAME counts and tells at once
global.NovaRules = {seen: [], held: [[], [], [], []], goes: [], stays: [], ground: [0, 0]};

function NovaRules_Step(frame) {
    var lab = global.NovaRules, who = beyond_party_now();
    if (who == 0 && array_length(lab.seen) > 0) {
        var text = "[w] " + string(frame - 1);
        for (var i = 0; i < array_length(lab.seen); i++) text += " " + NovaRules_See(lab.seen[i]);
        show_debug_message(text);
    }
    for (var i = 0; i < array_length(lab.held[who]); i++) NovaBot_Press(lab.held[who][i]);
    if (beyond_party_next(who) < 0) NovaRulesHands_Step();
}
function NovaRules_Text(value) {
    if (is_undefined(value)) return "-";
    if (is_string(value)) return string_replace_all(value, " ", "_");
    if (is_array(value) || is_struct(value)) return string_replace_all(string(value), " ", "");
    return string_format(real(value), 1, 4);
}
function NovaRules_See(eye) {
    if (eye.friend == 0) return NovaRules_SeeHere(eye);
    if (!NovaParty_Has(eye.friend)) return "-";
    var before = beyond_party_turn(eye.friend), seen = NovaRules_SeeHere(eye);
    beyond_party_turn(before);
    return seen;
}
function NovaRules_SeeHere(eye) {
    if (eye.sound) return string(audio_is_playing(eye.object));
    if (eye.counts) return string(instance_number(eye.object));
    if (eye.everywhere) return NovaRules_Text(variable_instance_get(global, eye.name));
    if (eye.has >= 0) {  // how much he has of it
        if (global.ItemData[eye.has].Type == ItemType.Inv_Upg) return string(global.Inventory.ItemData[eye.has].Index);
        var amount = global.Inventory.ItemData[eye.has].Amount;
        return NovaRules_Text(is_array(amount) ? amount[eye.kind] : amount);
    }
    if (!instance_exists(eye.object)) return "-";
    var one = instance_find(eye.object, 0);
    return variable_instance_exists(one, eye.name) || string_pos("bbox", eye.name) == 1 || eye.name == "x" || eye.name == "y" || eye.name == "image_index"
        ? NovaRules_Text(variable_instance_get(one, eye.name)) : "-";
}
function NovaRules_Eyes(words) {
    var eyes = [];
    for (var i = 3; i < array_length(words); i++) {
        var word = words[i], friend = max(string_pos("friend:", word) == 1, 2 * (string_pos("friend2:", word) == 1), 3 * (string_pos("friend3:", word) == 1));
        if (friend > 0) word = string_delete(word, 1, string_pos(":", word));
        var first = string_char_at(word, 1), eye = {friend: friend, sound: first == "~", counts: first == "#", object: noone, name: "", has: -1, kind: 0, everywhere: false};
        if (eye.sound || eye.counts) word = string_delete(word, 1, 1);
        else {
            var parts = string_split(word, ".");
            word = parts[0];
            eye.name = parts[1];
            if (array_length(parts) > 2) eye.kind = real(parts[2]);
        }
        if (word == "global") {
            eye.everywhere = true;
            array_push(eyes, eye);
            continue;
        }
        if (word == "bag") {
            for (var j = 0; j < ItemClasses; j++) if (ObjIndexFromItemClass(j) >= 0 && object_get_name(ObjIndexFromItemClass(j)) == "oItem_" + eye.name) eye.has = j;
            if (eye.has < 0) throw "there is no " + eye.name;
            array_push(eyes, eye);
            continue;
        }
        eye.object = asset_get_index(word);
        if (eye.object < 0) throw "nothing is called " + word;
        array_push(eyes, eye);
    }
    return eyes;
}
function NovaRules_Do(words) {
    var lab = global.NovaRules;
    switch (words[2]) {
        case "hall": return NovaRules_Hall();
        case "fresh": return NovaRules_Fresh(real(words[3]), real(words[4]), words[5]);
        case "gear": return NovaRules_Gear(real(words[3]), real(words[4]), real(words[5]), real(words[6]));
        case "friend": return NovaRules_Friend(words);
        case "hold": lab.held[beyond_party_now()] = words[3] == "none" ? [] : (words[3] == "on" ? lab.goes : string_split(words[3], "&")); return "holds " + words[3];
        case "sees":
            lab.seen = words[3] == "nothing" ? [] : NovaRules_Eyes(words);
            return "sees " + string(array_length(lab.seen));
        case "read":
            var eyes = NovaRules_Eyes(words), text = "";
            for (var i = 0; i < array_length(eyes); i++) text += " " + NovaRules_See(eyes[i]);
            show_debug_message("[r] " + string(oNovaStage.Frame) + text);
            return "read";
        case "probe": return NovaRules_Probe(asset_get_index(words[3]), real(words[4]), real(words[5]), array_length(words) > 6 ? real(words[6]) : UPPER);
        case "ground":
            var place = global.Level.Rooms[global.CurrentRoomIndex];
            return NovaRules_Ground(words[3], place.TileW / 2 + real(words[4]), place.TileH / 2 + real(words[5]), real(words[6]), real(words[7]));
        case "wall":
            var place = global.Level.Rooms[global.CurrentRoomIndex];
            WallObj_Create("Objs_Upper", place.x + place.width / 2 + real(words[3]) * 8, place.y + place.height / 2 + real(words[4]) * 8, real(words[5]), real(words[6]));
            return "a wall";
        case "stairs":
            var place = global.Level.Rooms[global.CurrentRoomIndex];
            with (WallObj_Create("Objs_Upper", place.x + place.width / 2 + real(words[3]) * 8, place.y + place.height / 2 + real(words[4]) * 8, real(words[5]), real(words[6]))) {
                FloorLevel = UPPER;
                BlockLink = false;
                BlockLinkCarry = false;
                BlockProjectiles = false;
                IsStairs = true;
            }
            return "stairs";
        case "pot": Pot_Create(global.CurrentRoomIndex, oLink.x + real(words[3]) - 8, oLink.y + real(words[4]) - 8, -1); return "a pot";
        case "thing": NovaRules_Thing(words[3], real(words[4]), real(words[5]), real(words[6]), array_length(words) > 7 ? real(words[7]) : 0); return "there lies " + words[3];
        case "shop": return NovaRules_Shop(words[3], real(words[4]), real(words[5]));
        case "pond": return NovaRules_Pond(real(words[3]), real(words[4]), real(words[5]), real(words[6]));
        case "earn": Item_Consume(ItemClass.Rupee, 0, real(words[3])); return "earns " + words[3];
        case "apply":
            var values = string_split(words[3], ",");
            for (var i = 0; i < array_length(values); i++) values[i] = real(values[i]);
            NovaChallenges_Apply(values);
            return "challenges of level " + string(NovaChallenges_Level(values));
        case "assist": NovaAssist_Set(real(words[3]), real(words[4]) == 1); return "assist " + words[3] + " is " + words[4];
        case "through": return NovaRules_Through(words);
        case "leaves": Dungeon_RoomDeActivate(global.CurrentRoomIndex); return "room " + string(global.CurrentRoomIndex) + " falls asleep";
        case "falls":
            var cloud = instance_create_layer(oLink.x + real(words[3]), oLink.y + real(words[4]), "ObjsHighest", oEnemy_Destroy, {SpawnItem: ItemClass.Key, Size: EnemySize.Small, y_base: oLink.y + real(words[4])});
            cloud.FloorLevel = oLink.FloorLevel;
            return "a cloud with a key";
        case "challenge":
            var names = ["NoMap", "NoFood", "WallMaster"];
            for (var i = 0; i < 3; i++) if (names[i] == words[3]) { global.Challenges[i] = real(words[4]); return words[3] + " " + words[4]; }
            throw "no challenge is called " + words[3];
        case "begin":
            NovaChallenges_Apply(NovaChallenges_None());
            NovaRules_Begin();
            for (var i = 0; i < DungeonClasses - 1; i++) global.Users[global.UserIndex].DungeonSeqIndex[i] = 0;
            random_set_seed(1);
            return "a new bag";
        case "drop": return NovaRules_Drop(NovaRules_Class(words[3]));
        case "gives": return NovaRules_Gives(NovaRules_Class(words[3]));
        case "hands": return NovaRulesHands_Begin(real(words[3]), array_length(words) > 4 ? real(words[4]) : 2);
        case "save": User_SaveGame(); return "saved";
        case "load": NovaRules_Load(); return "loaded";
        case "again": instance_create_layer(0, 0, "System", oQuit, {QuitTo: 0}); return "another adventure";
        case "status":
            var what = [];
            for (var i = 3; i < array_length(words); i++) array_push(what, words[i]);
            NovaRules_Tell(string_join_ext(" ", what), NovaRules_Status());
            return "status";
        case "table": script_execute(asset_get_index("NovaRules_" + words[3])); return "table " + words[3];
    }
    throw "the laboratory cannot do " + words[2];
}
// The line of a rule that a function has counted: "[rule] what it is: its number"
function NovaRules_Tell(name, value) {
    show_debug_message("[rule] " + name + ": " + (is_string(value) ? value : NovaRules_Text(value)));
}

function NovaRules_Maps() {
    return [global.TMID_Floor_Lower, global.TMID_Walls_Lower, global.TMID_Decor_Lower, global.TMID_StairMonuments, global.TMID_StairMonumentsDecor, global.TMID_Walls_Upper,
        global.TMID_Decor_Upper, global.TMID_Tiles_Higher, global.TMID_Tiles_Highest, global.TMID_Tiles_Ceiling, global.TMID_Water_Lower, global.TMID_Water_Upper, global.TMID_Lava];
}
function NovaRules_Hall() {
    var lab = global.NovaRules, place = global.Level.Rooms[global.CurrentRoomIndex], left = place.x, top = place.y, floors = [global.TMID_Floor_Lower, global.TMID_Floor_Upper];
    with (all) {
        if (persistent || object_index == oLink || object_index == oLink_HitBox || object_index == oDoor) continue;
        if (x >= left + 40 && y >= top + 40 && x < left + place.width - 40 && y < top + place.height - 40) instance_destroy(id, false);
    }
    // The ground that this room has most of, on both floors: whatever falls asks for the lower one
    for (var i = 0; i < 2; i++) {
        var counts = {}, most = 0;
        for (var row = 5; row < place.TileH - 5; row++) for (var column = 5; column < place.TileW - 5; column++) {
            var tile = tilemap_get(floors[i], place.TileX + column, place.TileY + row), name = string(tile);
            if (tile <= 0) continue;
            counts[$ name] = (variable_struct_exists(counts, name) ? counts[$ name] : 0) + 1;
            if (counts[$ name] > most) { most = counts[$ name]; lab.ground[i] = tile; }
        }
        if (most == 0) throw "this room has no ground";
    }
    NovaRules_Ground("flat", 5, 5, place.TileW - 10, place.TileH - 10);
    lab.stays = [];
    with (all) array_push(lab.stays, id);
    return "a hall of " + string(place.width) + "x" + string(place.height);
}
function NovaRules_Ground(kind, column, row, wide, high) {
    var place = global.Level.Rooms[global.CurrentRoomIndex], maps = NovaRules_Maps();
    for (var ty = row; ty < row + high; ty++) for (var tx = column; tx < column + wide; tx++) {
        var at_x = place.TileX + tx, at_y = place.TileY + ty;
        if (kind == "flat") for (var i = 0; i < array_length(maps); i++) tilemap_set_at_pixel(maps[i], 0, at_x * 8, at_y * 8);
        tilemap_set_at_pixel(global.TMID_Floor_Lower, kind == "hole" ? 0 : global.NovaRules.ground[0], at_x * 8, at_y * 8);
        tilemap_set_at_pixel(global.TMID_Floor_Upper, kind == "hole" ? 0 : (kind == "spikes" ? global.SpikeTileID[0] : global.NovaRules.ground[1]), at_x * 8, at_y * 8);
        if (kind == "water") tilemap_set_at_pixel(global.TMID_Water_Upper, global.WaterTileStart1, at_x * 8, at_y * 8);
    }
    return "ground " + kind;
}
function NovaRules_Gear(sword, tunic, shield, gloves) {
    var items = global.Inventory.ItemData, classes = [ItemClass.Sword, ItemClass.Tunic, ItemClass.Shield, ItemClass.Gloves], indexes = [sword, tunic, shield, gloves];
    for (var i = 0; i < 4; i++) items[classes[i]].Index = indexes[i];
    oLink.AttackPoints = ATTACK();
    oLink.DefensePoints = DEFENSE();
    return "attack " + string(oLink.AttackPoints) + ", defence " + string(oLink.DefensePoints);
}
function NovaRules_Fresh(px, py, way) {
    var lab = global.NovaRules, items = global.Inventory.ItemData, place = global.Level.Rooms[global.CurrentRoomIndex];
    for (var i = NovaPartyMost - 1; i > 0; i--) if (NovaParty_Has(i)) NovaParty_Leave(i, true);
    global.NovaBots = 0;
    global.NovaHands = undefined;
    lab.held = [[], [], [], []];
    with (oSoldierWeapon) instance_destroy(id, false);
    with (all) if (!persistent && !array_contains(global.NovaRules.stays, id)) instance_destroy(id, false);
    NovaRules_Ground("flat", 5, 5, place.TileW - 10, place.TileH - 10);
    global.Paused = false;
    global.DB_Inst = noone;
    global.Cursed = false;
    global.Challenges = [false, false, false];
    NovaRules_Begin();
    with (oHUD) { AddRupees = 0; AddHealth = 0; AddMagic = 0; }
    with (oLink) {
        for (var i = 0; i < 12; i++) alarm[i] = -1;
        ItemHolding = noone;
        SwordCharge = 0;
        SwordChargePlaySound = true;
        SwordChargeAllowed = true;
        Invincible = false;
        HitFlashingStatus = false;
        BounceBack = false;
        StarActive = false;
        Cape = false;
        MoveAssist = false;
        MoveAssistDir = NONE;
        StairsAutoMove = false;
        InDoorPassage = 0;
        InDoor = false;
        vx = 0;
        vy = 0;
        Facing = NovaRules_Way(way);
    }
    items[ItemClass.HeartPiece].Amount = 16;
    items[ItemClass.Heart].Amount = 16;
    items[ItemClass.Magic].Amount = MAGICAMOUNT_MAX;
    NovaRules_Gear(0, 0, -1, -1);
    oNovaStage.PlaceAt(place.width / 2 + px, place.height / 2 + py, UPPER);
    random_set_seed(1);
    return "fresh";
}
function NovaRules_Way(name) {
    var ways = {up: UP, down: DOWN, left: LEFT, right: RIGHT};
    return ways[$ name];
}
function NovaRules_Friend(words) {
    var place = 1;
    while (NovaParty_Has(place)) place++; // that of whoever has gone before, or a new one
    if (!NovaBot_Party(global.NovaBot, beyond_party_size() + 1)) throw "nobody can come in here";
    if (array_length(words) < 6) return "a friend steps out of him";
    var first = oLink.id, before = beyond_party_turn(place);
    with (oLink) {
        NovaPartyFriends_Stand(first.x + real(words[3]), first.y + real(words[4]));
        Facing = NovaRules_Way(words[5]);
        Invincible = false;
        alarm[4] = -1;
        UpdateState(LinkState.Standing);
    }
    beyond_party_turn(before);
    return "a friend stands there";
}
function NovaRules_Through(words) {
    var far = real(words[3]), button = words[4], found = noone, places = ["Top", "Bottom", "Left", "Right"], ways = [UP, DOWN, LEFT, RIGHT], buttons = ["up", "down", "left", "right"];
    with (oDoor) if (RoomIndex == global.CurrentRoomIndex && ConnectedRoomIndex >= 0) { Status = DoorStatus.Open; UpdateStatus = true; if (found == noone) found = id; }
    if (found == noone) throw "no door leads out of this room";
    if (array_length(words) > 7) { // that room sleeps, so "with" doesn't lead there
        found.LinkedDoor.Status = DoorStatus.Closed;
        found.LinkedDoor.UpdateStatus = true;
    }
    oNovaStage.StandAt(found, far);
    var way = array_get_index(places, found.Location), held = button == "none" ? [buttons[way]] : [buttons[way], button];
    oLink.Facing = ways[way];
    global.NovaRules.held[0] = held;
    global.NovaRules.goes = held;
    if (array_length(words) < 7) return "goes through a door " + found.Location;
    var beside = real(words[5]), behind = (way == 0 || way == 2) ? real(words[6]) : -real(words[6]);
    NovaRules_Friend(["", "", "", way < 2 ? beside : behind, way < 2 ? behind : beside, buttons[way]]);
    global.NovaRules.held[1] = held;
    return "goes through a door " + found.Location + " with a friend";
}
// Somebody who stands still and never dies, for a rule about where something hits and how hard
function NovaRules_Probe(object, dx, dy, level) {
    var one = instance_create_layer(oLink.x + dx, oLink.y + dy, level == UPPER ? "Objs_Upper" : "Objs_Lower", object, {FloorLevel: level, RoomIndex: oLink.RoomIndex, SectionID: 0, ItemHolding: -1});
    with (one) {
        State = EnemyState.Stunned;
        StunCounter = 100000;
        EnergyMax = 1000;
        Energy = 1000;
    }
    return "a probe of " + string(one.bbox_right - one.bbox_left) + "x" + string(one.bbox_bottom - one.bbox_top) + " at " + string(one.bbox_left - oLink.x) + "," + string(one.bbox_top - oLink.y);
}
