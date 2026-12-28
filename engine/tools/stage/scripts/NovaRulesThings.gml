// What the laboratory (NovaRules.gml) counts of things: what each is and costs, where it goes in the bag, and what gems, chests, enemies and machines give.
// The game's own functions decide here too. Whatever is chance begins with a seed, so the same table comes out every time.

function NovaRules_Class(word) {
    for (var i = 0; i < ItemClasses; i++) if (ObjIndexFromItemClass(i) >= 0 && object_get_name(ObjIndexFromItemClass(i)) == "oItem_" + word) return i;
    throw "there is no " + word;
}
function NovaRules_Word(thing) { return thing < 0 ? "nothing" : string_replace(object_get_name(ObjIndexFromItemClass(thing)), "oItem_", ""); }
// How many different ones there are of it
function NovaRules_Sorts(thing) {
    var type = global.ItemData[thing].Type;
    return type == ItemType.Pickup ? 1 : sprite_get_number(object_get_sprite(ObjIndexFromItemClass(thing)));
}
// A bag as a new adventure begins with it
function NovaRules_Begin(gear = StartingGear.None) {
    Inventory_ClearAll();
    for (var thing = 0; thing < ItemClasses; thing++) {
        var kept = global.Inventory.ItemData[thing], type = global.ItemData[thing].Type;
        if (type == ItemType.Inv_Upg) { kept.Index = kept.Index_Min; kept.Owns = false; }
        else if (type == ItemType.Inv_Bool || type == ItemType.Inv_Chrg) for (var i = 0; i < array_length(kept.Owns); i++) kept.Owns[i] = false;
    }
    global.StartingGear = gear;
    global.Swordless = false;
    global.Cursed = false;
    ds_grid_resize(global.NonDuplicatableItemsThatExist, 2, 0);
    Link_SetStartingItems();
    global.Inventory.ItemData[ItemClass.Heart].Amount = global.Inventory.ItemData[ItemClass.HeartPiece].Amount;
}
function NovaRules_Places() {
    var free = 0, slots = global.Inventory.Bags[InventoryBag.Main].Slots;
    for (var i = 0; i < array_length(slots); i++) free += !slots[i].Ignore && !slots[i].Locked;
    return free;
}
// All that he carries: "gear: Sword 1, Tunic 1; main: Orb 1 x10"
function NovaRules_Carries() {
    var names = ["gear", "food", "bombs", "pendants", "gems", "main"], text = "";
    for (var i = 0; i < Inventory_Bags; i++) {
        var slots = global.Inventory.Bags[i].Slots, held = "";
        for (var j = 0; j < array_length(slots); j++) {
            if (slots[j].ItemClass < 0) continue;
            held += (held == "" ? "" : ", ") + NovaRules_Word(slots[j].ItemClass) + " " + string(slots[j].ItemIndex + 1) + (slots[j].Amount > 1 ? " x" + string(slots[j].Amount) : "");
        }
        if (held != "") text += (text == "" ? "" : "; ") + names[i] + ": " + held;
    }
    return text == "" ? "nothing" : text;
}
// Puts one after the other into the bag, each as [class, index, amount], and says where they are then
function NovaRules_Puts(things) {
    var text = [];
    for (var i = 0; i < array_length(things); i++) array_push(text, NovaRules_Word(things[i][0]) + " " + NovaRules_Put(things[i][0], things[i][1], array_length(things[i]) > 2 ? things[i][2] : 1));
    return NovaRules_Row(text);
}
// Puts it into the bag and says where it is then: "food 1", or that there is no place
function NovaRules_Put(thing, index, amount = 1) {
    var names = ["gear", "food", "bombs", "pendants", "gems", "main"];
    if (!Item_Get(thing, index, amount)) return "no place";
    var at = Inventory_FindItem(thing, index);
    if (at[0] < 0) return global.ItemData[thing].Type == ItemType.Pickup ? "taken at once" : "not better than what he has";
    var first = at[0] == InventoryBag.Main ? global.Inventory.Bags[InventoryBag.Main].Columns : 0, count = global.Inventory.Bags[at[0]].Slots[at[1]].Amount;
    if (at[1] < first) return "in the row of the bags";
    return names[at[0]] + " " + string(at[1] - first + 1) + (count > 1 ? " x" + string(count) : "");
}
function NovaRules_Row(things) {
    var text = "";
    for (var i = 0; i < array_length(things); i++) text += (i == 0 ? "" : ", ") + things[i];
    return text;
}
// "12 Rupee, 3 Heart", the most often first
function NovaRules_Counts(counts) {
    var names = variable_struct_get_names(counts), text = "";
    array_sort(names, true);
    while (array_length(names) > 0) {
        var most = 0;
        for (var i = 1; i < array_length(names); i++) if (counts[$ names[i]] > counts[$ names[most]]) most = i;
        text += (text == "" ? "" : ", ") + string(counts[$ names[most]]) + " " + names[most];
        array_delete(names, most, 1);
    }
    return text == "" ? "nothing" : text;
}
function NovaRules_Add(counts, name, by = 1) { counts[$ name] = (variable_struct_exists(counts, name) ? counts[$ name] : 0) + by; }

