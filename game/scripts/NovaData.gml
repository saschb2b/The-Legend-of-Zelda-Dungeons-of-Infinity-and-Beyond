// PortMaster offers version 1.1.6 of the game. In 1.2.1 the author corrected some of his rooms and one plan of a dungeon.
// These are his corrections of the files data_r and data_d, as far as they make a difference.

// They take a while to read. So the program begins with them as soon as it is there, and keeps what comes of them for the next time.
beyond_expect_json(GAMEFILE_DUNGEONTEMPLATES);
beyond_expect_json(GAMEFILE_ROOMTEMPLATES);

// The rooms that are not the author's any more, on purpose. `door` is the room of his where the door to it is, and there things of ours may stand
// before that. engine/tests/own_rooms.py plays the game with them and without, and finds everything else as it was (engine/docs/ADDITIONS.md).
function NovaData_OwnRooms() {
    return [
        {level: DungeonLevel.Village, room: 7, door: 1, name: "Arcade"},
    ];
}

function NovaData_OwnRoom(name) {
    var rooms = NovaData_OwnRooms();
    for (var i = 0; i < array_length(rooms); i++) {
        if (rooms[i].name == name) return rooms[i];
    }
    return undefined;
}

// Whether the game has this one of them. Only that test leaves them out
function NovaData_IsOwn(name) { return !variable_global_exists("NovaAuthorsRooms") && !is_undefined(NovaData_OwnRoom(name)); }

// Called when the templates of the rooms are loaded
function NovaData_Rooms() {
    var templates = global.Templates_Room;

    // Smaller areas for enemies: x, y, width and height, before and after
    var areas = [
        [88, 128, 104, 24, 88, 128, 104, 16],
        [64, 128, 104, 24, 64, 128, 104, 16],
        [88, 104, 104, 24, 88, 112, 104, 16],
        [64, 64, 88, 24, 64, 64, 80, 24],
        [64, 168, 88, 24, 64, 168, 80, 24],
        [104, 168, 88, 24, 112, 168, 80, 24],
        [104, 64, 48, 64, 112, 64, 32, 64],
        [104, 88, 48, 40, 112, 88, 32, 40],
        [104, 128, 48, 40, 112, 128, 32, 40],
        [104, 128, 48, 64, 112, 128, 32, 64]
    ];
    var rooms = templates[RoomTemplateClass.Main_Upper][0];
    for (var i = 0; i < array_length(rooms); i++) {
        var sections = rooms[i].Sections;
        for (var j = 0; j < array_length(sections); j++) {
            var enemies = sections[j].Enemies;
            for (var k = 0; k < array_length(enemies); k++) {
                var enemy = enemies[k];
                for (var n = 0; n < array_length(areas); n++) {
                    var area = areas[n];
                    if (enemy.x != area[0] || enemy.y != area[1] || enemy.width != area[2] || enemy.height != area[3]) continue;
                    enemy.x = area[4];
                    enemy.y = area[5];
                    enemy.width = area[6];
                    enemy.height = area[7];
                    break;
                }
            }
        }
    }

    // Prisons can stand under water: x, y, width and height, for every size and room
    var water = [
        [
            [[80, 104, 96, 104], [96, 48, 64, 56], [176, 160, 32, 48], [176, 104, 32, 32], [48, 104, 32, 88]],
            [[48, 104, 160, 104], [48, 48, 48, 56], [160, 48, 48, 56]],
            [[48, 48, 160, 160]],
            [[48, 104, 160, 72], [48, 48, 48, 56], [64, 176, 32, 32], [144, 176, 48, 32]],
            [[48, 104, 144, 72], [48, 48, 48, 56], [160, 48, 48, 56], [64, 176, 144, 32]],
            [[160, 48, 48, 160], [48, 128, 48, 80], [96, 176, 64, 32]]
        ],
        [
            [[80, 64, 80, 88], [160, 48, 48, 416], [48, 368, 80, 64], [48, 216, 48, 80], [48, 80, 32, 72], [48, 432, 32, 32], [128, 400, 32, 48], [128, 368, 32, 32], [96, 256, 64, 40]],
            [[48, 48, 48, 72], [48, 184, 48, 96], [48, 344, 48, 120], [160, 48, 48, 416], [96, 240, 64, 40], [96, 400, 64, 64], [96, 88, 64, 32]],
            [[48, 48, 48, 232], [160, 160, 48, 304], [48, 344, 48, 120], [96, 432, 64, 32], [128, 400, 32, 32], [96, 216, 32, 64], [128, 216, 32, 48], [96, 48, 72, 48], [168, 48, 40, 32]],
            [[48, 48, 48, 384], [96, 120, 32, 328], [160, 48, 48, 416], [128, 104, 32, 360]],
            [[48, 48, 48, 176], [48, 288, 48, 176], [160, 200, 48, 240], [96, 424, 48, 40], [96, 344, 64, 80], [160, 48, 48, 152], [96, 104, 64, 120]],
            [[160, 48, 48, 152], [48, 48, 48, 216], [96, 120, 32, 80], [128, 104, 32, 96], [96, 200, 96, 80], [160, 280, 48, 184], [48, 344, 48, 120], [96, 400, 64, 48]]
        ],
        [
            [[48, 104, 416, 72], [96, 48, 64, 56], [224, 48, 64, 56], [352, 48, 64, 56], [64, 176, 384, 32]],
            [[48, 104, 416, 72], [224, 48, 64, 56], [352, 48, 64, 56], [416, 64, 48, 40], [48, 64, 48, 40], [96, 48, 32, 56], [128, 64, 32, 40], [64, 176, 384, 32]],
            [[48, 48, 112, 128], [80, 176, 144, 32], [160, 104, 64, 72], [224, 48, 240, 160]],
            [[48, 48, 96, 160], [144, 104, 80, 88], [208, 48, 112, 56], [400, 128, 64, 80], [336, 176, 64, 32], [224, 104, 112, 104]],
            [[48, 48, 80, 160], [208, 88, 96, 72], [128, 104, 80, 40], [128, 144, 48, 64], [384, 48, 80, 160], [336, 112, 48, 80], [304, 112, 32, 48], [192, 48, 128, 40]],
            [[48, 48, 416, 160]]
        ]
    ];
    for (var i = 0; i < array_length(water); i++) {
        for (var j = 0; j < array_length(water[i]); j++) {
            var pools = [];
            for (var k = 0; k < array_length(water[i][j]); k++) {
                var pool = water[i][j][k];
                pools[k] = {x: pool[0], y: pool[1], width: pool[2], height: pool[3]};
            }
            templates[RoomTemplateClass.Jails][i][j].Water = pools;
        }
    }

    // The village: a claw machine and four slot machines
    var houses = templates[RoomTemplateClass.Village][RoomTemplateClass_Village.House];
    var machine = houses[0].Objs[2];
    machine.type = "ClawMachine";
    machine.x = 91;
    machine.y = 21;
    houses[0].Objs[6].x = 117;
    if (NovaData_IsOwn("Arcade")) NovaArcade_HallTemplate(houses[0]);
    var machines = [1, 3, 4, 6];
    for (var i = 0; i < array_length(machines); i++) houses[3].Objs[machines[i]].type = "Mothula";

    // The book with the ten gems, and what the man who was a tree says without the powder
    SetPropertyValue(houses[8].Objs[14].properties, "Text", @"\Book of Gems\\There are 10 known gem types,\here's a list ordered from least\valuable to most valuable:\Quartz (Pink)\Topaz (Orange)\Turquoise (Cyan)\Citrine (Yellow)\Amethyst (Purple)\Jade (Green)\Diamond (Silver)\Ruby (Red)\Sapphire (Blue)\Opal (Black)\Find one of Zora's ponds to\trade gems for items.");
    var man = templates[RoomTemplateClass.Village][RoomTemplateClass_Village.Main][0].Objs[23].properties;
    SetPropertyValue(man, "Response", GetPropertyValue(man, "Response") + "Bring me the magic powder if you wish to trade it for my medallion.\n");
    NovaData_Spelling(templates[RoomTemplateClass.Village]);
    NovaData_Spelling(templates[RoomTemplateClass.Other]);
}

