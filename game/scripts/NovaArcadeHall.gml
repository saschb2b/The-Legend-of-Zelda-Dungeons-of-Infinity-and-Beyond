// The hall behind the arcade's small door: its plan, and everything in it that the author did not build. Four times as large as his room, so
// it stands at another place of the village's grid. Places are those in the room, and a thing's place is the middle of its foot.
//
// The dice follow the author's list of the room's things, so that keeps its order, and nothing here throws them: with the same seed
// everything outside of this hall is what it was.

#macro NovaArcadeWide 512
#macro NovaArcadeColumn 4  // of the grid
#macro NovaArcadeRow 0

// The template of the house. Everything is set and nothing is moved, so it may happen twice
function NovaArcade_HallTemplate(house) {
    house.width = NovaArcadeWide;
    house.height = NovaArcadeWide;
    house.SizeIndex = global.RoomSizeIndex[2][2];
    SetPropertyValue(house.properties, "House_MapGridX", NovaArcadeColumn);
    SetPropertyValue(house.properties, "House_MapGridY", NovaArcadeRow);
    var far = NovaArcadeWide - 40;
    var long = NovaArcadeWide - 80;
    var walls = [[16, far, 24, 24], [far, far, 24, 24], [16, 16, 24, 24], [far, 16, 24, 24], [40, 16, long, 24], [far, 40, 24, long], [16, 40, 24, long], [40, far, long, 24]];
    for (var i = 0; i < array_length(walls); i++) NovaArcade_Set(house.WallsUpper[i], walls[i][0], walls[i][1], walls[i][2], walls[i][3]);

    var things = house.Objs;
    // The machines with somebody at them: on both sides of the stage, and by themselves in the east
    var numbers = [0, 1, 3, 5, 7, 8, 9, 10, 12, 19, 20, 21];
    var feet = [[96, 312], [120, 320], [144, 328], [168, 336], [344, 336], [368, 328], [392, 320], [416, 312], [352, 214], [376, 214], [400, 214], [424, 214]];
    for (var i = 0; i < array_length(numbers); i++) NovaArcade_SetMachine(things[numbers[i]], feet[i][0], feet[i][1]);
    // Those that one plays, where one passes first
    NovaArcade_SetMachine(things[11], 170, 408);
    NovaArcade_SetMachine(things[4], 196, 408);
    NovaArcade_Set(things[2], 46, 365);
    NovaArcade_Set(things[6], 74, 368);
    // The counter: a bar around the manager, with the register and something to eat
    var bar = [[178, 328, 416, 16, 24], [173, 344, 416, 72, 24], [179, 416, 416, 16, 24], [177, 328, 400, 16, 16], [177, 416, 400, 16, 16], [192, 392, 416, 16, 16]];
    for (var i = 0; i < array_length(bar); i++) {
        things[13 + i].gid = bar[i][0];
        NovaArcade_Set(things[13 + i], bar[i][1], bar[i][2], bar[i][3], bar[i][4]);
    }
    NovaArcade_Set(things[22], 372, 388);
    NovaArcade_Set(things[23], 136, 390);  // who talks of Pitfall
    NovaArcade_Set(things[24], 368, 216);  // and who waits for the other machine
    NovaArcade_Set(things[25], 352, 416);
    // What somebody has dropped
    NovaArcade_Set(things[26], 104, 240);
    NovaArcade_Set(things[27], 320, 104);
}

function NovaArcade_Set(thing, x, y, width = 0, height = 0) {
    thing.x = x;
    thing.y = y;
    if (width == 0) return;
    thing.width = width;
    thing.height = height;
}

function NovaArcade_SetMachine(thing, x, y) { NovaArcade_Set(thing, x - 12, y - 40); }

// Its room in the plan of the village
function NovaArcade_HallPlan(plan) {
    var room = plan.Rooms[7];
    room.GridX = NovaArcadeColumn;
    room.GridY = NovaArcadeRow;
    room.GridW = NovaArcadeWide / 256;
    room.GridH = NovaArcadeWide / 256;
    room.x = room.GridX * 256;
    room.y = room.GridY * 256;
    room.width = NovaArcadeWide;
    room.height = NovaArcadeWide;
    var door = global.DoorCoordinates[global.RoomSizeIndex[2][2]][6];
    room.Doors[0].x = door.x;
    room.Doors[0].y = door.y;
}

// ---- What stands in it

