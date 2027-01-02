// Staging commands: they put the player anywhere in the game at once, for tests and pictures. tools/stage.py adds this object to a
// copy of game/, never to a release. nova-stage.txt in the folder of the saves holds one command a line, "STEP COMMAND ARGUMENTS".
// Each runs in the End Step of its step, where the game itself builds floors, and writes "[stage] STEP ANSWER" into the log.
// Begin Step counts the steps, because a step that changes rooms has no End Step. While our camera flies from the menu into the game that stands
// still, but the buttons and pictures of a test go on, so these steps count as well.
persistent = true;
Steps = -1;
Frame = -1;
Next = 0;
Commands = [];
Character = -1;  // whom a new adventure begins with, -1: none is about to begin
Player = 0;      // and at which place of the list of players
ToMenu = false;  // past the title, to the first page of the menu
Safe = false;    // nothing takes Link's hearts
Bare = false;    // no status display and no hints, see tools/stage.py
ThroughTogether = false;
Through = noone; // the door that he is about to go through,
Waits = 0;       // for so many steps
Enters = -1;     // the house into which a command has put him, until the game knows by which door he would have come
Been = [];       // how often he went to each room of the floor like that
Solid = noone;   // what the last command "block" has put there
Shown = undefined; // the drawing of its hero that the game holds still for a test (Act)
Traces = false; // says in every step where the picture shows him
Page = -1;       // a function that draws over every finished picture
Clock = undefined; // the time that a test has set
ClockFrom = 0;     // at this step
Hour = 12;         // what time it is in the adventure (NovaHours.gml), undefined: as long as it has been played
HourFrom = 0;      // at this step,
HourPace = 0;      // and so many hours go by in a second
global.NovaHourSet = Hour;
if (file_exists("nova-stage.txt")) {
    var file = file_text_open_read("nova-stage.txt");
    while (!file_text_eof(file)) {
        var words = string_split(string_trim(file_text_readln(file)), " ", true);
        if (array_length(words) > 1) array_push(Commands, words);
    }
    file_text_close(file);
}

