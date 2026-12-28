// The places of the benchmark (NovaBench.gml), and what the hero does there.
//
// A place is a room of the game: the number of its floor, the seed for the dice that make it, which of its rooms that is, and where he stands in it and
// looks to, in pixels from its corner. All of them are what players see on their way, one after the other, and as much of it at once as there can be.
//   gear     [what, its number, how many] …, for him. The first thing after his sword, his shield and his tunic is in his hand
//   foes     [who, x, y] … more than those that live there
//   orders   what he does, one after the other:
//     ["go", x, y]     he walks there
//     ["wait", steps]
//     ["strike"]       with his sword
//     ["use"]          what he has in his hand
//     ["take", what]   something else into it
//     ["fight", steps] he goes to whoever is nearest and strikes
// The first place has no floor, that is the one of the title. The flat view has none like that, and begins before the castle.

function NovaBench_Scenes() {
    var names = global.DungeonNames;
    var valley = {name: Say("options.benchmark.places.valley"), floor: undefined};
    if (!global.NovaHDView) valley = {
        name: Say("options.benchmark.places.valley"), floor: DungeonLevel.Start, seed: 3, room: 1, x: 90, y: 290, looks: UP, gear: [], foes: [],
        orders: [["wait", 24], ["go", 90, 122], ["wait", 30], ["go", 168, 122], ["wait", 30], ["go", 168, 200], ["go", 168, 122], ["go", 90, 122]]
    };
    return [valley, {
        name: names[DungeonLevel.Castle], floor: DungeonLevel.Castle, seed: 1, room: 9, x: 60, y: 160, looks: UP,
        gear: [[ItemClass.Bombs, 0, 5]],
        foes: [[oEnemy_Soldier_Simple, 180, 80], [oEnemy_Soldier_Simple, 100, 130]],
        orders: [["wait", 24], ["fight", 150], ["use"], ["go", 150, 110], ["fight", 300]]
    }, {
        name: names[DungeonLevel.Catacombs], floor: DungeonLevel.Catacombs, seed: 3, room: 18, x: 60, y: 190, looks: UP,
        gear: [],
        foes: [[oEnemy_Skeleton, 60, 90], [oEnemy_Skeleton, 100, 60], [oEnemy_Skeleton, 64, 140]],
        orders: [["wait", 24], ["fight", 400]]
    }, {
        name: Say("options.benchmark.places.arcade"), floor: DungeonLevel.Village, seed: 1, room: 7, x: 200, y: 350, looks: UP, gear: [], foes: [],
        orders: [["wait", 40], ["go", 200, 310], ["go", 262, 258], ["go", 330, 242], ["go", 330, 128], ["wait", 30], ["go", 290, 132], ["wait", 50], ["go", 330, 150], ["go", 330, 190]]
    }, {
        name: names[DungeonLevel.Village], floor: DungeonLevel.Village, seed: 1, room: 1, x: 392, y: 172, looks: DOWN, gear: [], foes: [],
        orders: [["wait", 40], ["go", 392, 258], ["wait", 30], ["go", 60, 258]]
    }, {
        name: names[DungeonLevel.WaterTemple], floor: DungeonLevel.WaterTemple, seed: 3, room: 9, x: 112, y: 170, looks: UP,
        gear: [[ItemClass.Sword, Swords.Steel, 1]], foes: [],
        orders: [["wait", 24], ["go", 122, 100], ["fight", 120], ["go", 240, 112], ["go", 384, 100], ["fight", 300]]
    }, {
        name: names[DungeonLevel.Mines], floor: DungeonLevel.Mines, seed: 1, room: 6, x: 80, y: 140, looks: RIGHT, gear: [], foes: [],
        orders: [["wait", 30], ["go", 390, 136], ["wait", 30], ["go", 320, 136], ["go", 320, 124]]
    }, {
        name: names[DungeonLevel.Aghanim1], floor: DungeonLevel.Aghanim1, seed: 1, room: 17, x: 196, y: 180, looks: UP,
        gear: [[ItemClass.Star, 0, 1], [ItemClass.Rod, Rod.Fire, 16], [ItemClass.Medallion, 0, 1], [ItemClass.Sword, Swords.Master, 1]],
        foes: [[oEnemy_Goriya, 60, 70], [oEnemy_Zazak, 190, 130], [oEnemy_Goriya, 150, 70], [oEnemy_Zazak, 60, 130]],
        orders: [["wait", 24], ["use"], ["take", ItemClass.Rod], ["go", 180, 110], ["use"], ["fight", 100], ["use"], ["take", ItemClass.Medallion], ["use"], ["fight", 300]]
    }];
}

