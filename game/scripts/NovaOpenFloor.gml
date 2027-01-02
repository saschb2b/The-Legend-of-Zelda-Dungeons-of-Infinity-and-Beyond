// The floors of an open dungeon. Every device builds its own, and two heroes only meet if both get the same rooms, doors, chests and enemies. So the
// dice that they share never hang on what one of them owns or has seen before.

// A floor has all of its rooms, turns, prisoners and shopkeepers again, also for somebody who comes from other floors than the rest
function NovaOpenFloor_Begin(level_index) {
    global.NovaOpenGame.tries = array_create(256, 0);
    random_set_seed(NovaRandom_Mix(beyond_open_info(NovaOpenField.Run), level_index));
    NovaRandom_RenewBags();
    global.ShopkeeperJustin = false;
    DungeonSeq_Init(global.UserIndex);
}

// Each room has dice of its own, so nothing in it can move the next one. One in which its things found no place is made again with others
function NovaOpenFloor_Room(level_index, room_index) {
    var game = global.NovaOpenGame;
    if (game == undefined) return;
    random_set_seed(NovaRandom_Mix(beyond_open_info(NovaOpenField.Run), level_index * 256 + room_index + 14, ++game.tries[room_index]));
}

// What somebody finds hangs on their own bag: no shop offers a sword to whoever has the best one. Such a choice takes one number of the shared dice and
// then rolls others. Afterwards those of the floor go on in the same place for everybody
function NovaOpenFloor_Aside() {
    if (global.NovaOpenGame == undefined) return undefined;
    var seed = irandom(2147483646), dice = NovaDice_State();
    random_set_seed(seed);
    return dice;
}

function NovaOpenFloor_Back(dice) { if (dice != undefined) NovaDice_PutBack(dice); }
