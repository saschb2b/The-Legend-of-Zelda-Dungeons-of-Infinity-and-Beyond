// Whose bag has what. Every thing exists once: whoever opens a chest or buys something has it, and can hand it to a friend, also what he wears and a bag with all
// that is in it. What opens the floor belongs to all, the keys, the map and the compass. The bags of all who play along are saved with the adventure.
//
// Of swords, clothes, shields, gloves, lamps and bows each of them wears his best one. The others lie under it (`NovaUnder` in his ItemData, the best one last), so
// whoever gives his away has the one before it again, and whoever gets a better one keeps his own for later.
//
// Nothing is lost on the way and nothing comes twice. engine/tests/rules.py plays some thousand hands with full bags and counts after each of them.

#macro NovaPartyCommon [ItemClass.Key, ItemClass.MasterKey, ItemClass.Map, ItemClass.Compass]
#macro NovaPartyHandOver 34 // pixels between two who can give each other something

// ---- Of whoever comes in, in his moment

// A sword, a shield and clothes of the first level, and so many hearts. There is one lamp, and that is the first one's
function NovaPartyBags_Fill(hearts) {
    var items = global.Inventory.ItemData;
    Inventory_DeleteItemClass(ItemClass.Lamp);
    items[ItemClass.Lamp].Owns = false;
    items[ItemClass.Lamp].Index = -1;
    if (global.Swordless) Inventory_DeleteItemClass(ItemClass.Sword);
    if (items[ItemClass.Shield].Index < 0) Item_Get(ItemClass.Shield, 0);
    items[ItemClass.HeartPiece].Amount = hearts;
    items[ItemClass.Heart].Amount = hearts;
}

// Of whoever has none yet, as the first one when somebody comes in. He has found one after the other, so all that are not as good lie under what he wears
function NovaPartyBags_Pile() {
    for (var i = 0; i < ItemClasses; i++) {
        var item = global.Inventory.ItemData[i];
        if (global.ItemData[i].Type != ItemType.Inv_Upg || variable_struct_exists(item, "NovaUnder")) continue;
        item.NovaUnder = [];
        for (var j = 0; j < item.Index; j++) array_push(item.NovaUnder, j);
    }
}

// The adventure is over
function NovaPartyBags_ForgetPile() {
    for (var i = 0; i < ItemClasses; i++) {
        if (global.ItemData[i].Type != ItemType.Inv_Upg) continue;
        var item = global.Inventory.ItemData[i];
        if (NovaParty_IsOn()) item.NovaUnder = [];
        else if (variable_struct_exists(item, "NovaUnder")) variable_struct_remove(item, "NovaUnder");
    }
}

// Another one comes into his bag, before he wears the better one of both
function NovaPartyBags_LayUnder(item, item_index) {
    if (item.Index < 0 || !variable_struct_exists(item, "NovaUnder")) return;
    array_push(item.NovaUnder, min(item.Index, item_index));
    array_sort(item.NovaUnder, true);
}

// What he wears is gone, and he has the one before it again
function NovaPartyBags_TakeOff(item_class) {
    var item = global.Inventory.ItemData[item_class];
    Inventory_DeleteItemClass(item_class);
    if (variable_struct_exists(item, "NovaUnder") && array_length(item.NovaUnder) > 0) Item_Get(item_class, array_pop(item.NovaUnder));
}

// `bag`: that of the other one
function NovaPartyBags_Share(bag) {
    var common = NovaPartyCommon;
    for (var i = 0; i < array_length(common); i++) global.Inventory.ItemData[common[i]] = bag.ItemData[common[i]];
    Inventory_Update();
    Link_UpdateAttackDefence();
}

// Those of them that lie in his bag are gone with the floor
function NovaPartyBags_LeaveFloor() {
    Inventory_DeleteItemClass(ItemClass.Map);
    Inventory_DeleteItemClass(ItemClass.Compass);
}