// ---- Before a place is seen

// The game's own way to a floor leads over its stairs, whose steps and dice would be others each time. Everything has to be awake. What comes depends on
// these two numbers alone: not on the floors before, and not on what the hero has
function NovaBench_MakeFloor(index, seed) {
    random_set_seed(seed);
    DungeonSeq_Init(global.UserIndex);
    NovaBench_FreeLists();
    NovaBench_RenewLists();
    Inventory_ClearAll();
    Link_SetStartingItems();
    with (oIntro) instance_destroy();
    audio_stop_sound(global.RainSound);
    global.Paused = false;
    global.SaveLevel = false;
    TreasureLimiter_Reset();
    Dungeon_InitLevel(index);
    global.FadeIn = false;
    global.FadeOut = false;
    global.RoomFadeBlackOut = false;
}

// As long as the program runs the game takes one after the other out of these lists, until it begins again: its rooms, the ways to turn them, the
// prisoners, and the guests of the arcade
function NovaBench_KeepLists() {
    return {rooms: global.UnusedRoomTemplatesList, turns: global.RoomTransformTypeList, prisoners: global.UnusedPrisoners, guests: global.Arcade_UsedPlayers};
}

function NovaBench_RenewLists() {
    var rooms = [];
    for (var kind = 0; kind < array_length(global.Templates_Room); kind++) {
        rooms[kind] = [];
        for (var part = 0; part < array_length(global.Templates_Room[kind]); part++) rooms[kind][part] = ds_list_create();
    }
    global.UnusedRoomTemplatesList = rooms;
    global.RoomTransformTypeList = ds_list_create_sequence(0, TransformTypes - 1);
    global.UnusedPrisoners = ds_list_create();
    global.Arcade_UsedPlayers = ds_list_create();
}

function NovaBench_FreeLists() {
    var rooms = global.UnusedRoomTemplatesList;
    for (var kind = 0; kind < array_length(rooms); kind++) {
        for (var part = 0; part < array_length(rooms[kind]); part++) ds_list_destroy(rooms[kind][part]);
    }
    ds_list_destroy(global.RoomTransformTypeList);
    ds_list_destroy(global.UnusedPrisoners);
    ds_list_destroy(global.Arcade_UsedPlayers);
}

// The way through a door would leave him like that
function NovaBench_PutHero(scene) {
    var place = global.Level.Rooms[scene.room];
    with (oLink) {
        x = place.x + scene.x;
        y = place.y + scene.y;
        HitBox.x = x;
        HitBox.y = y;
    }
    if (global.CurrentRoomIndex != scene.room) oCamera.SetToRoomIndex(scene.room, true);
    place.Visited = true;
    Map_UpdateExploredRooms();
    with (oLink) {
        FloorLevel = GetFloorLevelID(x, y);
        FloorLevelStr = GetFloorLevelString(FloorLevel);
        layer = FloorLevel == UPPER ? global.LayerID_Objs_Upper : global.LayerID_Objs_Lower;
        LampDim = FloorLevel;
        RoomIndex = scene.room;
        Facing = scene.looks;
        FallSpawnX = x;
        FallSpawnY = y;
        FallSpawnFacing = Facing;
        FallSpawnFloorLevel = FloorLevel;
        UpdateState(LinkState.Standing);
    }
    with (oCamera) Cam_UpdatePos();
}

