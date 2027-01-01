// No file of players ends the game: not one that is cut off or empty, not one of another version, and none that something else has written.
// Whatever is of another kind than in a new player is as in a new player afterwards. A run is never changed, because a later version may
// have made it: one that has not the shape of ours stays in the file as it is, and the menu says that it cannot go on.

global.NovaStrangeRuns = []; // those of the file that was read last

// The players of the file, or -1 if there are none in it. A program that was ended while it saved has left them under the other name
function NovaUsers_Read() {
    var found = NovaArchive_Read(USERSFILE, XZIPFILE_USERS);
    if (found == -1) return -1;
    var users = -1;
    try {
        users = json_parse(buffer_read(found, buffer_string));
    } catch (_problem) {
        users = -1;
    }
    buffer_delete(found);
    if (!is_array(users) || array_length(users) == 0) return -1;
    global.NovaStrangeRuns = [];
    for (var i = 0; i < array_length(users); i++) {
        users[i] = NovaUser_Mend(users[i]);
        User_AddMissing(users[i]);
        if (is_struct(users[i].SaveData) && !NovaRun_Fits(users[i].SaveData)) array_push(global.NovaStrangeRuns, users[i].SaveData);
    }
    while (array_length(users) < global.MaxUsers) array_push(users, new User_Create());
    return users;
}

function NovaUsers_FindInterrupted() {
    if (!file_exists(USERSFILE) && file_exists("Users_Temp")) file_rename("Users_Temp", USERSFILE);
}

function NovaUser_Mend(user) {
    var fresh = new User_Create();
    if (!is_struct(user)) return fresh;
    if (!is_struct(user[$ "SaveData"])) user.SaveData = -1;
    if (!is_string(user[$ "Name"])) user.Name = is_struct(user.SaveData) ? "Link" : "";
    var lists = ["Prefs", "Stats"];
    for (var i = 0; i < array_length(lists); i++) {
        var now = user[$ lists[i]];
        var other = fresh[$ lists[i]];
        if (!is_array(now)) user[$ lists[i]] = other;
        else for (var j = 0; j < min(array_length(now), array_length(other)); j++) if (!NovaShape_IsNumber(now[j])) now[j] = other[j];
    }
    lists = ["UsedFortuneTellerReadings", "UsedCatacombGraveHeadings"];
    for (var i = 0; i < array_length(lists); i++) if (!NovaShape_IsList(user[$ lists[i]], 0, 9999)) user[$ lists[i]] = [];
    lists = ["InputProfile_Gamepad", "InputProfile_Keyboard"];
    for (var i = 0; i < array_length(lists); i++) if (!NovaUser_HasButtons(user[$ lists[i]])) user[$ lists[i]] = fresh[$ lists[i]];
    NovaUser_MendOrder(user, fresh);
    return user;
}

// Every verb has a list of buttons, and each of them says which. One that has none says so with {}, the list itself is never empty
function NovaUser_HasButtons(profile) {
    if (!is_struct(profile)) return false;
    var verbs = variable_struct_get_names(profile);
    for (var i = 0; i < array_length(verbs); i++) {
        var buttons = profile[$ verbs[i]];
        if (!is_array(buttons) || array_length(buttons) == 0) return false;
        for (var j = 0; j < array_length(buttons); j++) if (!is_struct(buttons[j])) return false;
    }
    return true;
}

// In which order this player meets the plans of the dungeons. Somebody without a name has none yet
function NovaUser_MendOrder(user, fresh) {
    if (!is_array(user[$ "DungeonSeq"]) || array_length(user.DungeonSeq) != array_length(fresh.DungeonSeq)) user.DungeonSeq = fresh.DungeonSeq;
    if (!NovaShape_IsList(user[$ "DungeonSeqIndex"], 0, 9999) || array_length(user.DungeonSeqIndex) != array_length(fresh.DungeonSeqIndex)) user.DungeonSeqIndex = fresh.DungeonSeqIndex;
    if (user.Name == "") return;
    for (var i = 0; i < array_length(user.DungeonSeq); i++) {
        var plans = user.DungeonSeq[i];
        if (NovaShape_IsList(plans, 0, 9999) && array_length(plans) > 0 && user.DungeonSeqIndex[i] <= array_length(plans)) continue;
        user.DungeonSeq[i] = array_create_sequence_shuffled(0, array_length(global.Templates_Dungeon[i]) - 1);
        user.DungeonSeqIndex[i] = 0;
    }
}

// Whether this version can go on with it. `last` is the last floor on which one can be saved: only the stairs do that behind the last tent (NovaStairs.gml)
function NovaRun_Fits(save, last = DungeonLevel.Aghanim1, first = DungeonLevel.Castle) {
    var run = new User_SaveDataStruct();
    run.ItemData = global.ItemData;
    // Arrows are another kind of thing as long as somebody has a quiver. A run always begins without one
    var arrows = global.ItemData[ItemClass.Arrows].Type;
    global.ItemData[ItemClass.Arrows].Type = ItemType.Inv_Stk;
    run.Inventory = new Inventory_Init();
    global.ItemData[ItemClass.Arrows].Type = arrows;
    run.ChallengeOptions = array_create(ChallengeOptionCount, 0);
    run.Challenges = array_create(ChallengeCount, false);
    if (!NovaShape_Fits(save, run)) return false;

    if (!NovaShape_IsWhole(save.Level, first, last) || !NovaShape_IsWhole(save.LinkCharacterIndex, 0, LinkCharacters - 1)
        || !NovaShape_IsWhole(save.BonusItem, 0, GearItems - 1) || !NovaShape_IsList(save.ChallengeOptions, 0, 3)
        || !NovaShape_IsWhole(save.CurseEffect, 0, EnumCount_CurseEffects - 1) || !NovaShape_IsWhole(save.CurseTask, 0, EnumCount_CurseTasks - 1)
        || !NovaShape_IsWhole(save.CurseTaskItem, -1, ItemClasses - 1) || !NovaRandom_Fits(save[$ "NovaRandom"])) return false;
    for (var i = 0; i < ItemClasses; i++) if (i != ItemClass.Arrows && save.ItemData[i].Type != global.ItemData[i].Type) return false;
    return NovaRun_HasBags(save.Inventory, run.Inventory);
}