// How many bombs there are in all bags. Without one the castle stays closed
function NovaPartyBags_CountBombs() {
    var count = 0, before = beyond_party_now();
    for (var i = 0; i >= 0; i = beyond_party_next(i)) {
        beyond_party_turn(i);
        count += global.Inventory.ItemData[ItemClass.Bombs].Amount[0];
    }
    beyond_party_turn(before);
    return count;
}

// Whether one of us has it. An adventure without swords is one for all
function NovaPartyBags_AnyHas(item_class) {
    var found = false, before = beyond_party_now();
    for (var i = 0; i >= 0; i = beyond_party_next(i)) {
        beyond_party_turn(i);
        found = found || Inventory_ItemExists(item_class);
    }
    beyond_party_turn(before);
    return found;
}

// ---- In the saved adventure

// The rest of it is the first one's. `Came`: how many hearts and slots he had when he came. That of the second one has the name that it had when there were only two, the others lie in a
// list with their places
function NovaPartyBags_Keep(data) {
    var before = beyond_party_now(), more = [];
    for (var i = beyond_party_next(0); i >= 0; i = beyond_party_next(i)) {
        beyond_party_turn(i);
        var friend = {Inventory: StructCopy(global.Inventory), Arrows: global.ItemData[ItemClass.Arrows].Type, Came: oLink.NovaCame};
        if (i == 1) data.NovaFriend = friend;
        else {
            friend.Place = i;
            array_push(more, friend);
        }
    }
    beyond_party_turn(before);
    if (array_length(more) > 0) data.NovaFriends = more;
}

// They are there again as soon as the first one is, each as a small light until somebody plays him (NovaParty_Step)
function NovaPartyBags_Remember(data) {
    var saved = [];
    if (variable_struct_exists(data, "NovaFriend")) {
        array_push(saved, StructCopy(data.NovaFriend));
        saved[0].Place = 1;
    }
    if (variable_struct_exists(data, "NovaFriends")) for (var i = 0; i < array_length(data.NovaFriends); i++) array_push(saved, StructCopy(data.NovaFriends[i]));
    global.NovaParty.saved = saved;
}

function NovaPartyBags_Unpack(saved) {
    global.Inventory = StructCopy(saved.Inventory);
    global.ItemData[ItemClass.Arrows].Type = saved.Arrows;
}

function NovaPartyBags_OpenSlots() {
    var main = global.Inventory.Bags[InventoryBag.Main], count = 0;
    for (var i = 0; i < main.SlotCount; i++) if (!main.Slots[i].Locked) count++;
    return count;
}

// ---- Things go from one bag into another

// In the moment of whoever gets it: how many of them he takes, or -1 if he has it already or has no room
function NovaPartyBags_Put(item_class, item_index, amount) {
    var type = global.ItemData[item_class].Type;
    if ((type == ItemType.Inv_Bool || type == ItemType.Inv_Chrg) && Inventory_ItemExists(item_class, item_index)) return -1;
    if (type == ItemType.Inv_Stk || item_class == ItemClass.Arrows) {
        amount = min(amount, Inventory_MaxAmount(item_class, item_index) - global.Inventory.ItemData[item_class].Amount[item_index]);
        if (amount <= 0) return -1;
    }
    return Item_Get(item_class, item_index, amount) ? amount : -1;
}

// What he does not take lies beside him
function NovaPartyBags_Take(item_class, item_index, amount) {
    if (item_class == -1 || (item_class == ItemClass.Arrows && amount <= 0)) return;
    if (global.ItemData[item_class].Type != ItemType.Inv_Chrg) amount = max(1, amount); // a thing of which there is only one has none written on it, and without one it does not get onto the item button
    var took = NovaPartyBags_Put(item_class, item_index, amount);
    if (took >= amount) return;
    var place = Item_DropPos(), dropped = ItemDrop(place[0], place[1], item_class, item_index, amount - max(took, 0), ItemFrom.Inventory);
    dropped.Get_ShowDialogue = false;
}

// From the first time that somebody has come in nothing gets lost any more, also while the first one plays on alone: his friend may come back for it
function NovaPartyBags_KeepsAll() { return variable_struct_exists(global.Inventory.ItemData[ItemClass.Sword], "NovaUnder"); }