// He can hold out for as long as this takes
function NovaBench_Arm(scene) {
    oHUD.ShowLevelName = false;  // NovaBench_DrawName does that here
    global.Users[global.UserIndex].Prefs[Pref.HUD] = false;
    var has = global.Inventory.ItemData;
    has[ItemClass.HeartPiece].Amount = 10;
    has[ItemClass.Heart].Amount = 10;
    has[ItemClass.Magic].Amount = MAGICAMOUNT_MAX;
    for (var i = 0; i < array_length(scene.gear); i++) {
        var thing = scene.gear[i];
        Inventory_Add(thing[0], thing[1], thing[2]);
        if (i == 0) NovaBench_TakeInHand(thing[0]);
    }
    for (var i = 0; i < array_length(scene.foes); i++) {
        var foe = scene.foes[i];
        instance_create_layer(global.CurrentRoomX + foe[1], global.CurrentRoomY + foe[2], "Objs_" + oLink.FloorLevelStr, foe[0],
            {FloorLevel: oLink.FloorLevel, RoomIndex: scene.room, SectionID: 0, ItemHolding: -1, EnemyIndex: 0, HeadIndex: 0, From: ItemFrom.Enemy});
    }
}

function NovaBench_TakeInHand(what) {
    for (var bag = 0; bag < Inventory_Bags; bag++) {
        var slots = global.Inventory.Bags[bag].Slots;
        for (var slot = 0; slot < array_length(slots); slot++) {
            if (slots[slot].ItemClass != what) continue;
            global.Inventory.SlotEquiped = [bag, slot];
            return;
        }
    }
}

// ---- What he does, in every step that the game takes

function NovaBench_Lead(run, scene) {
    global.Inventory.ItemData[ItemClass.Heart].Amount = global.Inventory.ItemData[ItemClass.HeartPiece].Amount;
    while (run.order < array_length(scene.orders)) {
        if (!NovaBench_Follow(scene.orders[run.order], run.waited)) {
            run.waited++;
            return;
        }
        run.order++;
        run.waited = 0;
    }
}

// Whether he is through with it. `time` counts the steps since he began
function NovaBench_Follow(order, time) {
    switch (order[0]) {
        case "wait": return time >= order[1];
        case "go":
            var across = global.CurrentRoomX + order[1] - oLink.x, down = global.CurrentRoomY + order[2] - oLink.y;
            if ((abs(across) < 1.6 && abs(down) < 1.6) || time > 200) return true;
            NovaBench_Walk(across, down);
            return false;
        case "strike":
            if (time == 0) input_verb_set("sword", 1);
            return time > 14;
        case "use":
            if (time == 0) input_verb_set("item", 1);
            return time > 20;
        case "take":
            NovaBench_TakeInHand(order[1]);
            return true;
        case "fight":
            if (time >= order[1]) return true;
            NovaBench_Fight(time);
            return false;
    }
    return true;
}

function NovaBench_Walk(across, down) {
    if (abs(across) >= 1.6) input_verb_set(across > 0 ? "right" : "left", 1);
    if (abs(down) >= 1.6) input_verb_set(down > 0 ? "down" : "up", 1);
}

function NovaBench_Fight(time) {
    var foe = instance_nearest(oLink.x, oLink.y, oEnemy);
    if (foe == noone) return;
    var across = foe.x - oLink.x, down = foe.y - oLink.y;
    if (max(abs(across), abs(down)) > 26) NovaBench_Walk(across, down);
    else if (time mod 14 < 3) NovaBench_Walk(abs(across) > abs(down) ? across : 0, abs(across) > abs(down) ? 0 : down);
    else if (time mod 14 == 4) input_verb_set("sword", 1);
}