function RunDue() {
    if (Character >= 0) Begin();
    if (ToMenu && room == Room_Title) {
        ToMenu = false;
        audio_stop_all();
        room_goto(Room_Menu);
    }
    if (instance_exists(oIntro) && instance_exists(oLink) && global.Level.Index > 0) instance_destroy(oIntro);
    if (Safe && instance_exists(oLink)) {
        var before = beyond_party_now();
        for (var who = 0; who >= 0; who = beyond_party_next(who)) {
            beyond_party_turn(who);
            global.Inventory.ItemData[ItemClass.Heart].Amount = global.Inventory.ItemData[ItemClass.HeartPiece].Amount;
        }
        beyond_party_turn(before);
    }
    while (Next < array_length(Commands) && real(Commands[Next][0]) <= Frame) {
        var words = Commands[Next++];
        var answer = "";
        try { answer = Run(words); }
        catch (error) { answer = "error: " + words[1] + ": " + (is_struct(error) ? error.message : string(error)); }
        show_debug_message("[" + (words[1] == "state" ? "state" : "stage") + "] " + string(Frame) + " " + answer);
    }
}
function Run(words) {
    switch (words[1]) {
        case "state": return State();
        case "hand": return NovaBot_Hand();
        case "seats": return Seats();
        case "looks": return GuestLooks();
        case "join": return JoinSpot();
        case "auto": return NovaBot_Add(words);
        case "rules": return NovaRules_Do(words);
        case "net": return NovaNet_Do(words);
        case "play": Character = Number(words, 2, 0); Player = Number(words, 3, 0); return "a new adventure";
        case "call": return Call(words);
        case "let": return Let(words);
        case "as": return NovaBot_As(real(words[2]), words, method(self, Run));
        case "most": return "so many can play: " + string(beyond_party_most(real(words[2])));
        case "fits": return "so many can play on this screen: " + string(beyond_party_fits(real(words[2])));
        case "set": return Set(words[2], words[3], words[4]);
        case "get": return Get(words[2], words[3]);
        case "chance": return "chance " + string(irandom(999999));
        case "menu": ToMenu = true; return "the menu";
        case "safe": Safe = Number(words, 2, 1); return Safe ? "Link keeps his hearts" : "Link can be hurt";
        case "page": return ShowPage(array_length(words) > 2 ? words[2] : "");
        case "touch": return TouchPlaces();
        case "day": return IsDay(real(words[2]), real(words[3]), Number(words, 4, 12), Number(words, 5, 0));
        case "hour": return IsHour(words);
        case "shower": global.NovaAdventure = array_length(words) > 2 ? -real(words[2]) : 0; return array_length(words) > 2 ? "a shower at " + words[2] : "no showers";
        case "bare": Bare = Number(words, 2, 1); return Bare ? "no status display" : "with status display";
        case "signs": return Signs();
        case "keys": return Keys();
        case "former": return Former(words);
        case "hold": return Hold(words[2]);
        case "dice": random_set_seed(real(words[2])); return "the dice begin anew";
    }
    if (!instance_exists(oLink)) throw "the adventure has not begun";
    if (words[1] == "free") {  // and a command: only while he can walk, for a game that plays itself
        var state = State();
        // Once a door has taken him, the room behind him goes to sleep a second later, with everybody who is in it then. So nothing may stand in his way
        var leaves = oCamera.RoomTransition != NONE || Through != noone;
        if (global.Paused || leaves || string_pos("playing", state) != 1 || (oLink.State != LinkState.Standing && oLink.State != LinkState.Walking))
            return "not now, " + string_copy(state, 1, string_pos(";", state) - 1) + ", state " + string(oLink.State) + (global.Paused ? ", paused" : "") + (leaves ? ", in a door" : "");
        array_delete(words, 1, 1);
    }
    switch (words[1]) {
        case "floor": return GoFloor(real(words[2]), true);
        case "save": return GoFloor(real(words[2]), false);
        case "room": return GoRoom(words[2]);
        case "place": return PlaceAt(real(words[2]), real(words[3]), Number(words, 4, -1));
        case "near": return Near(real(words[2]), real(words[3]), Number(words, 4, 24));
        case "beside": return Beside(words[2], Number(words, 3, 0), Number(words, 4, 24));
        case "leave": return Leave(Number(words, 2, 0), array_length(words) > 3 ? words[3] : "", Number(words, 4, -1));
        case "block": Block(real(words[2]), real(words[3])); return "something solid";
        case "find": return Find(words[2]);
        case "here": return Here();
        case "hints": return Hints();
        case "seen": return Seen();
        case "walls": return Walls();
        case "stuck": return IsFree() ? "stands free" : "stands in something solid";
        case "rooms": return Rooms(array_length(words) > 2 ? words[2] : "");
        case "face": return Face(words[2]);
        case "act": return Act(words);
        case "trace": Traces = Number(words, 2, 1); return Traces ? "tells where he is" : "tells no more";
        case "holes": case "waters": return Holes(words[1] == "waters");
        case "edge": return Edge(words[2] == "waters", Number(words, 3, 0), Number(words, 4, 40));
        case "lift": return HoldFind(words[2]);
        case "give": return Give(words[2], Number(words, 3, 0), Number(words, 4, 1));
        case "equip": return Equip(words[2], false);
        case "use": return Equip(words[2], true);
        case "spawn": return Spawn(words[2], Number(words, 3, 48), Number(words, 4, 0), array_length(words) > 6 ? words[5] : "", Worth(words, 6));
        case "clear": return Clear();
        case "doors": return array_length(words) > 2 ? SetDoors(real(words[2])) : ListDoors();
        case "dress": return Dress(words);
        case "tiles": return Tiles(real(words[2]), real(words[3]), real(words[4]), real(words[5]));
        case "keep": return Keep();
        case "things": return Things();
        case "quit": instance_create_layer(0, 0, "System", oQuit, { QuitTo: 1 }); return "back to the title";
    }
    throw "unknown command";
}
// The next floor looks as on this day of the year, and the title at once (NovaSeasons.gml). The hour is that of now, and goes on with the steps
function IsDay(month, day, hour, minute) {
    Clock = date_create_datetime(2027, month, day, 0, 0, 0) + (hour * 60 + minute) / 1440;
    ClockFrom = Frame;
    global.NovaClock = Clock;
    global.NovaSeasonDay = NovaSeasons_On(month, day);
    NovaSeasons_Apply();
    return "snow " + string(global.NovaSnow) + ", fireworks " + string(global.NovaFireworks) + ", parcels " + string(global.Xmas) + ", spring " + string(global.NovaSpring) + ", summer " +
        string(global.NovaSummer) + ", autumn " + string(global.NovaAutumn) + ", pumpkins " + string(global.NovaPumpkins) + ", " + date_time_string(Clock);
}
// In the village (engine/view/hours.h). Every scene is at noon as long as it does not say so
function IsHour(words) {
    var played = words[2] == "played";
    Hour = played ? undefined : real(words[2]) + Number(words, 3, 0) / 60;
    HourFrom = Frame;
    HourPace = played ? 0 : Number(words, 4, 0);
    global.NovaHourSet = Hour;
    return played ? "the hour of the adventure" : "hour " + string(Hour) + (HourPace == 0 ? "" : ", " + string(HourPace) + " in a second");
}
function Number(words, index, otherwise) {
    return array_length(words) > index ? real(words[index]) : otherwise;
}
// A number, or a word: the villagers have to be told their name.
function Worth(words, index) {
    if (array_length(words) <= index) return 0;
    return string_letters(words[index]) == "" ? real(words[index]) : words[index];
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

// Past the title and through the menu, as somebody would who only presses the button that confirms.
function Begin() {
    if (room == Room_Title) {
        audio_stop_all();
        room_goto(Room_Menu);
    } else if (room == Room_Menu && instance_exists(oMenu)) {
        var character = Character, player = Player;
        with (oMenu) {
            NovaSetup_Open(player);
            Draft.character = character;
            NovaSetup_Begin();
        }
        Character = -1;
    } else if (room == Room_Dungeon) Character = -1;
}
// Takes the game's own stairs, which build the floor, walk Link in and shut the door behind him. Before some floors they lead to a
// room to save in, unless Link comes from one.
function GoFloor(index, past_save) {
    if (index < 1 || index > 13) throw "stairs lead to floors 1 to 13";
    if (!past_save && !Dungeon_IsSaveLevel(index)) throw "there is no save room before floor " + string(index);
    // The rain ends with the first floor. Until then the status display asks for it.
    with (oIntro) { if (index > 1) instance_destroy(); else { alarm[1] = -1; alarm[2] = -1; } }
    with (oHUD) MainAlpha = 1; // it comes up with the end of the darkness on the first floor
    global.Paused = false;
    oLink.House_Inside = false;
    global.Level.Index = index - 1;
    global.SaveLevel = past_save;
    with (oLink) { DescendingLocation = 1; UpdateState(LinkState.Descending); }
    return "took the stairs to floor " + string(index);
}
// Puts Link on the free floor nearest the middle of a room, the way walking in would leave him.
function GoRoom(name) {
    if (name == "boss" && global.Level.RoomIndex_Boss < 0) throw "floor " + string(global.Level.Index) + " has no boss";
    var index = name == "boss" ? global.Level.RoomIndex_Boss : (name == "start" ? global.Level.RoomIndex_Entrance : (name == "exit" ? RoomOfExit() : real(name)));
    if (index < 0 || index >= global.Level.RoomCount) throw "this floor has rooms 0 to " + string(global.Level.RoomCount - 1);
    var target = global.Level.Rooms[index];
    var middle_x = target.x + target.width / 2;
    var middle_y = target.y + target.height / 2;
    var from = { x: oLink.x, y: oLink.y, room: global.CurrentRoomIndex };
    // He goes first: leaving a room deactivates everything still inside it.
    with (oLink) { x = middle_x; y = middle_y; HitBox.x = x; HitBox.y = y; }
    if (global.CurrentRoomIndex != index) oCamera.SetToRoomIndex(index, true);
    target.Visited = true;
    Map_UpdateExploredRooms();
    var free = StandNear(target, middle_x, middle_y, 0);
    if (!free) { // some floors have a room that was never built
        with (oLink) { x = from.x; y = from.y; FloorLevel = GetFloorLevelID(x, y); }
        if (from.room != index) oCamera.SetToRoomIndex(from.room, true);
    }
    Settle(free ? index : from.room);
    if (oLink.House_Inside && oLink.House_RoomIndex != global.CurrentRoomIndex) oLink.House_Inside = false;  // and not through the door of the house
    // The song changes at a door, and he came through none. Without this a film from the village has the drums of the cave before it
    Music_Play(global.Level.Rooms[global.CurrentRoomIndex].RoomSongIndex);
    if (free && IsHouse(index) && !oLink.House_Inside) {  // he may walk out of it by himself
        Enters = index;
        instance_activate_object(oHouseDoor);  // the doors of the village sleep while he is in here. A step later they are awake
    }
    if (!free) throw "no free floor in room " + string(index);
    return "room " + string(index);
}
// Puts him on the free floor of this room that is nearest to a place, but not nearer than this. False if there is none.
function StandNear(target, middle_x, middle_y, least) {
    with (oLink) {
        for (var distance = least; distance < least + 160; distance += 6) {
            for (var angle = 0; angle < 360; angle += 30) {
                x = middle_x + lengthdir_x(distance, angle);
                y = middle_y + lengthdir_y(distance, angle);
                FloorLevel = GetFloorLevelID(x, y);
                // Behind the walls there is nothing at all, and from there he would walk off the floor's grid. In their doors he would belong to no room
                var inside = point_in_rectangle(x, y, target.x + 24, target.y + 24, target.x + target.width - 24, target.y + target.height - 24);
                var floor_here = tilemap_get_at_pixel(global.TMID_Floor_Upper, x, y) > 0 || tilemap_get_at_pixel(global.TMID_Floor_Lower, x, y) > 0;
                if (inside && floor_here && !place_meeting(x, y, oWall) && !OnWaterTile(global.TMID_Floor_Lower, x, y)) return true;
            }
        }
    }
    return false;
}
// The game stands still until somebody outside has written this file, but no longer than three minutes. Programs that it has started go on meanwhile.
function Hold(name) {
    var last = date_current_datetime() + 3 / (24 * 60);
    while (!file_exists(name)) {
        if (date_current_datetime() > last) throw "nobody has written " + name;
    }
    return "goes on";
}
// Puts him beside a place in his room, so far from it that he hides nothing of what stands there.
function Near(px, py, least) {
    var before = { x: oLink.x, y: oLink.y, level: oLink.FloorLevel };
    var found = StandNear(global.CurrentRoom, global.CurrentRoomX + px, global.CurrentRoomY + py, least);
    if (!found) with (oLink) { x = before.x; y = before.y; FloorLevel = before.level; }
    Settle(global.CurrentRoomIndex);
    if (!found) throw "no free floor near " + string(px) + "," + string(py);
    return $"at {oLink.x - global.CurrentRoomX},{oLink.y - global.CurrentRoomY}";
}
// Puts him on a place in his room, in pixels from its corner. Without a level it is the one that the floor there has.
function PlaceAt(px, py, level) {
    with (oLink) {
        x = global.CurrentRoomX + px;
        y = global.CurrentRoomY + py;
        FloorLevel = level < 0 ? GetFloorLevelID(x, y) : level;
    }
    Settle(global.CurrentRoomIndex);
    return "at " + string(px) + "," + string(py);
}
// Puts him beside the nearest thing of this kind in his room, below it if nothing else is said.
function Beside(word, offset_x, offset_y) {
    var thing = instance_nearest(oLink.x, oLink.y, asset_get_index(word));
    if (thing == noone) throw "there is no " + word + " in this room";
    return word + ", " + PlaceAt(thing.x - global.CurrentRoomX + offset_x, thing.y - global.CurrentRoomY + offset_y, -1);
}
// Something solid of 16 pixels, so far from him to the right and below. The one before it goes, also if it sleeps in another room
function Block(right, below) {
    if (Solid != noone) instance_activate_object(Solid);
    if (instance_exists(Solid)) instance_destroy(Solid);
    Solid = WallObj_Create("Objs_" + GetFloorLevelString(oLink.FloorLevel), oLink.x + right, oLink.y + below, 2, 2);
}
// Whether this room is the inside of a house, which one only leaves by the door through which one has come
function IsHouse(index) {
    return TemplateCheck(index, RoomTemplateClass.Village, RoomTemplateClass_Village.House) || TemplateCheck(index, RoomTemplateClass.Mines, RoomTemplateClass_Mines.House);
}
// Sends him through a door of his room, as if he had walked there, into the room where he has been least. First he stands before it for some steps. "blocked":
// something solid stands in the middle of the doorway. With a position: through that door
function Leave(steps, how, position) {
    var found = noone, least = infinity, house = IsHouse(global.CurrentRoomIndex);
    with (oDoor) {
        if (RoomIndex != global.CurrentRoomIndex) continue;
        if (house) found = id;
        if (house || ConnectedRoomIndex < 0 || Status != DoorStatus.Open || (position >= 0 && Position != position)) continue;
        while (array_length(other.Been) <= ConnectedRoomIndex) array_push(other.Been, 0);
        if (other.Been[ConnectedRoomIndex] < least) { least = other.Been[ConnectedRoomIndex]; found = id; }
    }
    if (found == noone) throw "no open door leads out of this room";
    // The game lets nobody out of one who carries something. Put past that door he would stand in the doorway outside, where nobody else gets to
    if (house && instance_exists(oLink.ItemHolding)) throw "nobody gets out of a house with something in his hands";
    Through = found;
    ThroughTogether = how == "both";
    Waits = steps;
    if (how == "blocked" && !house) {  // He has to get out of it all the same
        StandAt(found, -16);
        Block(-8, -14);
    }
    StandAt(found, 24);
    if (house) {  // The doors of the village sleep while he is in here. A step later they are awake
        Waits = max(1, steps);
        instance_activate_object(oHouseDoor);
        return "out of the house";
    }
    Been[found.ConnectedRoomIndex]++;
    return "to room " + string(found.ConnectedRoomIndex) + (found.LinkedDoor != noone && found.LinkedDoor.Status == DoorStatus.Locked ? ", where it is locked" : "");
}
// So far before the place where the game begins to take him along.
function StandAt(door, away) {
    var here = global.CurrentRoom, deep = door.FloorLevel * 24;
    var px = door.x - here.x + 16, py = door.y - here.y + 22;  // the middle of him is six pixels above that place
    switch (door.Location) {
        case "Left": px = 39 - deep + away; break;
        case "Right": px = here.width - 39 + deep - away; break;
        case "Top": py = 51 - deep + away; break;
        case "Bottom": py = here.height - 29 + deep - away; break;
    }
    PlaceAt(px, py, door.FloorLevel);
}
function GoThrough() {
    if (Through == noone || Waits-- > 0) return;
    var door = Through;
    Through = noone;
    WalkThrough(door);
    var before = beyond_party_now();
    for (var who = beyond_party_next(0); ThroughTogether && who >= 0; who = beyond_party_next(who)) {
        beyond_party_turn(who);
        WalkThrough(door);
    }
    beyond_party_turn(before);
}
function WalkThrough(door) {
    var ways = ["Top", "Bottom", "Left", "Right"], directions = [UP, DOWN, LEFT, RIGHT];
    if (!instance_exists(door) || oCamera.RoomTransition != NONE) return;
    StandAt(door, 0);
    if (IsHouse(global.CurrentRoomIndex)) {
        if (ComeIn(global.CurrentRoomIndex)) with (oLink) {
            vy = 1;
            CheckRoomTransition();
        }
        return;
    }
    oLink.LastDoorID = door;
    for (var i = 0; i < 4; i++) {
        if (ways[i] != door.Location) continue;
        oLink.Facing = i + 1;
        oLink.AutoMoveSpeed = door.FloorLevel == UPPER ? (i == 0 ? 0.55 : 0.5) : (i == 0 ? 1.32 : 1.25);
        oCamera.Cam_InitTransitionRoom(directions[i]);
    }
    with (oLink) CheckRoomTransition();  // which opens the other side of a door that is closed there
}
// Whoever has been put into a house has not come through its door, so the game does not know where he belongs when he leaves it. On the map the next
// house is behind that door, and that is where he would get to, through the wall and off the floor. False if no door of the village leads in here
function ComeIn(index) {
    var outside = noone;
    with (oHouseDoor) if (House_RoomIndex == index) outside = id;
    if (outside != noone && !oLink.House_Inside) with (oLink) {
        House_Inside = true;
        House_DoorInst = outside;
        House_RoomIndex = index;
        House_OldRoomIndex = Dungeon_GetRoomIndex(outside.x, outside.y);
        House_X = outside.House_X;
        House_Y = outside.House_Y;
        House_OldX = outside.x + 8;
        House_OldY = outside.y + 4;
    }
    with (oHouseDoor) instance_deactivate_object(id);  // his room has none of them
    return outside != noone;
}
// The step after a command has put him into a house. Behind a door of the same song that is only quieter
function EnterHouse() {
    if (Enters < 0) return;
    var index = Enters, rooms = global.Level.Rooms;
    Enters = -1;
    if (index != global.CurrentRoomIndex || !ComeIn(index)) return;
    if (rooms[oLink.House_OldRoomIndex].RoomSongIndex == rooms[index].RoomSongIndex) Music_Fade(0.25, 1);
}
// Where these things stand, in pixels from the corner of the room.
function Find(word) {
    var object = asset_get_index(word);
    if (object < 0) throw "nothing is called " + word;
    var text = word;
    with (object) text += " " + string(round(x - global.CurrentRoomX)) + "," + string(round(y - global.CurrentRoomY));
    return text;
}
// Everything that is awake in his room, with its place.
function Here() {
    var room_here = global.Level.Rooms[global.CurrentRoomIndex];
    var text = "here:";
    with (all) {
        var px = round(x - room_here.x);
        var py = round(y - room_here.y);
        if (px >= 0 && py >= 0 && px < room_here.width && py < room_here.height) text += " " + object_get_name(object_index) + " " + string(px) + "," + string(py) + ";";
    }
    return text;
}
// Whether nothing holds him up where he stands, as the game asks it after a door. The list of the walls has open doors in it as well
function IsFree() {
    with (oLink) return NovaDoorway_IsFree(global.CurrentRoom);
}
// The box of Link around where he is, and those of all that one bumps into in his room, in pixels: left, top, width, height
function Walls() {
    var text = $"walls {oLink.bbox_left - oLink.x},{oLink.bbox_top - oLink.y},{oLink.bbox_right - oLink.bbox_left},{oLink.bbox_bottom - oLink.bbox_top}:";
    var room_here = global.Level.Rooms[global.CurrentRoomIndex];
    with (oWall) {
        var px = bbox_left - room_here.x, py = bbox_top - room_here.y;
        if (FloorLevel != oLink.FloorLevel || px >= room_here.width || py >= room_here.height || bbox_right < room_here.x || bbox_bottom < room_here.y) continue;
        text += $" {px},{py},{bbox_right - bbox_left},{bbox_bottom - bbox_top}";
    }
    return text;
}
// What the flat picture shows (tools/tell.py): where in his room it begins, the box of everything in it, in its own pixels, and the maps
// below it from the tile on in which it begins. The game draws most things itself, in the order of their depth, so they do not count as visible.
function Seen() {
    var left = round(camera_get_view_x(view_camera[1])), top = round(camera_get_view_y(view_camera[1]));
    var text = "seen from " + string(left - global.CurrentRoomX) + "," + string(top - global.CurrentRoomY) + ":";
    with (all) {
        if (image_alpha <= 0) continue;
        var x1 = bbox_left, y1 = bbox_top, x2 = bbox_right, y2 = bbox_bottom;
        if (sprite_index >= 0) {
            var middle_x = sprite_get_xoffset(sprite_index), middle_y = sprite_get_yoffset(sprite_index);
            x1 = x + (sprite_get_bbox_left(sprite_index) - middle_x) * image_xscale;
            y1 = y + (sprite_get_bbox_top(sprite_index) - middle_y) * image_yscale;
            x2 = x + (sprite_get_bbox_right(sprite_index) + 1 - middle_x) * image_xscale;
            y2 = y + (sprite_get_bbox_bottom(sprite_index) + 1 - middle_y) * image_yscale;
        }
        if (max(x1, x2) <= left || min(x1, x2) >= left + 256 || max(y1, y2) <= top || min(y1, y2) >= top + 224) continue;
        text += " " + object_get_name(object_index) + " " + string(round(min(x1, x2) - left)) + "," + string(round(min(y1, y2) - top))
            + "," + string(round(max(x1, x2) - left)) + "," + string(round(max(y1, y2) - top)) + ";";
    }
    return text + "\n" + Tiles(floor((left - global.CurrentRoomX) / 8), floor((top - global.CurrentRoomY) / 8), 33, 29);
}
// What the rooms of this floor are, or which of them hold a kind of thing. The second question wakes up these things in every room and
// needs to be asked twice: they are awake one step later. Only for looking around, never before a picture.
function Rooms(word) {
    var text = "rooms";
    if (word != "") {
        var object = asset_get_index(word);
        if (object < 0) throw "nothing is called " + word;
        instance_activate_object(object);
        with (object) text += " " + string(Dungeon_GetRoomIndex(x, y));
        return text + " have " + word;
    }
    var special = ["fairy", "shop", "gem pond", "treasure", "large treasure", "rupees", "gems", "kinstone"];
    var other = ["boss", "start", "unique", "save"];
    for (var i = 0; i < global.Level.RoomCount; i++) {
        var place = global.Level.Rooms[i];
        var name = "";
        if (place.TemplateClass == RoomTemplateClass.Special) name = " " + special[place.TemplateSubClass];
        if (place.TemplateClass == RoomTemplateClass.Other) name = " " + other[place.TemplateSubClass] + " " + string(place.TemplateName);
        if (place.Lighting) name += " dark";
        for (var door = 0; door < array_length(place.Doors); door++) {
            var way = place.Doors[door].Status == DoorStatus.Exit ? "exit" : (place.Doors[door].Status == DoorStatus.Locked ? "locked"
                : (place.Doors[door].Status == DoorStatus.Closed ? "closed" : (place.Doors[door].Status == DoorStatus.Secret_Closed ? "hidden" : "")));
            if (way != "") name += " " + way + " " + string_lower(string(place.Doors[door].Location));
        }
        if (name != "") text += ", " + string(i) + name;
    }
    return text;
}
// The room with the stairs to the next floor.
function RoomOfExit() {
    for (var i = 0; i < global.Level.RoomCount; i++)
        for (var door = 0; door < array_length(global.Level.Rooms[i].Doors); door++)
            if (global.Level.Rooms[i].Doors[door].Status == DoorStatus.Exit) return i;
    throw "this floor has no stairs down";
}
function Settle(index) {
    with (oLink) {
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
        UpdateState(LinkState.Standing);
    }
    with (oCamera) Cam_UpdatePos();
}
function Face(way) {
    var ways = ["up", "down", "left", "right"];
    for (var i = 0; i < 4; i++) {
        if (ways[i] != way) continue;
        oLink.Facing = i + 1;
        with (oLink) UpdateState(LinkState.Standing);
        return "looks " + way;
    }
    throw "ways are up, down, left and right";
}
// Holds one of the game's drawings of its hero still, so that two heroes can be compared in it: "act Sword left 5", and "act" alone lets him move again.
function Act(words) {
    if (array_length(words) < 3) {
        Shown = undefined;
        with (oLink) UpdateState(LinkState.Standing);
        return "he moves again";
    }
    var ways = ["Up", "Down", "Left", "Right"], way = array_length(words) > 3 ? words[3] : "Down", name = "LinkSpr_" + words[2];
    if (variable_global_exists(name + "_" + way)) name += "_" + way;
    if (!variable_global_exists(name)) throw "the game has no drawing " + name;
    Shown = {sprite: variable_instance_get(global, name), picture: Number(words, 4, 0), facing: array_get_index(ways, way) + 1};
    return "shows " + name + ", " + string(sprite_get_number(Shown.sprite)) + " pictures";
}
// Where one falls, or wades: the first such place in each room, and how many there are.
function Holes(wet) {
    var told = "";
    for (var i = 0; i < array_length(global.Level.Rooms); i++) {
        var place = global.Level.Rooms[i], count = 0, first = "";
        if (!is_struct(place)) continue;
        for (var py = place.y + 60; py < place.y + place.height - 40; py += 8) {
            for (var px = place.x + 48; px < place.x + place.width - 48; px += 8) {
                var upper = tilemap_get_at_pixel(global.TMID_Floor_Upper, px, py), lower = tilemap_get_at_pixel(global.TMID_Floor_Lower, px, py);
                if (wet ? !OnWaterTile(global.TMID_Water_Lower, px, py) && !OnWaterTile(global.TMID_Water_Upper, px, py) : upper != 0 || lower != 0) continue;
                if (count++ == 0) first = string(px) + " " + string(py);
            }
        }
        if (count > 0) told += " | room " + string(i) + ": " + string(count) + ", " + first;
    }
    return (wet ? "water" : "holes") + told;
}
function IsHole(px, py, wet) {
    if (wet) return OnWaterTile(global.TMID_Water_Lower, px, py) || OnWaterTile(global.TMID_Water_Upper, px, py);
    return tilemap_get_at_pixel(global.TMID_Floor_Upper, px, py) == 0 && tilemap_get_at_pixel(global.TMID_Floor_Lower, px, py) == 0;
}
// Puts him so far from the nth place of his room where one falls, or wades, that he walks for a moment, and lets him look there.
function Edge(wet, nth, far) {
    var place = global.Level.Rooms[global.CurrentRoomIndex], ways = ["right", "left", "down", "up"], across = [1, -1, 0, 0], down = [0, 0, 1, -1];
    for (var py = place.y + 60; py < place.y + place.height - 40; py += 8) {
        for (var px = place.x + 48; px < place.x + place.width - 48; px += 8) {
            if (!IsHole(px, py, wet)) continue;
            for (var way = 0; way < 4; way++) {
                var ax = across[way], ay = down[way], free = IsHole(px + ax * 12, py + ay * 12, wet) && !IsHole(px - ax * 8, py - ay * 8, wet);
                for (var i = far; free && i >= 12; i -= 6) {
                    if (IsHole(px - ax * i, py - ay * i, false) || IsHole(px - ax * i, py - ay * i, true)) { free = false; break; }
                    PlaceAt(px - ax * i - place.x, py - ay * i - place.y, -1);
                    free = IsFree();
                }
                if (!free || nth-- > 0) continue;
                PlaceAt(px - ax * far - place.x, py - ay * far - place.y, -1);
                return Face(ways[way]) + $" from {px - ax * far - place.x} {py - ay * far - place.y}, {far} pixels before it";
            }
        }
    }
    throw wet ? "no water here to walk into" : "no hole here to fall into";
}
// What he has just bought or been given
function HoldFind(word) {
    var said = Spawn(word, 0, -32, "", 0), objects = [], held = noone;
    for (var i = 0; object_exists(i); i++) array_push(objects, i);
    with (FindObject(word, objects)) held = id;
    if (held == noone) throw said;
    HoldUpItem(held);
    return "holds up " + object_get_name(held.object_index);
}
// "[at] step x y size": his place in the flat picture of 256 x 224, and how large one of its pixels is there
function Trace() {
    if (!Traces || !instance_exists(oLink)) return;
    var at = NovaHD_On() ? NovaHD_Point(oLink.x, oLink.y) : [oLink.x - oCamera.X, oLink.y - oCamera.Y, 1];
    show_debug_message($"[at] {Frame} {at[0]} {at[1]} {at[2]}");
}
function ShowAct() {
    if (Shown == undefined || !instance_exists(oLink)) return;
    oLink.Facing = Shown.facing;
    oLink.sprite_index = Shown.sprite;
    oLink.image_index = Shown.picture;
}
function Give(word, index, amount) {
    var objects = [];
    for (var i = 0; i < array_length(global.ItemData); i++) {
        var object = ObjIndexFromItemClass(i);
        if (object >= 0 && object_exists(object)) array_push(objects, object);
    }
    var wanted = FindObject(asset_get_index("oItem_" + word) >= 0 ? "oItem_" + word : word, objects);
    var item = 0;
    while (ObjIndexFromItemClass(item) != wanted) item++;
    // Hearts, magic, rupees, keys and what lies in its own bag are counted. Everything else takes a slot.
    if (global.ItemData[item].Type == ItemType.Pickup) {
        var held = global.Inventory.ItemData[item];
        if (is_array(held.Amount)) held.Amount[index] += amount; else held.Amount += amount;
    } else if (!Inventory_Add(item, index, amount)) throw "no free slot for " + word;
    return "gave " + object_get_name(wanted);
}
// Takes something from the bags into the hand, or uses it at once as the inventory would.
function Equip(word, at_once) {
    var object = asset_get_index("oItem_" + word);
    for (var bag = 0; bag < Inventory_Bags; bag++) {
        var slots = global.Inventory.Bags[bag].Slots;
        for (var slot = 0; slot < array_length(slots); slot++) {
            if (slots[slot].ItemClass < 0 || ObjIndexFromItemClass(slots[slot].ItemClass) != object) continue;
            if (at_once) Inventory_UseItem([bag, slot], false); else global.Inventory.SlotEquiped = [bag, slot];
            return (at_once ? "used " : "holds ") + word;
        }
    }
    throw "he has no " + word;
}
function Spawn(word, offset_x, offset_y, name, value) {
    if (Dungeon_GetRoomIndex(oLink.x + offset_x, oLink.y + offset_y) < 0) return "not now, no room is there";
    var objects = [];
    for (var i = 0; object_exists(i); i++) array_push(objects, i);
    var object = FindObject(word, objects);
    var about = {FloorLevel: oLink.FloorLevel, RoomIndex: oLink.RoomIndex, SectionID: 0, ItemHolding: -1, EnemyIndex: 0, HeadIndex: 0, From: ItemFrom.Enemy};
    if (name != "") variable_struct_set(about, name, value);
    // Not everybody can be made everywhere. Whoever stops in the middle of it goes again, with all that he has made himself by then, or he would fail in every step from now on
    var newest = 0, made = noone;
    with (all) newest = max(newest, real(id));
    try { made = instance_create_layer(oLink.x + offset_x, oLink.y + offset_y, "Objs_" + oLink.FloorLevelStr, object, about); }
    catch (error) {
        with (all) if (real(id) > newest) instance_destroy(id, false);
        throw error;
    }
    return "spawned " + object_get_name(made.object_index);
}
// Nobody disturbs a picture any more.
function Clear() {
    var count = instance_number(oEnemy);
    with (oEnemy) instance_destroy(id, false);
    with (oSoldierWeapon) instance_destroy(id, false); // it asks its soldier what it may do
    return string(count) + " enemies are gone";
}
// Every door of his room gets this status (see DoorStatus). Curtains hang over those of the upper level.
function SetDoors(status) {
    var count = 0;
    if (status == DoorStatus.Curtain && global.Level.Index != DungeonLevel.Sewers && global.Level.Index != DungeonLevel.Ruins) throw "no curtains on this floor";
    with (oDoor) {
        if (Dungeon_GetRoomIndex(x, y) != global.CurrentRoomIndex) continue;
        if (status == DoorStatus.Curtain) {
            if (FloorLevel == LOWER) continue;
            if (CurtainInst == noone) {
                instance_create_layer(x - (Location == "Right" ? 8 : 0), y - (Location == "Bottom" ? 8 : 0), "ObjsDoors_Upper", oCurtain, {Location: Location, DoorInst: id});
            }
        } else if (CurtainInst != noone) {
            with (CurtainInst) instance_destroy();
            CurtainInst = noone;
        }
        Status = status;
        UpdateStatus = true;
        count++;
    }
    return string(count) + " doors have status " + string(status);
}
function ListDoors() {
    var list = [];
    with (oDoor) {
        if (RoomIndex == global.CurrentRoomIndex) {
            array_push(list, $"{Location}{FloorLevel == UPPER ? "" : " below"} status {Status} light {LightingFrame} at {x - global.Level.Rooms[RoomIndex].x},{y - global.Level.Rooms[RoomIndex].y} to {ConnectedRoomIndex}");
        }
    }
    return string_join_ext("; ", list);
}
// What the maps have in a piece of his room, counted in tiles from its corner: column and row in the sheet, with the bits of a turned one.
function Tiles(left, top, columns, rows) {
    var names = ["Ceiling", "Highest", "Higher", "Decor_Upper", "Walls_Upper", "StairMonumentsDecor", "StairMonuments", "Water_Upper", "Floor_Upper",
        "Decor_Lower", "Walls_Lower", "Water_Lower", "Floor_Lower", "Pit", "Lava"];
    var text = "tiles";
    for (var i = 0; i < array_length(names); i++) {
        var map = layer_tilemap_get_id(layer_get_id("Tiles_" + names[i])), lines = "", any = false;
        if (map == -1) continue;
        for (var row = top; row < top + rows; row++) {
            lines += "\n   ";
            for (var column = left; column < left + columns; column++) {
                var tile = tilemap_get_at_pixel(map, global.CurrentRoomX + column * 8 + 4, global.CurrentRoomY + row * 8 + 4);
                var number = tile & 0x7ffff, turned = (tile & (1 << 28) ? "m" : "") + (tile & (1 << 29) ? "f" : "") + (tile & (1 << 30) ? "r" : "");
                any = any || number > 0;
                lines += number > 0 ? " " + string(number mod 156) + "," + string(number div 156) + turned : " .";
            }
        }
        if (any) text += "\n " + names[i] + lines;
    }
    return text;
}
// All that the HD-2D view reads of his room, for the tests of all rooms (engine/tests/view_rooms.cpp, view_feet.cpp): its maps as runs of tiles, its
// doors, lights, curtains and stairs, and all that is in his way, counted in pixels from its corner.
function Keep() {
    var index = global.CurrentRoomIndex, place = global.Level.Rooms[index];
    var maps = [global.TMID_Floor_Lower, global.TMID_Walls_Lower, global.TMID_Decor_Lower, global.TMID_Floor_Upper, global.TMID_StairMonuments,
        global.TMID_StairMonumentsDecor, global.TMID_Walls_Upper, global.TMID_Decor_Upper, global.TMID_Tiles_Higher, global.TMID_Tiles_Highest,
        global.TMID_Tiles_Ceiling, global.TMID_Water_Lower, global.TMID_Water_Upper, global.TMID_Lava];
    var text = $"kept {global.Level.Index} {index} {place.TileW} {place.TileH} {place.TemplateClass} {place.TemplateSubClass}";
    for (var i = 0; i < array_length(maps); i++) {
        var last = -1, count = 0;
        text += "\nmap";
        for (var at = 0; at < place.TileW * place.TileH; at++) {
            var tile = tilemap_get(maps[i], place.TileX + at mod place.TileW, place.TileY + at div place.TileW);
            if (tile != last) {
                if (count) text += $" {last}*{count}";
                last = tile;
                count = 0;
            }
            count++;
        }
        text += $" {last}*{count}";
    }
    if (place.Lighting) text += "\ndark";
    var left = place.x, top = place.y;
    with (oDoor) {
        if (RoomIndex == index) text += $"\ndoor {x - left} {y - top} {PassageArea[0] - x} {PassageArea[1] - y} {PassageArea[2] - x} {FloorLevel} {Status}";
    }
    with (oWallLight) {
        if (RoomIndex == index) text += $"\nlight {x - left} {y - top} {Location}";
    }
    with (oCurtain) {
        if (x >= left && y >= top && x < left + place.width && y < top + place.height) text += $"\ncurtain {x - left} {y - top} {Location}";
    }
    var stairs = variable_struct_exists(place.Template, "Stairs") ? place.Template.Stairs : [];
    for (var i = 0; i < array_length(stairs); i++) {
        var stair = stairs[i];
        text += $"\nstair {stair.x} {stair.y} {stair.height} {stair.gid}";
    }
    with (oWall) {
        if (!BlockLink || bbox_right <= left || bbox_bottom <= top || bbox_left >= left + place.width || bbox_top >= top + place.height) continue;
        text += $"\nsolid {bbox_left - left} {bbox_top - top} {bbox_right - left} {bbox_bottom - top} {FloorLevel} {GID} {other.NameOver(id)}";
    }
    return text;
}
// All that is in his room, for the list of all bodies (tools/bodies.py): the object and those that it descends from, its sprite, how large that is, which
// picture of it, the place from the corner of the room, and which one it is of those that look the same to the game. What hides is not told of, like the sign
// that makes a grave readable.
function Things() {
    var here = global.CurrentRoom, text = $"things {global.Level.Index} {global.CurrentRoomIndex}";
    with (all) {
        if (sprite_index < 0 || x < here.x || y < here.y || x >= here.x + here.width || y >= here.y + here.height) continue;
        if (variable_instance_exists(id, "Hidden") && Hidden) continue;
        var kinds = object_get_name(object_index);
        for (var above = object_get_parent(object_index); above >= 0; above = object_get_parent(above)) kinds += "," + object_get_name(above);
        text += $"\nthing {kinds} {sprite_get_name(sprite_index)} {sprite_get_width(sprite_index)} {sprite_get_height(sprite_index)} {floor(image_index)} {round(x - here.x)} {round(y - here.y)}"
            + (variable_instance_exists(id, "Index") ? $" {Index}" : "");
    }
    return text;
}
// What stands where something is in the way: the thing that has most of its place, or "none".
function NameOver(solid) {
    var name = "none", most = 0;
    with (all) {
        if (object_index == oWall || object_index == oLink || sprite_index < 0) continue;
        var wide = min(bbox_right, solid.bbox_right) - max(bbox_left, solid.bbox_left), high = min(bbox_bottom, solid.bbox_bottom) - max(bbox_top, solid.bbox_top);
        if (wide <= 0 || high <= 0 || wide * high <= most) continue;
        most = wide * high;
        name = object_get_name(object_index);
    }
    return name;
}
// Hangs these things on every wall of his room as often as they fit, in turn: a, b (the two murals), large, column, light, off, curtain.
function Dress(words) {
    var place = global.Level.Rooms[global.CurrentRoomIndex];
    var walls = place.Template.WallsUpper;
    var count = 0;
    for (var i = 0; i < array_length(walls); i++) {
        var gid = walls[i].gid;
        var top = gid == TemplateObjGID.WallSideT, bottom = gid == TemplateObjGID.WallSideB, left = gid == TemplateObjGID.WallSideL;
        if (!top && !bottom && !left && gid != TemplateObjGID.WallSideR) continue;
        var wall = {gid: gid, x: place.x + walls[i].x, y: place.y + walls[i].y};
        var tiles = (top || bottom ? walls[i].width : walls[i].height) / 8;
        var next = 2;
        for (var at = 1; at + 4 < tiles; at++) {
            var word = words[next];
            var long = word == "large" ? 8 : (word == "column" ? 2 : 4);
            var px = wall.x + (top || bottom ? at * 8 : 0), py = wall.y + (top || bottom ? 0 : at * 8);
            var x2 = px + (top || bottom ? long * 8 : 24) - 1, y2 = py + (top || bottom ? 24 : long * 8) - 1;
            if (at + long >= tiles || (word == "large" && !top) || collision_rectangle(px - 8, py - 8, x2 + 8, y2 + 8, oDoor, false, true) != noone) continue;
            var side = top ? "Top" : (bottom ? "Bottom" : (left ? "Left" : "Right"));
            var lx = px + (left ? 8 : 0), ly = py + (top ? 8 : 0);
            var where = top ? TOP : (bottom ? BOTTOM : (left ? LEFT : RIGHT));
            switch (word) {
                case "a": Decor_Draw(global.CurrentRoomIndex, DecorType.Mural, wall, at, 0); break;
                case "b": Decor_Draw(global.CurrentRoomIndex, DecorType.Mural, wall, at, 1); break;
                case "large": Decor_Draw(global.CurrentRoomIndex, DecorType.LargeMural, wall, at, count mod 2); break;
                case "column": Decor_Draw(global.CurrentRoomIndex, DecorType.Column, wall, at, 0); break;
                case "light": case "off":
                    instance_create_layer(lx, ly, "ObjsDoors_Upper", oWallLight, {RoomIndex: global.CurrentRoomIndex, Location: where, Status: word == "light"});
                    break;
                case "curtain":
                    instance_create_layer(px - (gid == TemplateObjGID.WallSideR ? 8 : 0), py - (bottom ? 8 : 0), "ObjsDoors_Upper", oCurtain, {Location: side, DoorInst: noone});
                    break;
                default: throw "nothing to hang is called " + word;
            }
            count++;
            at += long;
            next = next + 1 < array_length(words) ? next + 1 : 2;
        }
    }
    return "hung up " + string(count);
}
// A function of the game with numbers and texts: "call MsgBox Hello_there 3". An underscore stands for a space.
function Call(words) {
    var script = asset_get_index(words[2]);
    if (script < 0) throw "no function of the game is called " + words[2] + ". One of GameMaker has to be called by a script";
    var v = [];
    for (var i = 3; i < array_length(words); i++) array_push(v, Value(words[i]));
    switch (array_length(v)) {
        case 0: script_execute(script); break;
        case 1: script_execute(script, v[0]); break;
        case 2: script_execute(script, v[0], v[1]); break;
        case 3: script_execute(script, v[0], v[1], v[2]); break;
        case 4: script_execute(script, v[0], v[1], v[2], v[3]); break;
        default: throw "at most four values";
    }
    return "called " + words[2];
}
// "let oEnemy Enemy_UpdateState 15": all of this kind call a function, with four values at most.
function Let(words) {
    var object = asset_get_index(words[2]);
    var script = asset_get_index(words[3]);
    if (object < 0 || script < 0) throw "nothing is called " + words[object < 0 ? 2 : 3];
    var v = [undefined, undefined, undefined, undefined];
    for (var i = 4; i < array_length(words); i++) v[i - 4] = Value(words[i]);
    var count = 0;
    with (object) {
        script_execute(script, v[0], v[1], v[2], v[3]);
        count++;
    }
    return string(count) + " called " + words[3];
}
// "page NovaUI_Sample" shows what this function draws, "page" ends it.
function ShowPage(name) {
    Page = name == "" ? -1 : asset_get_index(name);
    if (name != "" && Page < 0) throw "no function is called " + name;
    return name == "" ? "no page" : "shows " + name;
}
// Changes a value of the game: "set global Paused 0", "set oLink Facing 2", or deeper "set global Users.1.Name The_fox". Of several of a kind
// it is the first one, or the one that is asked for: "set oBoss_Lanmola:ID=2 vx 0".
function Set(owner, path, text) {
    var value = Value(text);
    var names = string_split(path, ".");
    var last = array_pop(names);
    if (owner != "global") {
        var asked = string_split(owner, ":");
        var object = asset_get_index(asked[0]);
        if (object < 0 || !instance_exists(object)) throw "there is no " + owner;
        owner = instance_find(object, 0);
        if (array_length(asked) > 1) {
            var mark = string_split(asked[1], "="), wanted = Value(mark[1]), found = noone;
            with (object) if (found == noone && variable_instance_get(id, mark[0]) == wanted) found = id;
            if (found == noone) throw "none of them has " + asked[1];
            owner = found;
        }
    }
    if (array_length(names) == 0) {
        if (owner == "global") variable_global_set(last, value); else variable_instance_set(owner, last, value);
        return path + " is " + string(value);
    }
    if (owner != "global" && names[0] == "alarm") {
        owner.alarm[real(last)] = value;
        return path + " is " + string(value);
    }
    var place = owner == "global" ? variable_instance_get(global, names[0]) : variable_instance_get(owner, names[0]);
    for (var i = 1; i < array_length(names); i++) place = is_array(place) ? place[real(names[i])] : variable_struct_get(place, names[i]);
    if (is_array(place)) place[@ real(last)] = value; else variable_struct_set(place, last, value);
    return path + " is " + string(value);
}
// "get oEnemy Energy": this value of all of this kind, or "get global Paused".
function Get(owner, name) {
    if (owner == "global") return owner + " " + name + " " + string(variable_instance_get(global, name));
    var told = "";
    with (asset_get_index(owner)) told += " " + string(variable_instance_get(id, name));
    return owner + " " + name + told;
}
// A number, or a text in which an underscore stands for a space and | for a new line
function Value(word) {
    var digits = string_digits(word);
    return digits != "" && digits == string_replace(string_replace(word, "-", ""), ".", "") ? real(word) : string_replace_all(string_replace_all(word, "_", " "), "|", "\n");
}

// The middle of every button of the touch screen that is there, in pixels of the game's part of the window, how wide it is, and whether the last picture had no use for it
function TouchPlaces() {
    if (!NovaTouch_There()) return "no touch screen";
    var names = ["A", "B", "X", "Y", "L", "R", "SELECT", "START", "STATUS", "pad"], part = NovaTouch_Part();
    for (var i = 0; i < array_length(names); i++) {
        var place = NovaTouch_Place(i);
        if (place != undefined) names[i] += " " + string(place[0] + place[2] / 2 - part[0]) + " " + string(place[1] + place[3] / 2 - part[1]) + " " + string(place[2]) + (NovaTouch_IsAway(i) ? " away" : "");
    }
    // Where a page of 400 units lies in it and how many pixels one of them has, so that a finger can be put on what is drawn there
    NovaUI_BeginPage(part[0], part[1], part[2], part[3]);
    NovaMenu_Fit();
    var ui = global.NovaUI;
    array_push(names, "page " + string_format(ui.x - part[0], 1, 3) + " " + string_format(ui.y - part[1], 1, 3) + " " + string_format(ui.pixels, 1, 5));
    NovaUI_End();
    return string_join_ext(", ", names);
}

// One line that says what a picture of this step would show.
function State() {
    if (NovaBench_Runs()) return "benchmark " + string(global.NovaBench.place) + " part " + string(global.NovaBench.part) + " step " + string(global.NovaBench.time);
    if (room == Room_Menu && instance_exists(oMenu)) return MenuState();
    if (room == Room_Title && instance_exists(oTitle)) return room_get_name(room) + (oTitle.Time >= NovaTitle_Stands ? " standing" : " opening");
    if (room != Room_Dungeon || !instance_exists(oLink)) return room_get_name(room);
    var text = "playing";
    if (instance_exists(oMenu_Game)) text = PauseState();
    else if (instance_exists(oInventory)) text = BagState() + (instance_exists(oDialogueBox) ? " below a dialogue" : "");
    else if (instance_exists(oSave)) text = "saved row " + string(oSave.SelectorPos) + (oSave.Trouble == "" ? "" : " " + beyond_in_english(oSave.Trouble));
    else if (instance_exists(oMap)) text = "map";
    else if (instance_exists(oDialogueBox)) text = "dialogue" + (oDialogueBox.Status == DialogueBoxStatus.Input ? " asks " + string(oDialogueBox.InputChoice) + " below " + string(MessageLines()) : "") + MessageButtons();
    else if (instance_exists(oLinkDeath) && oLinkDeath.ShowMenu) text = "over row " + string(oLinkDeath.Selector_Index) + " told " + beyond_in_english(oLinkDeath.Told);
    else if (instance_exists(oChessBoard)) text = ChessState();
    var items = global.Inventory.ItemData;
    var facings = ["?", "up", "down", "left", "right"];
    text += "; floor " + string(global.Level.Index) + " room " + string(global.CurrentRoomIndex) + " of " + string(global.Level.RoomCount)
        + (global.Level.RoomIndex_Boss < 0 ? "" : ", boss in " + string(global.Level.RoomIndex_Boss))
        + "; Link at " + string(round(oLink.x - global.CurrentRoomX)) + "," + string(round(oLink.y - global.CurrentRoomY))
        + " level " + string(oLink.FloorLevel) + " facing " + facings[clamp(oLink.Facing, 0, 4)] + " state " + string(oLink.State)
        + "; view at " + string(round(camera_get_view_x(view_camera[1]) - global.CurrentRoomX)) + "," + string(round(camera_get_view_y(view_camera[1]) - global.CurrentRoomY))
        + "; hearts " + string(items[ItemClass.Heart].Amount) + "/" + string(items[ItemClass.HeartPiece].Amount) + " rupees " + string(items[ItemClass.Rupee].Amount)
        + (NovaSave_Missing() ? " unsaved" : " all saved");
    var enemies = "";
    with (oEnemy) enemies += " " + string_replace(object_get_name(object_index), "oEnemy_", "") + "@" + string(round(x - global.CurrentRoomX)) + "," + string(round(y - global.CurrentRoomY));
    return text + (enemies == "" ? "" : "; enemies" + enemies);
}
// Those that a player can see: "hints status item lift;". On a phone there is a button in place of the first one, and where the panels stand beside or below the
// picture nothing names it, so that is said, too. Of the flat picture it is only the last one
function Hints() {
    var known = oRender.Known, seen = [], context = oRender.NovaContext;
    with (oDialogueBox) if (NovaAnswer_Counts()) {
        var asked = NovaAnswer_Hints();
        for (var i = 0; i < array_length(asked); i++) array_push(seen, string_lower(beyond_in_english(asked[i].label)) + " " + (NovaGlyph(asked[i].binding) < 0 ? beyond_in_english(NovaKeyLabel(asked[i].binding)) : "picture " + string(NovaGlyph(asked[i].binding))));
    }
    if (known.corner > 0 && known.side_motion.part > 0) array_push(seen, known.side == 0 ? "status" : "status left");
    if (known.item_button > 0 && Inventory_ItemIsEquiped) array_push(seen, "item");
    if (oRender.PromptBox != undefined || (!NovaHD_On() && context.alpha > 0 && !NovaContextBlocked())) array_push(seen, string_lower(beyond_in_english(context.label)));
    return "hints " + (array_length(seen) == 0 ? "none" : string_join_ext(" ", seen)) + ";" + (NovaHUDLayout(display_get_gui_width(), display_get_gui_height()).docked ? " the panels stand there" : "");
}
// What signs name now: for the sword, the action, the thing in the hand and Status, and in menus for Confirm and Back: "signs J K L TAB, ENTER ESC;"
function Signs() {
    var names = [];
    for (var i = 0; i < 6; i++) array_push(names, beyond_in_english(NovaUI_GlyphKey(i == 4 ? NovaConfirmBinding() : NovaBinding(["sword", "action", "item", "hud", "", NovaVerb_Back][i]))));
    return "signs " + string_join_ext(" ", names, 0, 4) + ", " + string_join_ext(" ", names, 4) + ";";
}
// Both keys of every action: "keys up W UP, down S DOWN, …;"
function Keys() {
    var items = NovaRemap_Items(Input_Index.Keyboard), text = "keys";
    for (var i = 0; i < array_length(items); i++) {
        if (!NovaRemap_HasKeys(items[i]) && items[i].kind != "fixed") continue;
        text += " " + string_replace_all(items[i].verb, "_", " ");
        for (var j = 0; j < 2; j++) {
            var binding = input_binding_get(items[i].verb, 0, j, "keyboard");
            text += " " + (binding.__type == undefined ? "none" : beyond_in_english(NovaKeyLabel(binding)));
        }
        text += ",";
    }
    return text;
}
// Whoever plays now has the keys of 3.0.0-beta.2, but these are changed: former sword 88 up 87
function Former(words) {
    var profile = {}, first = ["up", 38, "down", 40, "left", 37, "right", 39, "sword", 17, "action", 18, "item", 90, "map", 77, "strafe", 16, "inventory", 13, "menu_access", 27, "hud", 112,
        "nova_bag_previous", 33, "nova_bag_next", 34, NovaVerb_Confirm, 17, NovaVerb_Back, 18];
    for (var i = 0; i < array_length(first); i += 2) profile[$ first[i]] = [{__type: "key", __value: first[i + 1]}, {}];
    profile.menu_input = [{__type: "key", __value: 13}, {__type: "key", __value: 17}];
    for (var i = 2; i < array_length(words); i += 2) profile[$ words[i]][0].__value = real(words[i + 1]);
    NovaProfile_Update(profile, "keyboard");
    if (!input_profile_verify(profile, "keyboard")) throw "the library refuses them";
    input_profile_import(profile, "keyboard");
    NovaPage_Forget();
    return Keys();
}
// With all that one can do with the chosen thing
function BagState() {
    var offers = "";
    with (oInventory) {
        var actions = NovaInventory_Actions();
        for (var i = 0; i < MenuItems; i++) if (actions[i]) offers += " " + ["equip", "use", "drop", "info"][i];
    }
    return "inventory page " + string(oInventory.Page) + " cell " + string(oInventory.Cell) + (oInventory.DB_Started ? " info" : "") + (oInventory.MenuEnable ? " action " + string(oInventory.MenuSelectionIndex) : "")
        + " in hand " + string(global.Inventory.SlotEquiped[1]) + " offers" + offers;
}
// The buttons in the words of an open message, as one sees them: a key's name, or the number of a picture
// So many lines stand on the page of the message that one sees
function MessageLines() {
    var lines = oDialogueBox.DialogueArray, first = -oDialogueBox.SurfaceY div 16, count = 0;
    for (var i = first; i < min(first + 3, array_length(lines)); i++) if (lines[i] != "") count++;
    return count;
}
function MessageButtons() {
    var rows = NovaHD_On() ? oRender.Message.rows : [], text = "";
    for (var i = 0; i < array_length(rows); i++) {
        for (var j = 0; j < array_length(rows[i].runs); j++) if (rows[i].runs[j].binding != undefined) text += " with " + beyond_in_english(NovaUI_GlyphKey(rows[i].runs[j].binding));
    }
    return text;
}
function TogetherState(page) {
    return "together " + page.page + " " + beyond_net_state() + " answer " + string(page.answer) + " wheel " + string(page.wheel)
        + " code " + string_join_ext("-", page.code) + " " + page.why + " service " + (beyond_net_internet() ? "online" : "offline");
}
function MenuState() {
    if (instance_exists(oMenu.ErrorMsgInst)) return "menu message";
    if (oMenu.Update.open) return "menu updates " + oMenu.Update.now.state;
    if (oMenu.Page == "together") {
        var row = " row " + string(oMenu.Focus);
        if (oMenu.Together.page == "couch") row += " " + beyond_in_english(NovaHome_RowName(NovaTogether_CouchRows()[oMenu.Focus]));
        return "menu " + TogetherState(oMenu.Together) + row;
    }
    if (oMenu.Page == "options") return "menu " + OptionsState(oMenu.Options) + BehindState();
    if (oMenu.Page == "statistics") return "menu " + StatisticsState(oMenu.Statistics);
    var notice = oMenu.Page == "home" && oMenu.Update.notice != "" ? " notice " + oMenu.Update.notice : "";
    return "menu " + oMenu.Page + " row " + string(oMenu.Focus) + (oMenu.Page == "home" ? " " + beyond_in_english(NovaHome_RowName(NovaMenu_HomeRows()[oMenu.Focus])) : "") + (oMenu.Dialog ? " asks row " + string(oMenu.DialogFocus) : "")
        + (oMenu.Page == "rename" ? " typed " + oMenu.TypedName : "") + (oMenu.Page == "seed" ? " typed " + oMenu.TypedSeed + " cell " + string(oMenu.SeedCell) : "")
        + (oMenu.Page == "benchmark" ? " says " + beyond_in_english(global.NovaBenchTold.notice) : "")
        + (oMenu.Page == "setup" || oMenu.Page == "challenges" || oMenu.Page == "randomizer" ? " with " + DraftState(oMenu.Draft) : "") + " as " + global.Users[global.UserIndex].Name + notice;
}
// Whoever drags the size of the buttons on the glass sees them over the title
function BehindState() {
    var seen = false;
    with (oMenu) seen = !NovaMenuPlace_IsHidden() && NovaVista_HasPicture();
    return NovaOptions_Away() < 1 ? "" : (seen ? " over the title" : " over nothing");
}
// Hero, gear and the challenges in one word, so that a walk can say that nothing has changed
function DraftState(draft) {
    var base = string(draft.character) + "-" + string(draft.bonus) + "-" + string_join_ext("", draft.challenges);
    if (!NovaRandom_Any(draft.randomizer)) return base;
    var r = draft.randomizer;
    return base + "-r" + string(r.seed) + ":" + string(r.enemies ? 1 : 0) + string(r.bosses ? 1 : 0) + string(r.items ? 1 : 0);
}
function StatisticsState(page) { return "statistics " + (page.open ? "list " + string(page.page) : "row " + string(page.focus)); }
// The board as chess players write it: a square is a letter and a number
function ChessState() {
    static square = function(place) { return array_length(place) == 2 && place[0] >= 0 ? string_char_at("abcdefgh", place[0] + 1) + string(place[1] + 1) : "none"; };
    return "chess on " + square([oChessBoard.SelectionX, 7 - oChessBoard.SelectionY]) + " holds " + square(oChessBoard.piece_selected) + " moved " + square(oChessBoard.FromSquare) + "-" + square(oChessBoard.ToSquare);
}
function PauseState() {
    if (oMenu_Game.Together.page != "") return "pause " + TogetherState(oMenu_Game.Together);
    if (oMenu_Game.OptionsOpen) return "pause " + OptionsState(oMenu_Game.Options);
    return "pause row " + string(oMenu_Game.Focus) + (oMenu_Game.Dialog ? " asks row " + string(oMenu_Game.DialogFocus) : "");
}
function OptionsState(options) {
    var name = options.tabs[options.tab], tab = "options " + string_upper(string_char_at(name, 1)) + string_delete(name, 1, 1);
    if (options.page == "statistics") return tab + " " + StatisticsState(options.statistics);
    if (options.page == "layout") return tab + " " + LayoutState();
    if (options.page == "device") return tab + " buttons row " + string(options.bind_focus) + (options.device == Input_Index.Keyboard && options.bind_key == 1 ? " second" : "") + (options.capture ? " waits" : " says " + beyond_in_english(options.notice));
    var device = string_lower(name) == "about" ? " device " + string_join_ext(", ", beyond_device().lines[1]) + " says " + beyond_in_english(options.notice) : "";
    var row = NovaOptions_Rows(options)[options.focus];
    var choice = name == "accessibility" || row == "rotation" || row == "split_screen" ? " " + string_replace_all(row, "_", " ") : "";
    return tab + " row " + string(options.focus) + " at " + string(NovaOption_Get(row)) + (options.page == "confirm" ? " asks row " + string(options.confirm_focus) : "") + choice + device;
}
// The buttons of a touch screen that somebody moves: "layout picks A B X Y at 100 can undo, is swapped; A right lower 52 120", or "is usual"
function LayoutState() {
    var edit = NovaTouchEdit_State(), names = ["A", "B", "X", "Y", "L", "R", "SELECT", "START", "STATUS", "pad"], picks = "";
    for (var i = 0; i < array_length(edit.picked); i++) picks += " " + names[edit.picked[i]];
    // The game's part above the buttons of an upright phone is wider than high in the flat view
    var high = window_get_height() >= window_get_width(), is = NovaTouch_Layout(high);
    if (is == "" && NovaTouch_IsMoved()) is = NovaTouch_Layout(!high);
    return "layout " + (global.NovaTouchPage.tries ? "tries" : (picks == "" ? "picks none" : "picks" + picks + " at " + string(edit.size))) + (edit.can_undo ? " can undo" : "") + ", is " + (is == "" ? "usual" : is);
}

// Supplied by the live model preview when its stage is visible.
global.NovaWorkshopWidth = 0;
global.NovaWorkshopHeight = 0;
global.NovaWorkshopFloor = 0;
global.NovaWorkshopScale = 1;
global.NovaWorkshopLine = "";
global.NovaWorkshopWarning = false;

// The invitation and the shop share the picture. Check the last drawing, including the edges of the price tags.
function JoinSpot() {
    var light = global.NovaInvitation;
    if (!light.quiet || light.box == undefined) return "join missing";
    var layout = NovaHUDLayout(display_get_gui_width(), display_get_gui_height()), scale = NovaStatus_Scale(layout);
    var across = layout.world_x / scale, down = layout.world_y / scale;
    if (NovaUI_Room(light.box, NovaPrices_Boxes(across, down)) < -0.5) return "join covers a price";
    if (NovaHD_On() && NovaUI_Room(light.box, oRender.Prices.tags) < -0.5) return "join covers a tag";
    if (NovaHD_On() && oRender.PromptBox != undefined && NovaUI_Apart(light.box, oRender.PromptBox) < -0.5) return "join covers the action";
    if (!NovaThing_IsFree(light.box, [NovaThing_Hero(across, down)], layout.world_width / scale, layout.world_height / scale)) return "join over the hero or the edge";
    return "join clear";
}

// The adventure's character, then the choice at each occupied place. A preview is not a choice yet.
function GuestLooks() {
    var looks = "looks " + string(global.LinkCharacterIndex);
    for (var i = beyond_party_next(0); i >= 0; i = beyond_party_next(i)) {
        var card = global.NovaGuestCards[i];
        looks += " " + string(global.NovaGuestLooks[i]);
        if (card != undefined) looks += " picking " + string(card.choice);
    }
    return looks;
}

// What each player holds. The first one's slot alone would also report a connected controller while he uses the keys.
function Seats() {
    var before = beyond_party_now(), hands = "seats";
    for (var who = 0; who >= 0; who = beyond_party_next(who)) {
        beyond_party_turn(who);
        hands += " " + (NovaPad_Expected() ? string(beyond_party_slot()) : "keys");
    }
    beyond_party_turn(before);
    return hands + " light " + string(beyond_party_invitation());
}