// Something that one of them has put down. Whoever has one already walks over it, so it is there for his friend
function NovaPartyBags_LetsLie(thing) {
    var type = global.ItemData[thing.Class].Type;
    if (type != ItemType.Inv_Bool && type != ItemType.Inv_Chrg) return false;
    return variable_instance_exists(thing, "From") && thing.From == ItemFrom.Inventory && Inventory_ItemExists(thing.Class, thing.Index); // a key on the floor doesn't say where it comes from
}

// Whatever one of them finds, buys or picks up: of a pile he takes what he has room for, and the rest stays there for his friend. True if he has taken all of it
function NovaPartyBags_PickUp(thing, amount) {
    if (global.ItemData[thing.Class].Type != ItemType.Inv_Stk && thing.Class != ItemClass.Arrows) return Item_Get(thing.Class, thing.Index, amount);
    var took = NovaPartyBags_Put(thing.Class, thing.Index, amount);
    if (took > 0) thing.Amount = amount - took;
    return took >= amount;
}

// Which bag this thing is, or -1
function NovaPartyBags_Which(item_class) {
    switch (item_class) {
        case ItemClass.FoodBag: return InventoryBag.Food;
        case ItemClass.BombBag: return InventoryBag.Bombs;
        case ItemClass.PendantBag: return InventoryBag.Pendants;
        case ItemClass.GemBag: return InventoryBag.Gems;
    }
    return -1;
}

// What is in his bag or his quiver, as [class, index, amount]. It is empty then, and what he finds from now on lies among his other things
function NovaPartyBags_Empty(item_class) {
    var things = [], which = NovaPartyBags_Which(item_class);
    if (item_class == ItemClass.ArrowQuiver) {
        var arrows = global.Inventory.ItemData[ItemClass.Arrows];
        if (arrows.Amount[0] > 0) array_push(things, [ItemClass.Arrows, 0, arrows.Amount[0]]);
        arrows.Amount[0] = 0;
        global.ItemData[ItemClass.Arrows].Type = ItemType.Inv_Stk;
    }
    if (which < 0) return things;
    var bag = global.Inventory.Bags[which];
    for (var i = 0; i < bag.SlotCount; i++) {
        var thing = bag.Slots[i];
        if (thing.ItemClass == -1) continue;
        array_push(things, [thing.ItemClass, thing.ItemIndex, thing.Amount]);
        Inventory_DeleteSlot([which, i]);
    }
    bag.Owns = false;
    return things;
}

// ---- He steps back

// In the moment of the one who stays: what the other one had is his. `hearts` and `slots`: so many more the other one had found. A sword, a shield and clothes of the first
// level came with him, and go with him if his friend has something to wear
function NovaPartyBags_TakeOver(bag, hearts, slots) {
    repeat (max(slots, 0)) AddInventorySlot();
    var own = global.Inventory.ItemData, before = own[ItemClass.HeartPiece].Amount, came = [ItemClass.Sword, ItemClass.Shield, ItemClass.Tunic];
    own[ItemClass.HeartPiece].Amount = clamp(before + hearts, before, max(before, ChallengeMax_Hearts));
    var order = [InventoryBag.Main, InventoryBag.Gear, InventoryBag.Food, InventoryBag.Bombs, InventoryBag.Pendants, InventoryBag.Gems]; // the bags lie in the first row
    for (var i = 0; i < Inventory_Bags; i++) {
        var things = bag.Bags[order[i]].Slots;
        for (var j = 0; j < array_length(things); j++) {
            if (things[j].ItemClass != -1 && global.ItemData[things[j].ItemClass].Type != ItemType.Inv_Upg) NovaPartyBags_Take(things[j].ItemClass, things[j].ItemIndex, things[j].Amount);
        }
    }
    for (var i = 0; i < ItemClasses; i++) {
        if (global.ItemData[i].Type != ItemType.Inv_Upg) continue;
        var item = bag.ItemData[i], levels = item.Index < 0 ? item.NovaUnder : array_concat(item.NovaUnder, [item.Index]);
        for (var j = own[i].Index >= 0 && array_contains(came, i) && array_length(levels) > 0 && levels[0] == 0 ? 1 : 0; j < array_length(levels); j++) NovaPartyBags_Take(i, levels[j], 1);
    }
    if (bag.ItemData[ItemClass.ArrowQuiver].Owns[0]) NovaPartyBags_Take(ItemClass.Arrows, 0, bag.ItemData[ItemClass.Arrows].Amount[0]);
    oHUD.AddRupees += bag.ItemData[ItemClass.Rupee].Amount;
}