// ---- What there is
function NovaRules_Items() {
    var types = ["is taken at once", "one of each", "the better one stays", "on a pile", "with charges", "a place for each"];
    NovaRules_Begin();
    for (var thing = 0; thing < ItemClasses; thing++) {
        var about = global.ItemData[thing], word = NovaRules_Word(thing), sorts = 0, text = "";
        if (!is_struct(about)) continue;
        sorts = NovaRules_Sorts(thing);
        text = types[about.Type] + (about.CanEquip ? ", in the hand" : "") + (about.CanUse ? ", used from the bag" : "") + (about.CanDrop ? ", can be dropped" : ", cannot be dropped");
        if (about.Type == ItemType.Inv_Stk || thing == ItemClass.Rod) {
            text += ", at most ";
            for (var i = 0; i < (thing == ItemClass.Rod ? sorts : 1); i++) text += (i == 0 ? "" : " ") + string(Inventory_MaxAmount(thing, i));
        }
        NovaRules_Tell(word + ", " + string(sorts) + (sorts == 1 ? " kind" : " kinds"), text);
        for (var i = 0; i < sorts; i++) {
            var amount = thing == ItemClass.Arrows || thing == ItemClass.Bombs ? 10 : 1, least = infinity, most = 0;
            for (var seed = 1; seed <= 200; seed++) {
                random_set_seed(seed);
                var price = Item_Price(thing, i, amount);
                least = min(least, price);
                most = max(most, price);
            }
            NovaRules_Tell("price of " + word + " " + string(i + 1) + (amount > 1 ? ", " + string(amount) + " of them" : ""), string(least) + (most > least ? " to " + string(most) : ""));
        }
    }
    global.Inventory.ItemData[ItemClass.ArrowQuiver].Owns[0] = true;
    global.Inventory.ItemData[ItemClass.BombBag].Owns[0] = true;
    NovaRules_Tell("at most with the quiver and the bag for bombs, arrows and bombs", string(Inventory_MaxAmount(ItemClass.Arrows)) + ", " + string(Inventory_MaxAmount(ItemClass.Bombs)));
    var foods = [];
    for (var i = 0; i < NovaRules_Sorts(ItemClass.Food); i++) array_push(foods, string(FoodHearts(i)));
    NovaRules_Tell("hearts of each food", NovaRules_Row(foods));
    NovaRules_Uses();
}
// What it does to somebody with 1 of 16 hearts and 32 of 64 magic
function NovaRules_Uses() {
    var things = [[ItemClass.Pop, 1], [ItemClass.MagicLarge, 1], [ItemClass.Potion, 5], [ItemClass.Ring, 4]], items = global.Inventory.ItemData;
    for (var i = 0; i < array_length(things); i++) for (var j = 0; j < things[i][1]; j++) for (var pendant = -1; pendant < 2; pendant++) {
        if (pendant >= 0 && things[i][0] == ItemClass.MagicLarge) continue;
        NovaRules_Begin();
        repeat (3) AddInventorySlot();
        items[ItemClass.HeartPiece].Amount = 16;
        items[ItemClass.Heart].Amount = 1;
        items[ItemClass.Magic].Amount = 32;
        if (pendant >= 0) Inventory_Add(ItemClass.Pendant, pendant);
        Item_Get(things[i][0], j, 1);
        oHUD.AddRupees = 0;
        var done = Inventory_UseItem(Inventory_FindItem(things[i][0], j), false), left = Inventory_FindItem(things[i][0], j);
        NovaRules_Tell("use of " + NovaRules_Word(things[i][0]) + " " + string(j + 1) + (pendant < 0 ? "" : " with the pendant of " + ["Health", "Magic", "Protection", "Revival", "Direction", "Secrets", "Immunity", "Wealth"][pendant]), !done ? "nothing"
            : "hearts " + NovaRules_Number(items[ItemClass.Heart].Amount - 1) + ", magic " + NovaRules_Number(items[ItemClass.Magic].Amount - 32) + ", rupees " + NovaRules_Number(oHUD.AddRupees)
            + ", bombs " + string(items[ItemClass.Bombs].Amount[0]) + ", arrows " + string(items[ItemClass.Arrows].Amount[0]) + (left[0] < 0 ? ", it is gone" : ", it stays"));
        with (oDialogueBox) instance_destroy(id, false);
        global.DB_Inst = noone;
        global.Paused = false;
    }
    // With room for what it makes and without
    var rings = [[Ring.Bombs, ItemClass.BombBag, ItemClass.Bombs], [Ring.Arrows, ItemClass.ArrowQuiver, ItemClass.Arrows]], ways = ["the bag for it", "the bag for it, which is full", "as many as he can carry", "a full bag"];
    for (var i = 0; i < 2; i++) for (var way = 0; way < 4; way++) {
        var made = rings[i][2], before_him = 0;
        NovaRules_Begin();
        items[ItemClass.Magic].Amount = 32;
        Item_Get(ItemClass.Ring, rings[i][0]);
        if (way < 2) Item_Get(rings[i][1]);
        if (way == 1 || way == 2) Item_Get(made, 0, Inventory_MaxAmount(made));
        if (way == 3) for (var food = 0; food < 4; food++) Item_Get(ItemClass.Food, food);
        var had = items[made].Amount[0];
        Inventory_UseItem(Inventory_FindItem(ItemClass.Ring, rings[i][0]), false);
        with (oItem) if (!array_contains(global.NovaRules.stays, id)) { before_him++; instance_destroy(id, false); }
        NovaRules_Tell("use of Ring " + string(rings[i][0] + 1) + " with " + ways[way], string(items[made].Amount[0] - had) + " more in the bag, " + string(before_him) + " on the ground, magic " + NovaRules_Number(items[ItemClass.Magic].Amount - 32));
    }
    NovaRules_Wastes();
    NovaRules_Begin();
    oHUD.AddRupees = 0;
    oHUD.AddHealth = 0;
    oHUD.AddMagic = 0;
}
// What he can use up and get nothing for it: the thing is gone, or magic is, and he has no heart, magic, rupee, bomb or arrow more. Asked when he needs
// all of them, when he has all he can have, which is 200 rupees here, and when only his hearts or only his magic are full
function NovaRules_Wastes() {
    var things = [[ItemClass.Food, NovaRules_Sorts(ItemClass.Food)], [ItemClass.Pop, 1], [ItemClass.MagicLarge, 1], [ItemClass.Potion, 5], [ItemClass.Ring, 4]], items = global.Inventory.ItemData;
    var states = [["without a curse", -1], ["while rupees are worth nothing", CurseEffects.RupeesNoValue], ["while no magic can be won", CurseEffects.MagicNoValue], ["while no hearts can be won", CurseEffects.HealthNoValue]];
    var most = global.ChallengeOptions[ChallengeOption.MaxRupees];
    global.ChallengeOptions[ChallengeOption.MaxRupees] = 3;
    for (var s = 0; s < 4; s++) {
        var wasted = [];
        for (var i = 0; i < array_length(things); i++) for (var j = 0; j < things[i][1]; j++) for (var full = 0; full < 4; full++) {
            NovaRules_Begin();
            repeat (3) AddInventorySlot();
            items[ItemClass.HeartPiece].Amount = 16;
            items[ItemClass.Heart].Amount = full == 1 || full == 2 ? 16 : 1;
            items[ItemClass.Magic].Amount = full == 1 || full == 3 ? MAGICAMOUNT_MAX : 32;
            items[ItemClass.Rupee].Amount = full == 1 ? ChallengeMax_Rupees : 0;
            if (full == 1) { Item_Get(ItemClass.Bombs, 0, Inventory_MaxAmount(ItemClass.Bombs)); Item_Get(ItemClass.Arrows, 0, Inventory_MaxAmount(ItemClass.Arrows)); }
            Item_Get(things[i][0], j, 1);
            oHUD.AddRupees = 0;
            global.Cursed = states[s][1] >= 0;
            if (global.Cursed) { global.CurseEffect = states[s][1]; global.CurseTask = CurseTasks.Kill; }
            var has = NovaRules_Gains();
            Inventory_UseItem(Inventory_FindItem(things[i][0], j), false);
            var got = instance_exists(oDialogueBox), had = has, magic = items[ItemClass.Magic].Amount;  // the antidote tells that the curse is gone
            has = NovaRules_Gains();
            for (var k = 0; k < array_length(has); k++) got |= has[k] > had[k];
            if (!got && (Inventory_FindItem(things[i][0], j)[0] < 0 || magic < had[1])) array_push(wasted, NovaRules_Word(things[i][0]) + " " + string(j + 1) + ["", " when he has all he can have", " with full hearts", " with full magic"][full]);
            with (oItem) if (!array_contains(global.NovaRules.stays, id)) instance_destroy(id, false);
            with (oDialogueBox) instance_destroy(id, false);
            global.DB_Inst = noone;
            global.Paused = false;
        }
        NovaRules_Tell("used up for nothing " + states[s][0], array_length(wasted) == 0 ? "nothing" : NovaRules_Row(wasted));
    }
    global.Cursed = false;
    global.ChallengeOptions[ChallengeOption.MaxRupees] = most;
}
// Hearts, magic, rupees with those that still run into the purse, bombs, arrows
function NovaRules_Gains() {
    var items = global.Inventory.ItemData;
    return [items[ItemClass.Heart].Amount, items[ItemClass.Magic].Amount, min(items[ItemClass.Rupee].Amount + oHUD.AddRupees, ChallengeMax_Rupees), items[ItemClass.Bombs].Amount[0], items[ItemClass.Arrows].Amount[0]];
}