// The kinds of things: the picture, what of it shines with so many steps for each look, how many frames a step stays, as wide and as deep as
// what one bumps into, and what one hears near it: sound, how loud and how high. The light before them is painted (engine/tools/arcade_light.py)
function NovaArcade_Kinds() {
    static kinds = {
        stage: {body: sNovaArcade_Stage, shine: sNovaArcade_Stage_Light, steps: 4, pace: NovaArcadeEighth, wide: 80, deep: 36, plays: []},
        pinball: {body: sNovaArcade_Pinball, shine: sNovaArcade_Pinball_Light, steps: 3, pace: 9, wide: 24, deep: 40,
            plays: [[Sound_CrystalHit, 0.16, 1.7], [Sound_Bounce, 0.20, 1.6], [Sound_Bounce, 0.20, 1.9], [Sound_Poker_Blip, 0.14, 2.2]]},
        racer: {body: sNovaArcade_Racer, shine: sNovaArcade_Racer_Light, steps: 4, pace: 5, wide: 32, deep: 24,
            plays: [[Sound_Boomerang, 0.10, 0.5], [Sound_Boomerang, 0.10, 0.6], [Sound_Poker_Blip, 0.12, 0.8], [Sound_Poker_Blip, 0.12, 0.8]]},
        seat: {body: sNovaArcade_Seat, shine: -1, steps: 1, pace: 0, wide: 16, deep: 10, plays: []},
        rain: {body: sNovaArcade_Rain, shine: sNovaArcade_Rain_Light, steps: 4, pace: 6, wide: 16, deep: 22,
            plays: [[Sound_Chess_Move, 0.18, 1.8], [Sound_Chess_Move, 0.18, 2.1], [Sound_Chess_Move, 0.18, 1.9], [Sound_CrystalHit, 0.08, 1.9]]},
        table: {body: sNovaArcade_Table, shine: sNovaArcade_Table_Light, steps: 4, pace: 12, wide: 40, deep: 24, plays: [[Sound_Poker_CardDeal, 0.16, 1.3], [Sound_Poker_CardDeal, 0.16, 1.4], [Sound_Poker_Blip, 0.12, 1.4]]},
        small_table: {body: sNovaArcade_SmallTable, shine: sNovaArcade_SmallTable_Light, steps: 2, pace: 20, wide: 24, deep: 14, plays: []},
        stool: {body: sNovaArcade_Stool, shine: -1, steps: 1, pace: 0, wide: 12, deep: 8, plays: []},
        prizes: {body: sNovaArcade_Prizes, shine: sNovaArcade_Prizes_Light, steps: 2, pace: 24, wide: 104, deep: 34, plays: []},
        post: {body: sNovaArcade_Post, shine: sNovaArcade_Post_Light, steps: 4, pace: 11, wide: 12, deep: 9, plays: []},
    };
    return kinds;
}

// Kind, look and place. One of them has a tube that does not hold: it flickers now and then
function NovaArcade_Things() {
    return [
        ["stage", 0, 256, 360],
        ["pinball", 0, 58, 104], ["pinball", 1, 84, 104], ["pinball", 2, 110, 104], ["pinball", 3, 136, 104, true], ["pinball", 4, 162, 104],
        ["racer", 0, 356, 94], ["racer", 1, 390, 94], ["racer", 2, 424, 94], ["racer", 3, 456, 94],
        ["seat", 0, 356, 134], ["seat", 1, 390, 134], ["seat", 2, 424, 134], ["seat", 3, 456, 134],
        ["rain", 0, 192, 90], ["rain", 1, 208, 90], ["rain", 2, 224, 90], ["rain", 0, 240, 90], ["rain", 1, 256, 90], ["rain", 2, 272, 90],
        ["rain", 0, 288, 90], ["rain", 1, 304, 90], ["rain", 2, 320, 90],
        ["stool", 0, 208, 106], ["stool", 0, 240, 106], ["stool", 0, 272, 106], ["stool", 0, 304, 106],
        ["table", 0, 136, 214],
        ["small_table", 0, 70, 166], ["stool", 1, 48, 166], ["stool", 1, 92, 166],
        ["prizes", 0, 380, 396],
        ["post", 0, 200, 268], ["post", 1, 312, 268], ["post", 1, 200, 152], ["post", 0, 312, 152],
    ];
}

// Under everything: picture, look, what shines, its steps, how long each stays, and the place
function NovaArcade_Floor() {
    return [
        [sNovaArcade_Plates, 0, sNovaArcade_Plates_Light, 4, NovaArcadeEighth, 256, 404],
    ];
}

