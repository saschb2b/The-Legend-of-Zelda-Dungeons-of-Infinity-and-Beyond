// Runs that were saved with 1.1.6, the original or ours, become runs of 1.2.1. Done when the menu loads the players.
// The numbers of the item classes, floors, characters and curses are the same in both.

#macro NovaUsersBackup "Users-before-1.2.1"

function NovaConvert_Users() {
    var converted = false;
    for (var i = 0; i < array_length(global.Users); i++) {
        var user = global.Users[i];
        if (!is_struct(user.SaveData) || !variable_struct_exists(user.SaveData, "Inventory_ItemData")) continue;
        try {
            user.SaveData = NovaConvert_Run(user.SaveData);
            converted = true;
        } catch (error) {
            // The menu says that this run cannot be continued (NovaSave_Complete)
            show_debug_message("Player " + string(i + 1) + ": the saved run could not be converted. " + string(error));
        }
        global.ItemData[ItemClass.Arrows].Type = ItemType.Inv_Stk;
        Inventory_InitData();
    }
    if (!converted) return;
    if (!file_exists(NovaUsersBackup)) file_copy(USERSFILE, NovaUsersBackup);
    User_Save();
}

function NovaConvert_Run(old) {
    var run = new User_SaveDataStruct();
    var names = variable_struct_get_names(run);
    for (var i = 0; i < array_length(names); i++) {
        if (variable_struct_exists(old, names[i])) variable_struct_set(run, names[i], variable_struct_get(old, names[i]));
    }

    var values = NovaConvert_Challenges(old);
    run.ChallengeOptions = array_create(ChallengeOptionCount, 0);
    run.Challenges = array_create(ChallengeCount, false);
    for (var i = 0; i < ChallengeOptionCount; i++) run.ChallengeOptions[i] = values[i];
    for (var i = 0; i < ChallengeCount; i++) run.Challenges[i] = values[ChallengeOptionCount + i] == 1;

    // The game's own functions fill the new bags, so they lie in global.Inventory for a moment
    Inventory_InitData();
    global.ItemData[ItemClass.Arrows].Type = NovaConvert_Owns(old, ItemClass.ArrowQuiver) ? ItemType.Pickup : ItemType.Inv_Stk;
    NovaConvert_Bags(old, values);
    NovaConvert_Items(old);
    run.Inventory = global.Inventory;

    run.ItemData = StructCopy(global.ItemData);
    for (var i = 0; i < min(ItemClasses, array_length(old.ItemData)); i++) run.ItemData[i].LimitCount = old.ItemData[i].LimitCount;

    run.GameVersion = VERSION;
    return run;
}

// Our versions had the challenges of 1.2.1 already. The original had seven others, for which the nearest ones stand in
function NovaConvert_Challenges(old) {
    var values = NovaChallenges_None();
    if (variable_struct_exists(old, "NovaChallengeOptions")) {
        for (var i = 0; i < min(NovaChallengeCount, array_length(old.NovaChallengeOptions)); i++) values[i] = old.NovaChallengeOptions[i];
    }
    var flags = old.Challenges;
    if (is_array(flags) && array_length(flags) == 7) {
        if (flags[0]) values[ChallengeOption.HeartsMax] = 3;
        if (flags[2]) values[ChallengeOption.Enemies] = max(values[ChallengeOption.Enemies], 1); // tougher enemies
        if (flags[3]) values[ChallengeOptionCount + Challenges.NoMap] = 1;
        if (flags[4]) values[ChallengeOption.Darkness] = ChallengeOption_Darkness.NoLights;
        if (flags[5]) values[ChallengeOption.ShopPrices] = 3; // no shops
        if (flags[6]) values[ChallengeOption.Curses] = max(values[ChallengeOption.Curses], 1);
    }
    return values;
}

function NovaConvert_Owns(old, item_class) {
    var items = old.Inventory_ItemData;
    if (item_class >= array_length(items) || !variable_struct_exists(items[item_class], "Owns")) return false;
    var owns = items[item_class].Owns;
    return is_array(owns) ? owns[0] : owns;
}

function NovaConvert_Version(old) { return variable_struct_exists(old, "NovaInventoryVersion") ? old.NovaInventoryVersion : 0; }

// Quartz, Amethyst, Citrine, Turquoise, Jade, Diamond, Ruby, Sapphire, Opal, and Topaz, which ours had last
function NovaConvert_Gem(index) {
    var gems = [Gem.Quartz, Gem.Amethyst, Gem.Citrine, Gem.Turquoise, Gem.Jade, Gem.Diamond, Gem.Ruby, Gem.Sapphire, Gem.Opal, Gem.Topaz];
    return index >= 0 && index < array_length(gems) ? gems[index] : index;
}