// ---- The bag
function NovaRules_Bag() {
    var gears = ["nothing", "Rupees", "a place", "a heart", "a shield", "a rod", "orbs", "an antidote"], items = global.Inventory.ItemData;
    for (var gear = 0; gear < GearItems; gear++) {
        NovaRules_Begin(gear);
        NovaRules_Tell("a new adventure with " + gears[gear] + " more", string(NovaRules_Places()) + " places, " + string(items[ItemClass.HeartPiece].Amount) + " hearts, "
            + string(items[ItemClass.Magic].Amount) + " magic, " + string(items[ItemClass.Rupee].Amount) + " rupees, " + NovaRules_Carries());
    }
    NovaRules_Begin();
    repeat (20) Item_Get(ItemClass.BagSlot);
    NovaRules_Tell("the most places", string(NovaRules_Places()));

    NovaRules_Begin();
    NovaRules_Tell("six foods without a bag for them, and one more of the first", NovaRules_Puts([[ItemClass.Food, 0], [ItemClass.Food, 1], [ItemClass.Food, 2], [ItemClass.Food, 3], [ItemClass.Food, 4], [ItemClass.Food, 5], [ItemClass.Food, 0]]));
    NovaRules_Tell("the bag is full, and then", NovaRules_Puts([[ItemClass.Bombs, 0], [ItemClass.Potion, 0], [ItemClass.Sword, 1], [ItemClass.Tunic, 1], [ItemClass.Lamp, 1], [ItemClass.HeartPiece, 0], [ItemClass.BagSlot, 0], [ItemClass.Bombs, 0]]));
    NovaRules_Tell("the bag was full: what he has then", NovaRules_Carries());
    var bags = [[ItemClass.FoodBag, ItemClass.Food, 5], [ItemClass.PendantBag, ItemClass.Pendant, 5], [ItemClass.GemBag, ItemClass.Gem, 8]];
    for (var i = 0; i < 3; i++) {
        var things = [[bags[i][0], 0]];
        for (var j = 0; j < bags[i][2]; j++) array_push(things, [bags[i][1], j]);
        NovaRules_Begin();
        NovaRules_Tell("a bag first, and then " + string(bags[i][2]) + " kinds of " + NovaRules_Word(bags[i][1]), NovaRules_Puts(things));
    }
    NovaRules_Begin();
    NovaRules_Tell("every bag first, and then", NovaRules_Puts([[ItemClass.ArrowQuiver, 0], [ItemClass.BombBag, 0], [ItemClass.FoodBag, 0], [ItemClass.PendantBag, 0], [ItemClass.GemBag, 0], [ItemClass.Arrows, 0, 90], [ItemClass.Bombs, 0, 90],
        [ItemClass.Potion, Potion.Milk], [ItemClass.Potion, Potion.Magic], [ItemClass.Kinstone, 0], [ItemClass.WishStone, 0], [ItemClass.Pop, 0]]) + "; " + string(items[ItemClass.Arrows].Amount[0]) + " arrows");
    NovaRules_Begin();
    NovaRules_Tell("arrows and bombs without a bag, and once more", NovaRules_Puts([[ItemClass.Arrows, 0, 30], [ItemClass.Bombs, 0, 5], [ItemClass.Arrows, 0, 30], [ItemClass.Bombs, 0, 5], [ItemClass.Arrows, 0, 1], [ItemClass.Bombs, 0, 1]]));
    NovaRules_Begin();
    NovaRules_Tell("four foods first and the bag for them after", NovaRules_Puts([[ItemClass.Food, 0], [ItemClass.Food, 1], [ItemClass.Food, 2], [ItemClass.Food, 3], [ItemClass.FoodBag, 0]]) + "; " + NovaRules_Carries());
    NovaRules_Begin();
    NovaRules_Tell("a potion twice, a rod twice", NovaRules_Puts([[ItemClass.Potion, 1], [ItemClass.Potion, 1], [ItemClass.Rod, 0, 5], [ItemClass.Rod, 0, 50]]) + "; " + NovaRules_Carries());
    NovaRules_Begin();
    NovaRules_Tell("the lamp in place of the candle, and then a candle", NovaRules_Puts([[ItemClass.Lamp, 1], [ItemClass.Lamp, 0]]) + "; " + NovaRules_Carries());
    NovaRules_Begin();
    NovaRules_Tell("the fourth sword and then the second", NovaRules_Puts([[ItemClass.Sword, 3], [ItemClass.Sword, 1]]) + "; " + NovaRules_Carries());
    NovaRules_Begin();
    repeat (30) Item_Consume(ItemClass.Key);
    NovaRules_Tell("the most keys", string(items[ItemClass.Key].Amount));
    NovaRules_Begin();
}