// One lies inside of the door, and every racer stands on another. engine/view/arcade_carpet.cpp has them at the same places
function NovaArcade_Mats() {
    return [
        [sNovaArcade_Mat, 0, -1, 1, 1, 256, 472],
        [sNovaArcade_Ground, 0, -1, 1, 1, 356, 143], [sNovaArcade_Ground, 1, -1, 1, 1, 390, 143],
        [sNovaArcade_Ground, 2, -1, 1, 1, 424, 143], [sNovaArcade_Ground, 3, -1, 1, 1, 456, 143],
    ];
}

// Glass tubes with light in them, on the walls: picture, the middle of its upper edge, which is the outer edge of the wall, and how many frames
// each of its pictures stays
function NovaArcade_Signs() {
    return [
        [sNovaArcade_Neon_Gates, 256, 16, 10], [sNovaArcade_Neon_Cucco, 110, 16, 15], [sNovaArcade_Neon_Sword, 406, 16, 11],
        [sNovaArcade_Neon_Heart, 16, 170, 24], [sNovaArcade_Neon_Rupee, 16, 296, 28],
        [sNovaArcade_Neon_Boomerang, 496, 170, 16], [sNovaArcade_Neon_Arrow, 496, 344, 14],
        [sNovaArcade_Neon_LineWest, 16, 256, 60], [sNovaArcade_Neon_LineEast, 496, 256, 60],  // along the foot of the walls
        [sNovaArcade_Neon_LineLeft, 135, 496, 60], [sNovaArcade_Neon_LineRight, 377, 496, 60],
    ];
}

// The game's own lamps: place, radius and colour. Each costs in every pixel of a flat picture, so there are only two. The first is the dusk,
// so large that it is the same everywhere: in it everybody keeps his colours. The other one hangs over the counter. What lies on the floor and
// on the walls is darker, and has the light of everything that shines, from a picture: tools/arcade_light.py paints it from the lists above.
function NovaArcade_Lights() {
    return [[256, 256, 60, 0.40, 0.37, 0.47], [380, 420, 2.0, 0.34, 0.20, 0.05]];
}

// Where the HD-2D view has its lamps. Every one of them is something that one sees shine
function NovaArcade_Lamps() {
    return [
        [256, 226, 1.2, 0.66, 0.44, 0.26],                                      // the bulbs of the tower (NovaFairLamp)
        [236, 40, 1.6, 0.95, 0.18, 0.72], [276, 40, 1.6, 0.10, 0.78, 0.78], [110, 40, 1.4, 0.90, 0.50, 0.62], [406, 40, 1.6, 0.22, 0.50, 1.00],  // the signs
        [36, 170, 1.5, 0.95, 0.18, 0.62], [36, 296, 1.5, 0.36, 0.85, 0.30], [476, 170, 1.5, 0.10, 0.78, 0.78], [476, 344, 1.4, 1.00, 0.55, 0.18],
        [256, 382, 1.8, 0.72, 0.14, 0.60],                                      // the stage
        [352, 410, 1.7, 1.05, 0.70, 0.34], [408, 410, 1.7, 1.05, 0.70, 0.34],   // the bulbs over the prizes
        [136, 214, 1.4, 0.14, 0.66, 0.80],                                      // the glass of the round table
        [450, 272, 1.0, 0.70, 0.46, 0.28],                                      // the bulbs of the cucco
        [68, 420, 1.2, 0.62, 0.72, 0.86],                                       // the glass of the claw and of the drinks
        [256, 474, 0.9, 0.80, 0.48, 0.26],                                      // the evening in the open door
        [200, 262, 0.9, 0.85, 0.20, 0.66], [312, 262, 0.9, 0.10, 0.70, 0.70], [200, 146, 0.9, 0.10, 0.70, 0.70], [312, 146, 0.9, 0.85, 0.20, 0.66],  // the fairies
    ];
}

function NovaArcade_Add(_RoomIndex, floor, name, look, x, y, flickers) {
    var kind = NovaArcade_Kinds()[$ name];
    var foot = Room.y + y;
    var light = NovaArcade_LightAt(x, y);
    instance_create_layer(Room.x + x, foot, "Objs_Upper", oNovaArcade, {RoomIndex: _RoomIndex, Kind: kind, Look: look, Floor: floor, Flickers: flickers, NovaLight: light, NovaLit: NovaArcade_Shade(light)});
    WallObj_Create("Objs_Upper", Room.x + x - kind.wide / 2, foot - kind.deep, kind.wide / 8, kind.deep / 8);
}