// Room in the main bag, and the bags for single kinds of items
function NovaConvert_Bags(old, values) {
    var main = global.Inventory.Bags[InventoryBag.Main];

    // The original's bag grew twice, by three and by two. In ours every slot was found on its own
    var found = old.Inventory_ItemData[2].Index;
    if (NovaConvert_Version(old) == 0) {
        var steps = [0, 3, 5];
        found = steps[clamp(found, 0, 2)];
        if (found == 0 && old.BonusItem == StartingGear.Inventory) found = 1;
    }
    var open = clamp(5 - values[ChallengeOption.Inventory] + found, 2, main.Columns * 2);
    for (var i = 0; i < open; i++) main.Slots[main.Columns + i].Locked = false;

    var classes = [ItemClass.FoodBag, ItemClass.BombBag, ItemClass.PendantBag, ItemClass.GemBag];
    for (var i = 0; i < array_length(classes); i++) {
        if (!NovaConvert_Owns(old, classes[i])) continue;
        global.Inventory.ItemData[classes[i]].Owns[0] = true;
        global.Inventory.Bags[ItemClassToInventoryBag(classes[i])].Owns = true;
        NovaConvert_Place(classes[i], 0, 0);
    }
}

function NovaConvert_Items(old) {
    var items = old.Inventory_ItemData;
    var slots = old.Inventory;
    var data = global.Inventory.ItemData;

    // Numbers, and what is owned
    for (var i = 0; i < min(ItemClasses, array_length(items)); i++) {
        if (i != ItemClass.BagSlot && i != ItemClass.Lamp) NovaConvert_Fields(items[i], data[i], i == ItemClass.Gem);
    }

    // What lies in the bags
    var hand = old.Inventory_SlotIndexEquiped;
    var lamp = -1;
    for (var i = 0; i < array_length(slots); i++) {
        var item_class = slots[i].ItemClass;
        var index = slots[i].ItemIndex;
        var amount = slots[i].Amount;
        if (item_class < 0) continue;
        if (item_class == 51) { // the candle, now the first lamp
            item_class = ItemClass.Lamp;
            index = 0;
        } else if (item_class == ItemClass.Lamp) index = 1;
        else if (item_class == ItemClass.Gem) index = NovaConvert_Gem(index);
        else if (item_class == ItemClass.BombBag) { // the bag itself was used, now its bombs are
            item_class = ItemClass.Bombs;
            index = 0;
            amount = data[ItemClass.Bombs].Amount[0];
            if (amount <= 0) continue;
        } else if (ItemClassToInventoryBag(item_class) != -1) continue;
        if (item_class == ItemClass.Lamp) lamp = max(lamp, index);
        var place = NovaConvert_Place(item_class, index, amount);
        if (i == hand) global.Inventory.SlotEquiped = place;
    }

    // The tunic at the start and the candle were no items at first
    if (Inventory_FindItem(ItemClass.Tunic)[0] == -1) NovaConvert_Place(ItemClass.Tunic, max(0, data[ItemClass.Tunic].Index), 0);
    if (lamp == -1 && NovaConvert_Version(old) < 2) {
        lamp = 0;
        NovaConvert_Place(ItemClass.Lamp, lamp, 0);
    }
    data[ItemClass.Tunic].Owns = true;
    data[ItemClass.Tunic].Index = max(0, data[ItemClass.Tunic].Index);
    data[ItemClass.Lamp].Owns = lamp >= 0;
    data[ItemClass.Lamp].Index = lamp;

    Inventory_CountStackItems();
}

function NovaConvert_Fields(from, to, gems) {
    var names = ["Amount", "Owns", "Index"];
    for (var i = 0; i < array_length(names); i++) {
        if (!variable_struct_exists(from, names[i])) continue;
        var value = variable_struct_get(from, names[i]);
        if (is_array(value)) {
            var target = variable_struct_exists(to, names[i]) ? variable_struct_get(to, names[i]) : array_create(array_length(value), 0);
            for (var j = 0; j < array_length(value); j++) target[gems ? NovaConvert_Gem(j) : j] = value[j];
            value = target;
        } else if (gems && names[i] == "Index") value = NovaConvert_Gem(value);
        variable_struct_set(to, names[i], value);
    }
}

// Puts an item where the game would put it, and behind the main bag if there is no room
function NovaConvert_Place(item_class, index, amount) {
    var place = Inventory_FindAvailableSlot(item_class, index);
    if (place[1] == -1) place = [InventoryBag.Main, NovaInventory_AddSlot()];
    var slot = global.Inventory.Bags[place[0]].Slots[place[1]];
    var type = global.ItemData[item_class].Type;
    if (type == ItemType.Inv_Stk || type == ItemType.Inv_NoStk) amount = max(1, amount); // potions had 0
    if (slot.ItemClass == item_class) amount += slot.Amount;
    slot.ItemClass = item_class;
    slot.ItemIndex = index;
    slot.Amount = max(0, amount);
    return place;
}