// All that belongs to an adventure
function NovaRules_Status() {
    var items = global.Inventory.ItemData, bonus = ["nothing", "rupees", "a place", "a heart", "a shield", "a rod", "orbs", "an antidote"];
    return string(NovaRules_Places()) + " places, " + NovaRules_Number(items[ItemClass.Heart].Amount) + " of " + string(items[ItemClass.HeartPiece].Amount) + " hearts, " + NovaRules_Number(items[ItemClass.Magic].Amount) + " magic, "
        + string(items[ItemClass.Rupee].Amount) + " rupees, " + string(items[ItemClass.Key].Amount) + " keys; " + NovaRules_Carries() + "; challenges " + string_join_ext(" ", global.ChallengeOptions) + " " + string_join_ext(" ", global.Challenges)
        + "; began with " + bonus[global.StartingGear] + (global.Swordless ? "; without a sword" : "") + (global.Cursed ? "; cursed" : "");
}
function NovaRules_Drop(thing) {
    for (var i = 0; i < Inventory_Bags; i++) for (var j = 0; j < array_length(global.Inventory.Bags[i].Slots); j++) {
        var slot = global.Inventory.Bags[i].Slots[j], place = Item_DropPos();
        if (slot.ItemClass != thing) continue;
        if (!global.ItemData[thing].CanDrop) throw NovaRules_Word(thing) + " cannot be dropped";
        ItemDrop(place[0], place[1], thing, slot.ItemIndex, slot.Amount, ItemFrom.Inventory).Get_ShowDialogue = false;
        Inventory_DeleteSlot([i, j]);
        Inventory_Update();
        return "dropped " + NovaRules_Word(thing);
    }
    throw "he has no " + NovaRules_Word(thing);
}
function NovaRules_Gives(thing) {
    var slot = Inventory_FindItem(thing), gift = slot[0] == -1 ? undefined : NovaPartyBags_Gift(slot);
    if (gift == undefined) return "cannot give " + NovaRules_Word(thing);
    return (NovaPartyBags_Give(slot, gift) ? "gives " : "his friend has no room for ") + NovaRules_Word(thing);
}
// Somebody else has played in between
function NovaRules_Load() {
    NovaChallenges_Apply(NovaChallenges_None());
    NovaRules_Begin(StartingGear.None);
    global.Users = NovaUsers_Read();
    User_LoadGame();
}

