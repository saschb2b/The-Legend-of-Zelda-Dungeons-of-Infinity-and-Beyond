// Staging commands for tools/patch/doi.py (oNovaStage, Create event). Only stage.droid contains this object.
// nova-stage.txt in the save folder holds one command a line: "FRAME COMMAND ARGUMENTS".
// Each runs in the End Step of its frame, where the game itself builds floors, and logs "[stage] FRAME REPLY".
// Begin Step counts the frames, because a frame that changes rooms has no End Step.
persistent = true;
Frame = -1;
Next = 0;
Commands = [];
if (file_exists("nova-stage.txt")) {
    var file = file_text_open_read("nova-stage.txt");
    while (!file_text_eof(file)) {
        var words = string_split(string_trim(file_text_readln(file)), " ", true);
        if (array_length(words) > 1) array_push(Commands, words);
    }
    file_text_close(file);
}

function RunDue() {
    while (Next < array_length(Commands) && real(Commands[Next][0]) <= Frame) {
        var words = Commands[Next++];
        var reply = "";
        try { reply = Run(words); }
        catch (error) { reply = "error: " + words[1] + ": " + (is_struct(error) ? error.message : string(error)); }
        show_debug_message("[" + (words[1] == "state" ? "state" : "stage") + "] " + string(Frame) + " " + reply);
    }
}
function Run(words) {
    if (words[1] == "state") return State();
    if (!instance_exists(oLink)) throw "start from a route inside the game, such as field";
    switch (words[1]) {
        case "floor": return GoFloor(real(words[2]));
        case "room": return GoRoom(words[2]);
        case "give": return Give(words[2], Number(words, 3, 0), Number(words, 4, 1));
        case "spawn": return Spawn(words[2], Number(words, 3, 48), Number(words, 4, 0));
    }
    throw "unknown command";
}
function Number(words, index, fallback) {
    return array_length(words) > index ? real(words[index]) : fallback;
}
// An object by its full name, or by a word only one of them contains.
function FindObject(word, candidates) {
    var found = [];
    for (var i = 0; i < array_length(candidates); i++) {
        var name = object_get_name(candidates[i]);
        if (string_lower(name) == string_lower(word)) return candidates[i];
        if (string_pos(string_lower(word), string_lower(name)) > 0) array_push(found, name);
    }
    if (array_length(found) == 1) return asset_get_index(found[0]);
    throw array_length(found) == 0 ? "nothing is called " + word : word + " could be " + string_join_ext(", ", found);
}