function NovaRun_HasBags(bags, ours) {
    for (var i = 0; i < Inventory_Bags; i++) {
        var bag = bags.Bags[i];
        if (bag.Rows != ours.Bags[i].Rows || bag.Columns != ours.Bags[i].Columns || bag.SlotCount != ours.Bags[i].SlotCount) return false;
        for (var j = 0; j < bag.SlotCount; j++) {
            var slot = bag.Slots[j];
            if (!NovaShape_IsWhole(slot.ItemClass, -1, ItemClasses - 1) || !NovaShape_IsNumber(slot.Amount, 0, 9999)) return false;
            if (!NovaShape_IsWhole(slot.ItemIndex, -1, slot.ItemClass < 0 ? 9999 : NovaItem_Kinds(slot.ItemClass) - 1)) return false;
            // A stack counts its items by this index. Only an empty slot can have no index for a stack.
            if (slot.ItemIndex < 0 && slot.ItemClass >= 0 && global.ItemData[slot.ItemClass].Type == ItemType.Inv_Stk) return false;
        }
    }
    for (var i = 0; i < ItemClasses; i++) {
        var item = bags.ItemData[i];
        if (variable_struct_exists(item, "Index") && !NovaShape_IsWhole(item.Index, -1, NovaItem_Kinds(i) - 1)) return false;
        var amount = item[$ "Amount"];
        if (amount != undefined && !(is_array(amount) ? NovaShape_IsList(amount, 0, 999999) : NovaShape_IsNumber(amount, 0, 999999))) return false;
    }
    if (!NovaShape_IsNumber(bags.ItemData[ItemClass.HeartPiece].Amount, 1, 99) || !NovaShape_IsNumber(bags.ItemData[ItemClass.Heart].Amount, 0, 99)) return false;
    return NovaRun_HasSlot(bags, bags.SlotSelected) && (bags.SlotEquiped[0] == -1 || bags.SlotEquiped[1] == -1 || NovaRun_HasSlot(bags, bags.SlotEquiped));
}

function NovaRun_HasSlot(bags, place) {
    return NovaShape_IsWhole(place[0], 0, Inventory_Bags - 1) && NovaShape_IsWhole(place[1], 0, bags.Bags[place[0]].SlotCount - 1);
}

function NovaItem_Kinds(item_class) { return sprite_get_number(object_get_sprite(ObjIndexFromItemClass(item_class))); }

// The same kind of value with at least the same parts
function NovaShape_Fits(value, model) {
    if (is_struct(model)) {
        if (!is_struct(value)) return false;
        var names = variable_struct_get_names(model);
        for (var i = 0; i < array_length(names); i++) if (!NovaShape_Fits(value[$ names[i]], model[$ names[i]])) return false;
        return true;
    }
    if (is_array(model)) {
        if (!is_array(value) || array_length(value) != array_length(model)) return false;
        for (var i = 0; i < array_length(model); i++) if (!NovaShape_Fits(value[i], model[i])) return false;
        return true;
    }
    return is_string(model) ? is_string(value) : NovaShape_IsNumber(value);
}

function NovaShape_IsNumber(value, least = -infinity, most = infinity) {
    return is_numeric(value) && !is_nan(value) && !is_infinity(value) && value >= least && value <= most;
}

function NovaShape_IsWhole(value, least, most) { return NovaShape_IsNumber(value, least, most) && value == floor(value); }

function NovaShape_IsList(value, least, most) {
    if (!is_array(value)) return false;
    for (var i = 0; i < array_length(value); i++) if (!NovaShape_IsWhole(value[i], least, most)) return false;
    return true;
}

// The best scores of the arcade lie in the same file
function NovaScores_Fresh() {
    var scores = array_create(8);
    scores[ArcadeGame.Pitfall] = 5000;
    scores[ArcadeGame.Zerberk] = 3000;
    scores[ArcadeGame.SporkInvaders] = 100;
    return scores;
}

function NovaScores_Read() {
    var fresh = NovaScores_Fresh();
    var found = NovaArchive_Read(USERSFILE, XZIPFILE_ARCADES);
    if (found == -1) return fresh;
    var scores = -1;
    try {
        scores = json_parse(buffer_read(found, buffer_string));
    } catch (_problem) {
        scores = -1;
    }
    buffer_delete(found);
    if (!is_array(scores)) return fresh;
    for (var i = 0; i < array_length(fresh); i++) if (i >= array_length(scores) || !NovaShape_IsNumber(scores[i], 0)) scores[i] = fresh[i];
    return scores;
}