// ---- Things of a trial
// A counter before Link with one thing on it: `rules shop Potion 1 50`
function NovaRules_Shop(word, index, price) {
    var left = oLink.x - 32, top = oLink.y - 40, shop = instance_create_layer(left, top, "ObjsFloor_Upper", oShop, {RoomIndex: oLink.RoomIndex, ShopW: 64, ShopH: 24, ShopType: ShopTypes.Potions});
    var wall = WallObj_Create("Objs_Upper", left, top, 8, 2, NONE, 0, oShopWall);
    wall.ShopInst = shop;
    for (var i = 0; i < array_length(shop.Inventory); i++) instance_destroy(shop.Inventory[i], false);
    var thing = NovaRules_Thing(word, 0, -30, UPPER, index);
    with (thing) {
        From = ItemFrom.Shop;
        Price = price;
        Price_Max = 2 * price;
        Price_Modified = price;
        ShopItem = true;
        ShowValue = true;
        ShowPrice = true;
    }
    return "a shop with " + word;
}
// It lies there, in pixels from Link: `rules thing Heart 0 -20 1 0`, on the upper floor and one of its kind
function NovaRules_Thing(word, dx, dy, level, index = 0) {
    var thing = instance_create_layer(oLink.x + dx, oLink.y + dy, level == UPPER ? "Objs_Upper" : "Objs_Lower", ObjIndexFromItemClass(NovaRules_Class(word)), {From: ItemFrom.Pot, FloorLevel: level, RoomIndex: oLink.RoomIndex});
    with (thing) {
        FloorLevel = level;
        FloorLevelStr = GetFloorLevelString(level);
        if (Class != ItemClass.Fairy) Setup = false;  // she looks for the walls between which she flies
        Amount = 1;
        Item_SetIndex(index);
    }
    return thing;
}
// The ball of a soldier, as far out as it goes
function NovaRules_Circles() { SpinDist = SpinDistEnd; }
// The pond of the gems, in tiles from the middle of the room
function NovaRules_Pond(column, row, wide, high) {
    var place = global.Level.Rooms[global.CurrentRoomIndex];
    instance_create_layer(place.x + place.width / 2 + column * 8, place.y + place.height / 2 + row * 8, "ObjsFloor_Upper", oGemPondWater, {GID: TemplateObjGID.GemPond, W: wide * 8, H: high * 8, RoomIndex: oLink.RoomIndex});
    return "a pond";
}

// ---- Prices
function NovaRules_Prices() {
    var coupons = ["none", "blue", "silver", "gold", "green", "red", "pink"], things = [[ItemClass.Food, 7], [ItemClass.Pop, 0], [ItemClass.HeartPiece, 0], [ItemClass.MagicLarge, 0], [ItemClass.Potion, 0], [ItemClass.Potion, 1],
        [ItemClass.Potion, 2], [ItemClass.Potion, 3], [ItemClass.Potion, 4], [ItemClass.Treasure, 0], [ItemClass.Sword, 1]];
    var names = ["Blue", "Silver", "Gold", "Green", "Red", "Pink"], order = [Coupon.Blue, Coupon.Silver, Coupon.Gold, Coupon.Green, Coupon.Red, Coupon.Pink];
    for (var i = 0; i < 6; i++) {
        var text = [];
        NovaRules_Begin();
        Inventory_Add(ItemClass.Coupon, order[i]);
        global.Inventory.SlotEquiped = Inventory_FindItem(ItemClass.Coupon, order[i]);
        for (var j = 0; j < array_length(things); j++) array_push(text, NovaRules_Word(things[j][0]) + " " + string(things[j][1] + 1) + " " + string(Coupon_NewPrice(100, things[j][0], things[j][1])));
        NovaRules_Tell("something for 100 with the coupon " + names[i], NovaRules_Row(text));
    }
    NovaRules_Begin();
}

// ---- Gems
// What Zora brings for these two
function NovaRules_Zora(pair) {
    var gift = {name: "nothing", amount: 0}, zora = instance_create_layer(oLink.x, oLink.y - 40, "Objs_Upper", oZora, {GemCombo: pair, FloorLevel: UPPER, FloorLevelStr: "Upper"});
    with (zora) { event_perform(ev_alarm, 3); event_perform(ev_alarm, 4); }
    with (oItem) if (!array_contains(global.NovaRules.stays, id)) {
        gift = {name: NovaRules_Word(Class) + (Class == ItemClass.Food || Class == ItemClass.Pop || Class == ItemClass.Rupee ? "" : " " + string(Index + 1)), amount: Amount};
        instance_destroy(id, false);
    }
    with (oDialogueBox) instance_destroy(id, false);
    instance_destroy(zora, false);
    global.DB_Inst = noone;
    global.Paused = false;
    return gift;
}
function NovaRules_Gems() {
    var names = ["Quartz", "Topaz", "Turquoise", "Citrine", "Amethyst", "Jade", "Diamond", "Ruby", "Sapphire", "Opal"], pond = {GemsInWater: array_create(GemCount, 0)}, asked = 0, two = 0;
    for (var round_ = 0; round_ < 2; round_++) for (var i = 0; i < GemCount; i++) {
        var text = [];
        for (var j = 0; j <= i; j++) {
            var gives = {}, least = infinity, most = 0;
            for (var seed = 1; seed <= 20; seed++) {
                NovaRules_Begin();
                if (round_ == 1) NovaRules_Own();
                random_set_seed(seed);
                pond.GemsInWater[i]++;
                pond.GemsInWater[j]++;
                var pair = GetGemCombo(pond);
                asked++;
                if (pair[0] == i && pair[1] == j && GemsInPond(pond) == 0) two++;
                var gift = NovaRules_Zora(pair);
                NovaRules_Add(gives, gift.name);
                least = min(least, gift.amount);
                most = max(most, gift.amount);
            }
            array_push(text, names[j] + " " + NovaRules_Row(variable_struct_get_names(gives)) + " x" + string(least) + (most > least ? " to " + string(most) : ""));
        }
        NovaRules_Tell("two gems" + (round_ == 1 ? ", he has everything" : "") + ", " + names[i] + " and", NovaRules_Row(text));
    }
    NovaRules_Tell("two gems are gone from the pond with each of the pairs", string(two) + " of " + string(asked));
    NovaRules_Begin();
}
// He has one of each and the best of what gets better
function NovaRules_Own() {
    var items = global.Inventory.ItemData;
    repeat (20) AddInventorySlot();
    for (var thing = 0; thing < ItemClasses; thing++) {
        var type = global.ItemData[thing].Type;
        if (type == ItemType.Inv_Upg) items[thing].Index = items[thing].Index_Max;
        else if (type == ItemType.Inv_Bool || type == ItemType.Inv_Chrg) for (var i = 0; i < array_length(items[thing].Owns); i++) items[thing].Owns[i] = true;
    }
    items[ItemClass.HeartPiece].Amount = ChallengeMax_Hearts;
}