// ---- He gives a friend something

// What the nearest friend beside him who can use it gets of the thing in this slot: `to` whom, and what. Undefined if there is none, because they are too far away, have it already, or wear something
// as good. Half of a pile
function NovaPartyBags_Gift(slot) {
    var item = global.Inventory.Bags[slot[0]].Slots[slot[1]], item_class = item.ItemClass, others = NovaParty_Others(), to = -1, nearest = NovaPartyHandOver;
    if (item_class == -1 || item_class == ItemClass.Crystal) return undefined;
    var type = global.ItemData[item_class].Type;
    for (var i = 0; i < array_length(others); i++) {
        var friend = others[i], far = point_distance(oLink.x, oLink.y, friend.x, friend.y);
        if (NovaPartyLight_IsOne(friend) || friend.FloorLevel != oLink.FloorLevel || far > nearest || (to >= 0 && far == nearest)) continue;
        var place = NovaParty_PlaceOf(friend), before = beyond_party_turn(place), has = false;
        if (type == ItemType.Inv_Upg) has = global.Inventory.ItemData[item_class].Index >= item.ItemIndex;
        else if (type == ItemType.Inv_Bool || type == ItemType.Inv_Chrg) has = Inventory_ItemExists(item_class, item.ItemIndex);
        beyond_party_turn(before);
        if (has) continue;
        to = place;
        nearest = far;
    }
    if (to < 0) return undefined;
    var amount = type == ItemType.Inv_Chrg ? item.Amount : max(1, item.Amount);
    return {to: to, item_class: item_class, item_index: item.ItemIndex, amount: type == ItemType.Inv_Stk ? max(1, amount div 2) : amount};
}

// Whose stones stand beside that button, or undefined: with one friend there is nothing to say
function NovaPartyBags_Whom(gift) { return beyond_party_size() > 2 ? gift.to : undefined; }

// True if that friend has room for it
function NovaPartyBags_Give(slot, gift) {
    var item = global.Inventory.Bags[slot[0]].Slots[slot[1]], friend = global.NovaParty.heroes[gift.to], before = beyond_party_turn(gift.to);
    var took = NovaPartyBags_Put(gift.item_class, gift.item_index, gift.amount);
    if (took >= 0) NovaPulse(0.4, 0.15);
    beyond_party_turn(before);
    if (took < 0) {
        audio_play_sound_stopall(Sound_Error);
        return false;
    }
    var type = global.ItemData[gift.item_class].Type, inside = NovaPartyBags_Empty(gift.item_class);
    if (type == ItemType.Inv_Upg) NovaPartyBags_TakeOff(gift.item_class);
    else if (type == ItemType.Inv_Stk && took < item.Amount) item.Amount -= took;
    else Inventory_DeleteSlot(slot);
    Inventory_Update();
    // What is in a bag goes with it, and what his friend has no room for stays here
    for (var i = 0; i < array_length(inside); i++) {
        var thing = inside[i];
        beyond_party_turn(gift.to);
        took = NovaPartyBags_Put(thing[0], thing[1], thing[2]);
        beyond_party_turn(before);
        if (took < 0) NovaPartyBags_Take(thing[0], thing[1], thing[2]);
        else if (took < thing[2]) NovaPartyBags_Take(thing[0], thing[1], thing[2] - took);
    }
    audio_play_sound(Sound_ItemGet, 1, false);
    global.NovaParty.comes[gift.to] = [friend.x, friend.y, current_time];
    return true;
}