// Takes the game's own stairs, which build the floor, walk Link in and shut the door behind him.
function GoFloor(index) {
    if (index < 2 || index > 13) throw "stairs lead to floors 2 to 13. The route castle enters floor 1";
    with (oIntro) instance_destroy();
    global.Paused = false;
    global.Level.Index = index - 1;
    // Between some floors the stairs lead to a Save Tent first, unless Link is leaving one.
    global.SaveLevel = true;
    with (oLink) { DescendingLocation = 1; UpdateState(22); }
    return "took the stairs to floor " + string(index);
}
// Puts Link on the free floor nearest the middle of a room, the way walking in would leave him.
function GoRoom(name) {
    if (name == "boss" && global.Level.RoomIndex_Boss < 0) throw "floor " + string(global.Level.Index) + " has no boss";
    var index = name == "boss" ? global.Level.RoomIndex_Boss : (name == "start" ? global.Level.RoomIndex_Entrance : real(name));
    if (index < 0 || index >= global.Level.RoomCount) throw "this floor has rooms 0 to " + string(global.Level.RoomCount - 1);
    var target = global.Level.Rooms[index];
    var middle_x = target.x + target.width / 2;
    var middle_y = target.y + target.height / 2;
    // He goes first: leaving a room deactivates everything still inside it.
    with (oLink) { x = middle_x; y = middle_y; HitBox.x = x; HitBox.y = y; }
    if (global.CurrentRoomIndex != index) oCamera.SetToRoomIndex(index, true);
    target.Visited = true;
    Map_UpdateExploredRooms();
    var free = false;
    with (oLink) {
        for (var distance = 0; distance < 160 && !free; distance += 6) {
            for (var angle = 0; angle < 360 && !free; angle += 30) {
                x = middle_x + lengthdir_x(distance, angle);
                y = middle_y + lengthdir_y(distance, angle);
                FloorLevel = GetFloorLevelID(x, y);
                free = !place_meeting(x, y, oWall) && !OnWaterTile(global.TMID_Floor_Lower, x, y);
            }
        }
        HitBox.x = x;
        HitBox.y = y;
        FloorLevelStr = GetFloorLevelString(FloorLevel);
        layer = FloorLevel == 1 ? global.LayerID_Objs_Upper : global.LayerID_Objs_Lower;
        LampDim = FloorLevel;
        RoomIndex = index;
        FallSpawnX = x;
        FallSpawnY = y;
        FallSpawnFacing = Facing;
        FallSpawnFloorLevel = FloorLevel;
        UpdateState(1);
    }
    with (oCamera) Cam_UpdatePos();
    if (!free) throw "no free floor in room " + string(index);
    return "room " + string(index);
}
function Give(word, index, amount) {
    var objects = [];
    for (var i = 0; i < array_length(global.ItemData); i++) {
        var object = ObjIndexFromItemClass(i);
        if (object_exists(object)) array_push(objects, object);
    }
    var wanted = FindObject(asset_get_index("oItem_" + word) >= 0 ? "oItem_" + word : word, objects);
    var item = 0;
    while (ObjIndexFromItemClass(item) != wanted) item++;
    var held = global.Inventory_ItemData[item];
    // Hearts, magic, rupees and keys are counters. Everything else takes a slot.
    if (global.ItemData[item].Type == 0) {
        if (is_array(held.Amount)) held.Amount[index] += amount; else held.Amount += amount;
    } else if (!Inventory_Add(item, index, amount)) throw "no free slot for " + word;
    return "gave " + object_get_name(wanted);
}
function Spawn(word, offset_x, offset_y) {
    var objects = [];
    for (var i = 0; object_exists(i); i++) array_push(objects, i);
    var object = FindObject(word, objects);
    var made = instance_create_layer(oLink.x + offset_x, oLink.y + offset_y, "Objs_" + oLink.FloorLevelStr, object,
        {FloorLevel: oLink.FloorLevel, RoomIndex: oLink.RoomIndex, SectionID: 0, ItemHolding: -1, EnemyIndex: 0});
    return "spawned " + object_get_name(made.object_index);
}

function OptionsState(options) {
    return "options/" + options.tabs[options.tab] + (options.page == "list" ? "" : " " + options.page) + " row " + string(options.focus);
}
// One line that says what a picture of this frame would show.
function State() {
    if (room == Room_Menu && instance_exists(oMenu))
        return "menu " + (oMenu.NovaPage == "options" ? OptionsState(oMenu.NovaOptions) : oMenu.NovaPage + " row " + string(oMenu.NovaFocus));
    if (room != Room_Dungeon || !instance_exists(oLink)) return room_get_name(room);
    var text = "playing";
    if (instance_exists(oMenu_Game)) text = "pause " + (oMenu_Game.NovaOptionsOpen ? OptionsState(oMenu_Game.NovaOptions) : "row " + string(oMenu_Game.NovaPauseFocus));
    else if (instance_exists(oInventory)) text = "inventory " + oInventory.NovaTitles[min(oInventory.NovaPage, 6)] + " cell " + string(oInventory.NovaCell);
    else if (instance_exists(oMap)) text = "map";
    else if (instance_exists(oDialogueBox)) text = "dialogue";
    var items = global.Inventory_ItemData;
    var facings = ["?", "up", "down", "left", "right"];
    text += "; floor " + string(global.Level.Index) + " room " + string(global.CurrentRoomIndex) + " of " + string(global.Level.RoomCount)
        + (global.Level.RoomIndex_Boss < 0 ? "" : ", boss in " + string(global.Level.RoomIndex_Boss))
        + "; Link at " + string(round(oLink.x - global.CurrentRoomX)) + "," + string(round(oLink.y - global.CurrentRoomY))
        + " facing " + facings[clamp(oLink.Facing, 0, 4)] + " state " + string(oLink.State)
        + "; hearts " + string(items[17].Amount) + "/" + string(items[18].Amount) + " rupees " + string(items[40].Amount);
    var enemies = "";
    with (oEnemy) enemies += " " + string_replace(object_get_name(object_index), "oEnemy_", "") + "@" + string(round(x - global.CurrentRoomX)) + "," + string(round(y - global.CurrentRoomY));
    return text + (enemies == "" ? "" : "; enemies" + enemies);
}