// ---- Challenges
// Which light he can find, and how often among 300 things from every place
function NovaRules_Lamps() {
    var names = ["pots", "simple pots", "chests", "large chests", "shops", "green kinstones", "blue kinstones", "red kinstones", "gold kinstones", "shops for weapons", "shops for treasures", "shops for magic", "shops for food", "the fairy's pond"], found = {}, limits = [];
    for (var i = 0; i < ItemClasses; i++) limits[i] = global.ItemData[i].LimitCount;
    NovaRules_Free();
    for (var from = 0; from < array_length(names); from++) for (var seed = 1; seed <= 300; seed++) {
        random_set_seed(seed);
        if (Probs_RandomItemClass(from) == ItemClass.Lamp) NovaRules_Add(found, names[from]);
    }
    for (var i = 0; i < ItemClasses; i++) global.ItemData[i].LimitCount = limits[i];
    if (NovaRules_Counts(found) == "nothing") return "none";
    var lamp = instance_create_layer(oLink.x, oLink.y - 40, "Objs_Upper", oItem_Lamp, {From: ItemFrom.Treasure}), name = Item_Name(ItemClass.Lamp, lamp.Index);
    instance_destroy(lamp, false);
    ds_grid_resize(global.NonDuplicatableItemsThatExist, 2, 0);  // as if it had never been there
    return "a" + (name == "Oil Lamp" ? "n " : " ") + name + " (" + NovaRules_Counts(found) + ")";
}
function NovaRules_Challenges() {
    var items = global.Inventory.ItemData, floor_number = global.Level.Index;
    for (var row = 0; row < NovaChallengeCount; row++) for (var value = 0; value < (row < ChallengeOptionCount ? 4 : 2); value++) {
        var values = NovaChallenges_None(), text = [];
        values[row] = value;
        NovaChallenges_Apply(values);
        NovaRules_Begin();
        switch (row) {
            case ChallengeOption.StartingHearts: array_push(text, string(items[ItemClass.HeartPiece].Amount) + " hearts at the start"); break;
            case ChallengeOption.HeartsMax:
                repeat (20) Item_Consume(ItemClass.HeartPiece);
                array_push(text, string(items[ItemClass.HeartPiece].Amount) + " hearts at most");
                if (!Item_Allowed(ItemClass.HeartPiece)) array_push(text, "no heart piece after that");
                break;
            case ChallengeOption.Defense:
                global.Level.Index = 13;
                repeat (5) {
                    if (Item_Allowed(ItemClass.Tunic)) Inventory_Add(ItemClass.Tunic, items[ItemClass.Tunic].Index + 1);
                    if (Item_Allowed(ItemClass.Shield)) Inventory_Add(ItemClass.Shield, items[ItemClass.Shield].Index + 1);
                }
                if (Item_Allowed(ItemClass.Gloves)) Inventory_Add(ItemClass.Gloves, 0);
                array_push(text, "a defence of " + string(DEFENSE()) + " at most");
                break;
            case ChallengeOption.Darkness:
                var dark = 0;
                for (var i = 0; i < 6; i++) {
                    global.Level.Index = [2, 5, 8, 9, 11, 12][i];
                    for (var seed = 1; seed <= 100; seed++) {
                        random_set_seed(seed);
                        dark += Lighting_GetRoomStatus(global.CurrentRoomIndex);
                    }
                }
                global.Level.Index = floor_number;
                array_push(text, string(dark) + " of 600 rooms are dark");
                var light = "he begins with a " + Item_Name(ItemClass.Lamp, items[ItemClass.Lamp].Index) + " and finds " + NovaRules_Lamps();
                light += ", for the gems of the lamp he gets " + NovaRules_Zora([8, 1]).name;
                NovaRules_Begin();
                Inventory_DeleteItemClass(ItemClass.Lamp);
                NovaRules_Tell("light with Darkness " + global.NovaChallenges[row].values[value], light + ". Without a light he finds " + NovaRules_Lamps());
                break;
            case ChallengeOption.Inventory: array_push(text, string(NovaRules_Places()) + " places at the start"); break;
            case ChallengeOption.MaxRupees: array_push(text, string(NovaRupeeMax()) + " rupees at most"); break;
            case ChallengeOption.ShopPrices: array_push(text, "something for 40 costs " + string(Item_Price(ItemClass.Potion, Potion.Milk, 1)), "for 25 " + string(Item_Price(ItemClass.MagicLarge, 0, 1))); break;
            case ChallengeOption.Enemies: array_push(text, NovaRules_Number(Chance_EnemyBonusItem) + " of the enemies carry something"); break;
            case ChallengeOption.Curses:
                var cursed = [];
                for (var i = 0; i < 4; i++) {
                    global.Level.Index = [DungeonLevel.Castle, DungeonLevel.Catacombs, DungeonLevel.Village, DungeonLevel.Aghanim1][i];
                    array_push(cursed, NovaRules_Chests(ItemFrom.Treasure).curses);
                }
                global.Level.Index = DungeonLevel.Catacombs;
                array_push(text, "curses in 100 chests on the floors 1, 4, 6 and 12: " + string_join_ext(" ", cursed), Item_Allowed(ItemClass.Pendant, Pendant.Immunity) ? "a pendant against them" : "no pendant against them",
                    string(NovaRules_Chests(ItemFrom.KinstoneGreen).curses) + " in 100 of the kinstones");
                break;
            default:
                var things = [ItemClass.Map, ItemClass.Compass, ItemClass.Food, ItemClass.Pop, ItemClass.FoodBag];
                global.Level.Index = DungeonLevel.CastleBasement;
                for (var i = 0; i < 5; i++) if (!Item_Allowed(things[i])) array_push(text, "no " + NovaRules_Word(things[i]));
                if (!Item_Allowed(ItemClass.Pendant, Pendant.Direction)) array_push(text, "no pendant of the direction");
                if (array_length(text) == 0) array_push(text, "nothing is missing");
        }
        global.Level.Index = floor_number;
        NovaRules_Tell("challenge " + global.NovaChallenges[row].label + ", " + global.NovaChallenges[row].values[value], NovaRules_Row(text));
    }
    for (var i = 0; i < array_length(global.NovaPresets); i++) NovaRules_Tell("the rows of " + global.NovaPresets[i].label, string_join_ext(" ", global.NovaPresets[i].values) + ", level " + string(NovaChallenges_Level(global.NovaPresets[i].values)));
    NovaChallenges_Apply(NovaChallenges_None());
    NovaRules_Begin();
    global.Swordless = true;
    NovaRules_Tell("without a sword: a sword can be found", Item_Allowed(ItemClass.Sword) ? "yes" : "no");
    global.Swordless = false;
    NovaRules_Assists();
}
function NovaRules_Assists() {
    var items = global.Inventory.ItemData, names = ["hearts", "rupees"];
    for (var on = 0; on < 2; on++) {
        for (var i = 0; i < 2; i++) NovaAssist_Set(i, on == 1);
        global.NovaAssistPlayer = -1;  // from here on it has to come from the file
        NovaRules_Begin();
        var before = items[ItemClass.Heart].Amount;
        HealthAdd(-2);
        items[ItemClass.Rupee].Amount = 7;
        with (oHUD) event_perform(ev_step, ev_step_end);
        NovaRules_Tell("the assists are " + (on ? "on" : "off") + ": he loses 2 hearts and has 7 rupees", string(before - items[ItemClass.Heart].Amount) + " are gone, " + string(items[ItemClass.Rupee].Amount) + " rupees");
    }
    for (var i = 0; i < 2; i++) NovaAssist_Set(i, false);
    with (oHUD) event_perform(ev_step, ev_step_end);
    NovaRules_Tell("the assists are switched off again: rupees that he keeps", string(items[ItemClass.Rupee].Amount));
    NovaRules_Begin();
}