// Slips of the pen in what people say, in the village and in the rooms that exist once, and what is not true any more
function NovaData_Spelling(village) {
    var slips = [
        ["What'll be stranger?", "What'll it be, stranger?"],
        ["I lost my lense ", "I lost my lens "],
        ["Welcome to the Merv's Magic Shop", "Welcome to Merv's Magic Shop"],
        ["get passed", "get past"],
        ["The game comes with a manual with more help.", "The rest is for you to find out, ribbit."]  // there is no manual
    ];
    for (var i = 0; i < array_length(village); i++) for (var j = 0; j < array_length(village[i]); j++) {
        var things = village[i][j].Objs;
        for (var k = 0; k < array_length(things); k++) {
            var said = things[k].properties;
            for (var m = 0; m < array_length(said); m++) if (is_string(said[m].value)) {
                for (var n = 0; n < array_length(slips); n++) said[m].value = string_replace(said[m].value, slips[n][0], slips[n][1]);
            }
        }
    }
}

// Called with the plans of the dungeons before they are turned and mirrored
function NovaData_Plans(plans) {
    if (NovaData_IsOwn("Arcade")) NovaArcade_HallPlan(plans[DungeonClass.Special][2]);
    plans[DungeonClass.Castle][13].Rooms[6].Doors[0].Status = DoorStatus.Closed;
    plans[DungeonClass.CastleBasement][14].Rooms[8].SpecialObj = 1;
    plans[DungeonClass.CastleBasement][14].Rooms[9].SpecialObj = 0;
    plans[DungeonClass.CastleBasement][14].Rooms[9].Doors[1].Status = DoorStatus.Locked;
    plans[DungeonClass.CastleJails][6].Rooms[4].Doors[0].Status = DoorStatus.Closed;

    // A new one. For every room: place and size in the grid, section, special object, then its doors: position, the room behind,
    // the position there, status
    var rooms = [
        [1, 6, 1, 1, 0, 6, [[9, -1, 3, 0], [3, 3, 9, 0]]],
        [2, 5, 1, 1, 0, 6, [[12, -1, 6, 0], [6, 3, 12, 0]]],
        [3, 6, 1, 1, 0, 6, [[3, -1, 9, 0], [9, 3, 3, 0]]],
        [2, 6, 1, 1, 0, 0, [[6, 21, 11, 0], [3, 2, 9, 4], [12, 1, 6, 4], [9, 0, 3, 4]]],
        [4, 2, 1, 2, 0, 8, [[2, 5, 10, 0], [8, 9, 3, 0], [12, 10, 6, 0]]],
        [5, 2, 1, 2, 1, 0, [[6, -1, 12, 3], [10, 4, 2, 2], [11, 6, 7, 0], [12, 6, 6, 0], [4, 22, 8, 3], [8, 4, 4, 3]]],
        [5, 1, 1, 1, 24, 0, [[6, 5, 12, 0], [7, 5, 11, 0], [1, 7, 5, 0], [3, 8, 8, 0]]],
        [5, 0, 1, 1, 0, 8, [[3, 8, 10, 0], [5, 6, 1, 0]]],
        [6, 0, 1, 2, 0, 8, [[8, 6, 3, 0], [10, 7, 3, 0], [5, 22, 1, 0], [7, 22, 11, 1]]],
        [3, 3, 1, 1, 0, 0, [[3, 4, 8, 0], [6, 11, 11, 0], [9, 12, 3, 0], [12, 13, 6, 0]]],
        [4, 1, 1, 1, 0, 5, [[6, 4, 12, 0]]],
        [3, 4, 2, 1, 0, 10, [[11, 9, 6, 0], [3, 14, 10, 0]]],
        [2, 3, 1, 1, 0, 0, [[3, 9, 9, 0]]],
        [3, 2, 1, 1, 0, 8, [[6, 9, 12, 0]]],
        [5, 4, 1, 2, 0, 8, [[10, 11, 3, 0], [2, 15, 9, 0], [8, 17, 3, 0], [4, 18, 9, 0], [6, 16, 1, 0]]],
        [6, 4, 1, 1, 0, 5, [[9, 14, 2, 0]]],
        [4, 6, 2, 1, 0, 3, [[1, 14, 6, 0], [7, 19, 12, 1], [5, 20, 12, 0]]],
        [4, 5, 1, 1, 0, 8, [[3, 14, 8, 0]]],
        [6, 5, 1, 1, 0, 0, [[9, 14, 4, 0]]],
        [4, 7, 1, 1, 0, 10, [[12, 16, 7, 0], [8, 21, 4, 0]]],
        [5, 7, 1, 1, 0, 5, [[12, 16, 5, 0]]],
        [2, 7, 2, 1, 0, 8, [[4, 19, 8, 0], [11, 3, 6, 0]]],
        [6, 2, 1, 1, 20, 1, [[11, 8, 7, 0], [1, 8, 5, 0], [5, 23, 1, 0], [7, 23, 11, 0]]],
        [6, 3, 1, 1, 0, 10, [[11, 22, 7, 0], [1, 22, 5, 0]]]
    ];
    for (var i = 0; i < array_length(rooms); i++) {
        var plan = rooms[i];
        var places = global.DoorCoordinates[global.RoomSizeIndex[plan[2]][plan[3]]];
        var doors = [];
        for (var j = 0; j < array_length(plan[6]); j++) {
            var door = plan[6][j];
            var place = places[door[0]];
            doors[j] = {
                Position: door[0], ConnectedRoomIndex: door[1], ConnectedDoorPos: door[2], Status: door[3],
                x: place.x, y: place.y, Location: place.Location, Level: place.Level
            };
        }
        rooms[i] = {
            GridX: plan[0], GridY: plan[1], GridW: plan[2], GridH: plan[3],
            x: plan[0] * 256, y: plan[1] * 256, width: plan[2] * 256, height: plan[3] * 256,
            Section_ID: plan[4], Section_WallType: 0, Section_Color: 0, SpecialObj: plan[5], SpecialObjSection: 0,
            Template: -1, Lighting: false, Warp_DestRoomIndex: -1, WarpDest_WarpRoomIndex: -1, Warp_DestGridPosition: -1, Doors: doors
        };
    }
    plans[DungeonClass.CastleJails][32].Rooms = rooms;
}