// The arcade from outside, in the one room of the village where its door is: tubes on the front of its house, what they throw on that door, and what
// falls onto the way before it. The HD-2D view builds its own tubes there (oNovaArcadePorch, and the sign on the roof)
function NovaArcade_HangSign(_RoomIndex) {
    // The rooms of a floor are made one after another, so what is behind the door has no name yet. But its number is known
    var hall = NovaData_OwnRoom("Arcade");
    if (_RoomIndex != hall.door) return;
    var door = noone;
    with (oHouseDoor) if (House_RoomIndex == hall.room) door = id;
    if (door == noone) return;
    var middle = door.x + 8;
    var foot = door.y + 24; // where its steps begin
    var way = instance_create_layer(Room.x, Room.y, "ObjsFloor_Upper", oNovaArcadeFloor, {RoomIndex: _RoomIndex, InHall: false});
    instance_create_layer(middle - 40, foot - 66, "ObjsHigher_Upper", oNovaArcadeFront, {RoomIndex: _RoomIndex, Floor: way, sprite_index: sNovaArcade_Front, Pace: 26});
    // Drawn after its house and the door, behind whoever stands before it and over whoever goes in (oDepthDrawObjs): so it is on the floor of that
    // door, and its place is a little further up than its foot
    instance_create_layer(middle, foot - 6, "Objs_" + GetFloorLevelString(door.FloorLevel), oNovaArcadePorch, {RoomIndex: _RoomIndex, Floor: way, sprite_index: sNovaArcade_Porch, Pace: 60});
    way.Glows = [[sNovaArcade_Pool, middle - 10, foot, 1, #E058A8], [sNovaArcade_Pool, middle + 10, foot, 1, #38B8B0]];
}

// Called when the author's things of the room stand
function NovaArcade_Furnish(_RoomIndex) {
    Room.NovaArcade = true;  // the HD-2D view gives it a light of its own
    NovaArcade_LayCarpet(_RoomIndex);
    var floor = instance_create_layer(Room.x, Room.y, "ObjsFloor_Upper", oNovaArcadeFloor, {RoomIndex: _RoomIndex, InHall: true});
    instance_create_layer(Room.x, Room.y, "ObjsFloor_Upper", oNovaArcadeWalls, {RoomIndex: _RoomIndex});
    var things = NovaArcade_Things();
    for (var i = 0; i < array_length(things); i++) NovaArcade_Add(_RoomIndex, floor, things[i][0], things[i][1], things[i][2], things[i][3], array_length(things[i]) > 4);
    // Nobody gets behind the machines at the far wall
    WallObj_Create("Objs_Upper", Room.x + 40, Room.y + 40, (NovaArcadeWide - 80) / 8, 3);
    NovaFair_Furnish(_RoomIndex, floor);
    instance_create_layer(Room.x + 256, Room.y + 276, "Objs_Upper", oNovaIceTable, {RoomIndex: _RoomIndex, Floor: floor});
    WallObj_Create("Objs_Upper", Room.x + 220, Room.y + 256, 9, 5);
    NovaArcade_Invite(_RoomIndex, floor);
    var signs = NovaArcade_Signs();
    for (var i = 0; i < array_length(signs); i++) {
        var hung = signs[i];
        instance_create_layer(Room.x + hung[1], Room.y + hung[2], "ObjsDoors_Upper", oNovaArcadeNeon, {RoomIndex: _RoomIndex, Floor: floor, sprite_index: hung[0], Pace: hung[3]});
    }
    instance_create_layer(Room.x + 248, Room.y + 472, "ObjsDoors_Upper", oNovaArcadeNeon, {RoomIndex: _RoomIndex, Floor: floor, sprite_index: sNovaArcade_Way, Pace: 60});
    // One talks to whoever stands behind the bar from before it
    with (oVillager_ArcadeManager) if (RoomIndex == _RoomIndex) mask_index = sNovaArcade_Reach;
    NovaArcade_LightMachines(_RoomIndex, floor);
    var lights = NovaArcade_Lights();
    for (var i = 0; i < array_length(lights); i++) {
        var light = lights[i];
        Lighting_CreateLight(_RoomIndex, Room.x + light[0], Room.y + light[1], light[2], [light[3], light[4], light[5]]);
    }
    var lamps = NovaArcade_Lamps();
    Room.NovaArcadeLamps = [];
    for (var i = 0; i < array_length(lamps); i++) array_push(Room.NovaArcadeLamps, Room.x + lamps[i][0], Room.y + lamps[i][1], lamps[i][2], lamps[i][3], lamps[i][4], lamps[i][5]);
}