// ---- Chances
// A hundred chests of this kind, each with its own seed: what was in them, and how many were cursed
function NovaRules_Chests(from, large = false) {
    var found = {}, curses = 0;
    for (var seed = 1; seed <= 100; seed++) {
        random_set_seed(seed);
        global.Cursed = false;
        ds_grid_resize(global.NonDuplicatableItemsThatExist, 2, 0);  // as if the thing before had never been there
        var chest = instance_create_layer(oLink.x, oLink.y - 40, "Objs_Upper", oItem_Treasure, {From: from, ContentsFrom: from});
        chest.ContentsObj = RandomItem;
        chest.FloorLevel = UPPER;
        if (large) TreasureLarge_Open(chest); else Treasure_Open(chest);
        with (oCursed) { curses++; instance_destroy(id, false); }
        with (oItem) if (id != chest.id && !array_contains(global.NovaRules.stays, id)) {
            NovaRules_Add(found, NovaRules_Word(Class));
            instance_destroy(id, false);
        }
        instance_destroy(chest, false);
        with (oDialogueBox) instance_destroy(id, false);
        global.DB_Inst = noone;
        global.Paused = false;
    }
    global.Cursed = false;
    return {found: found, curses: curses};
}
function NovaRules_Free() { for (var i = 0; i < ItemClasses; i++) global.ItemData[i].LimitCount = 0; }
function NovaRules_Chances() {
    var floor_number = global.Level.Index, was = global.StatsToAdd[Stat.Treasures];
    var kinds = [["chests of the first floor, at the beginning", ItemFrom.Treasure, DungeonLevel.Castle, false], ["chests of floor 4, later", ItemFrom.Treasure, DungeonLevel.Catacombs, true], ["chests of floor 12, later", ItemFrom.Treasure, DungeonLevel.Aghanim1, true],
        ["large chests of floor 4", ItemFrom.LargeTreasure, DungeonLevel.Catacombs, true], ["green kinstones", ItemFrom.KinstoneGreen, DungeonLevel.Catacombs, true], ["blue kinstones", ItemFrom.KinstoneBlue, DungeonLevel.Catacombs, true],
        ["red kinstones", ItemFrom.KinstoneRed, DungeonLevel.Catacombs, true], ["gold kinstones", ItemFrom.KinstoneGold, DungeonLevel.Catacombs, true]];
    for (var i = 0; i < array_length(kinds); i++) {
        NovaRules_Begin();
        random_set_seed(1);
        global.Level.Index = kinds[i][2];
        if (kinds[i][3]) NovaRules_Free(); else TreasureLimiter_Reset();
        var got = NovaRules_Chests(kinds[i][1], kinds[i][1] == ItemFrom.LargeTreasure);
        NovaRules_Tell("100 " + kinds[i][0], NovaRules_Counts(got.found) + ", " + string(got.curses) + " curses");
    }
    NovaRules_Free();
    var asks = ["pots and bushes", "pots of a room with secrets", "enemies that carry something"];
    for (var i = 0; i < 3; i++) {
        var found = {}, nothing = 0;
        for (var seed = 1; seed <= 1000; seed++) {
            random_set_seed(seed);
            var thing = Probs_RandomItemClass_Pot(i == 2, i == 0);
            if (thing < 0) nothing++; else NovaRules_Add(found, NovaRules_Word(thing));
        }
        NovaRules_Tell("1000 " + asks[i], string(nothing) + " with nothing, " + NovaRules_Counts(found));
    }
    var sizes = ["tiny", "small", "medium", "large"], order = [EnemySize.Tiny, EnemySize.Small, EnemySize.Medium, EnemySize.Large];
    for (var size = 0; size < 4; size++) {
        var found = {};
        for (var seed = 1; seed <= 100; seed++) {
            var one = instance_create_layer(oLink.x, oLink.y - 40, "Objs_Upper", oEnemy_Popo, {FloorLevel: UPPER, RoomIndex: oLink.RoomIndex, SectionID: 0, ItemHolding: -1});
            random_set_seed(seed);
            with (one) Enemy_DestroySpawnItem(Probs_RandomItemClass_Pot(true, false), order[size]);
            with (oItem) if (!array_contains(global.NovaRules.stays, id)) { NovaRules_Add(found, NovaRules_Word(Class)); instance_destroy(id, false); }
            instance_destroy(one, false);
        }
        NovaRules_Tell("100 " + sizes[size] + " enemies that carry something leave", NovaRules_Counts(found));
    }
    var amounts = [["Rupee", Rupee_PickAmount], ["Arrows", Arrows_PickAmount], ["Bombs", Bombs_PickAmount]], from = [ItemFrom.Pot, ItemFrom.Treasure, ItemFrom.LargeTreasure, ItemFrom.Shop, ItemFrom.EnemyTiny, ItemFrom.EnemySmall, ItemFrom.EnemyMedium, ItemFrom.EnemyLarge];
    var places = ["a pot", "a chest", "a large chest", "a shop", "a tiny enemy", "a small one", "a medium one", "a large one"];
    global.Level.Index = DungeonLevel.Catacombs;
    for (var i = 0; i < 3; i++) {
        var text = [];
        for (var j = 0; j < array_length(from); j++) {
            var sum = 0;
            for (var seed = 1; seed <= 100; seed++) { random_set_seed(seed); sum += amounts[i][1](from[j]); }
            array_push(text, places[j] + " " + string(sum));
        }
        NovaRules_Tell("100 times " + amounts[i][0] + " from", NovaRules_Row(text));
    }
    var gems = array_create(GemCount, 0), stones = {};
    for (var seed = 1; seed <= 1000; seed++) {
        random_set_seed(seed);
        gems[Gem_PickIndex()]++;
        NovaRules_Add(stones, "kind " + string(Kinstone_PickIndex() + 1));
    }
    NovaRules_Tell("1000 gems, how many of each", string_join_ext(" ", gems));
    NovaRules_Tell("1000 kinstones", NovaRules_Counts(stones));
    global.Level.Index = floor_number;
    global.StatsToAdd[Stat.Treasures] = was;
    NovaRules_Begin();
    NovaRules_Machines();
}
function NovaRules_Machines() {
    var items = global.Inventory.ItemData, about = {RoomIndex: oLink.RoomIndex, FloorLevel: UPPER}, wins = array_create(7, 0), hands = array_create(10, 0), prizes = {}, lost = 0;
    var slots = instance_create_layer(oLink.x, oLink.y - 40, "Objs_Upper", oArcade_Mothula, about);
    for (var seed = 1; seed <= 3000; seed++) {
        random_set_seed(seed);
        items[ItemClass.Rupee].Amount = 100;
        with (slots) { State = ArcadeState.GameStartInit; event_perform(ev_step, ev_step_normal); wins[ReelSpinResult]++; }
    }
    NovaRules_Tell("3000 games of the slots: nothing, cherry, plum, orange, bell, seven, jackpot", string_join_ext(" ", wins) + ", they pay " + string_join_ext(" ", slots.WinMul) + " for each rupee");
    instance_destroy(slots, false);
    var poker = instance_create_layer(oLink.x, oLink.y - 40, "Objs_Upper", oArcade_Poker, about);
    for (var seed = 1; seed <= 3000; seed++) {
        random_set_seed(seed);
        with (poker) {
            Poker_InitDeck();
            for (var i = 0; i < 5; i++) Poker_PickCard(i);
            var hand = Poker_HandValue();
            hands[is_undefined(hand) ? 0 : hand]++;
        }
    }
    NovaRules_Tell("3000 hands of poker: nothing, pair, two pairs, three, straight, flush, full house, four, straight flush, royal", string_join_ext(" ", hands) + ", they pay " + string_join_ext(" ", poker.WinMul) + " for each rupee");
    instance_destroy(poker, false);
    var claw = instance_create_layer(oLink.x, oLink.y - 40, "Objs_Upper", oClawMachine, about);
    for (var seed = 1; seed <= 1000; seed++) {
        random_set_seed(seed);
        NovaRules_Begin();
        with (claw) {
            State = ClawMachineState.Reset;
            HeartContainerAvailable = true;
            WishStoneAvailable = true;
            event_perform(ev_step, ev_step_normal);
            if (!Win) { lost++; continue; }
            State = ClawMachineState.GameOver;
            event_perform(ev_step, ev_step_normal);
        }
        with (oItem) if (!array_contains(global.NovaRules.stays, id)) { NovaRules_Add(prizes, NovaRules_Word(Class)); instance_destroy(id, false); }
        with (oLink) { ItemHolding = noone; State = LinkState.Standing; }
        with (oDialogueBox) instance_destroy(id, false);
        global.DB_Inst = noone;
        global.Paused = false;
    }
    NovaRules_Tell("1000 games of the claw for " + string(ClawMachineCost) + " rupees", string(lost) + " with nothing, " + NovaRules_Counts(prizes));
    instance_destroy(claw, false);
    NovaRules_Begin();
}
