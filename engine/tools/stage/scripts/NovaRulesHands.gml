// A game of chance for engine/tests/rules.py: two heroes or more give each other what they have, put it down, take it up, find more of it, buy, fall, get up, step back and come
// in again, with bags that are full most of the time. After each hand all is counted that they have and that lies there. Nothing may be gone, and nothing there twice.
// A sword, a shield and clothes of the first level are left out, because whoever comes in brings them along.
//   rules hands N [HEROES]     so many hands, each in the first step in which all have theirs free. What came of it is told as two rules, and the program ends

#macro NovaHandsLying 14     // nothing new is found while more than this lies there
#macro NovaHandsPrice 50
#macro NovaHandsLeast 10     // of each kind
#macro NovaHandsAtOnce 6     // in one step
#macro NovaHandsPatience 600 // steps
#macro NovaHandsApart 14     // pixels between two of them

enum NovaHand { Gives, Drops, Takes, Finds, Buys, Falls, Helps, Catches, Leaves, Comes, All }

global.NovaHands = undefined;

// `heroes`: so many there are at most. `things`: what there has to be. `helps`: for so many steps somebody may still hold the button for `helped`, who has fallen. `buys`: who stands at which counter.
// `waits`: for so many steps one of them has been in the middle of something, and `stuck`: how often that had no end. `words`: what the last hand was about
function NovaRulesHands_Begin(most, heroes) {
    global.NovaHands = {heroes: heroes, helped: noone, most: most, left: most, last: "the beginning", words: "", done: array_create(NovaHand.All, 0), things: NovaRulesHands_Count(), gone: 0, twice: 0, torn: 0, stuck: 0,
        helps: 0, buys: undefined, waits: 0, x: oLink.x, y: oLink.y};
    return string(most) + " hands";
}

// In each step, after the last one of them
function NovaRulesHands_Step() {
    var hands = global.NovaHands;
    if (hands == undefined || hands.left <= 0) return;
    var before = beyond_party_turn(0);
    if (hands.buys == undefined) NovaRulesHands_Check(hands);
    if (hands.buys != undefined) NovaRulesHands_GoOnBuying(hands);
    else if (hands.helps > 0) NovaRulesHands_GoOnHelping(hands);
    else if (NovaRulesHands_AllRest()) NovaRulesHands_PlaySome(hands);
    else if (++hands.waits > NovaHandsPatience) NovaRulesHands_Free(hands);
    if (hands.left <= 0) NovaRulesHands_Tell(hands);
    beyond_party_turn(NovaParty_Has(before) ? before : 0);
}

// What is over at once is counted at once, and so many of these fit into one step
function NovaRulesHands_PlaySome(hands) {
    hands.waits = 0;
    repeat (NovaHandsAtOnce) {
        NovaRulesHands_Tidy(hands);
        var hand = NovaRulesHands_Play(hands);
        if (hands.buys != undefined || hands.helps > 0) return;
        if (hand < 0) continue;
        NovaRulesHands_Played(hands, hand);
        if (hand != NovaHand.Gives && hand != NovaHand.Drops && hand != NovaHand.Finds) return;
        NovaRulesHands_Check(hands);
        if (hands.left <= 0) return;
    }
}

// All stand beside each other where they began, and what lies there is out of their way. So nobody gets into a wall or another room, and the button is never for a bomb
function NovaRulesHands_Tidy(hands) {
    for (var who = 0; who >= 0; who = beyond_party_next(who)) {
        beyond_party_turn(who);
        var px = hands.x + who * NovaHandsApart;
        with (oLink) {
            x = px;
            y = hands.y;
        }
    }
    beyond_party_turn(0);
    with (oItem) {
        if (!NovaRulesHands_IsTheirs(id) || Spawning || y > hands.y + 40) continue;
        x = hands.x + irandom_range(-40, 40);
        ObjSetY(hands.y + 56);
    }
}

function NovaRulesHands_Played(hands, hand) {
    static names = ["gives", "drops", "takes", "finds", "buys", "falls", "helps", "catches", "leaves", "comes"];
    hands.done[hand]++;
    hands.left--;
    hands.last = names[hand];
    show_debug_message($"[hand] {hands.most - hands.left} {names[hand]} {hands.words}");
    hands.words = "";
}

// One of them has been in the middle of something for too long. That is a fault as well, and the game goes on where it began
function NovaRulesHands_Free(hands) {
    hands.waits = 0;
    if (++hands.stuck < 10) show_debug_message($"[hands] {hands.most - hands.left} {hands.last}: it doesn't go on. {NovaRulesHands_All()}");
    for (var who = 0; who >= 0; who = beyond_party_next(who)) {
        beyond_party_turn(who);
        with (oLink) {
            ItemHolding = noone;
            UpdateState(LinkState.Standing);
        }
    }
    beyond_party_turn(0);
}

// How all of them are
function NovaRulesHands_All() {
    var text = "", before = beyond_party_now();
    for (var who = 0; who >= 0; who = beyond_party_next(who)) {
        beyond_party_turn(who);
        with (oLink) {
            text += $"Hero {who} at {round(x)} {round(y)}: state {State}, {LinkHealth} hearts, holds {ItemHolding == noone ? "nothing" : (instance_exists(ItemHolding) ? object_get_name(ItemHolding.object_index) : "what is gone")}";
            if (NovaParty_IsOn()) text += $", does {NovaDoes}, raises {NovaRaises}, wakes {NovaWakes}, leaves {NovaLeaves}, caught {NovaCaught}{NovaFallen ? ", has fallen" : ""}{NovaHeart == undefined ? "" : ", gets a heart"}";
            text += $"{global.Paused ? ", paused" : ""}. ";
        }
    }
    beyond_party_turn(before);
    return text;
}

function NovaRulesHands_Tell(hands) {
    var least = hands.done[0];
    for (var i = 1; i < NovaHand.All; i++) least = min(least, hands.done[i]);
    show_debug_message("[hands] " + string(hands.done));
    NovaRules_Tell(["two", "three", "four"][hands.heroes - 2] + " play " + string(hands.most) + " hands with all that they have, how often something is gone, is there twice, does not fit to what its owner can do, or does not go on",
        string(hands.gone) + ", " + string(hands.twice) + ", " + string(hands.torn) + ", " + string(hands.stuck));
    NovaRules_Tell("they give, drop, take, find, buy, fall, help each other up, catch a fairy, step back and come in, each at least " + string(NovaHandsLeast) + " times", least >= NovaHandsLeast ? "yes" : "no");
    game_end();
}

// ---- What there is

// How many there are of each thing and where, by its name and the number of its kind
function NovaRulesHands_Count() {
    var things = {}, before = beyond_party_now();
    for (var who = 0; who >= 0; who = beyond_party_next(who)) {
        beyond_party_turn(who);
        var bags = global.Inventory.Bags, data = global.Inventory.ItemData;
        for (var i = 0; i < Inventory_Bags; i++) for (var j = 0; j < bags[i].SlotCount; j++) {
            var slot = bags[i].Slots[j];
            if (slot.ItemClass != -1) NovaRulesHands_Add(things, slot.ItemClass, slot.ItemIndex, slot.Amount, $" {who}/{i}/{j}");
        }
        for (var i = 0; i < ItemClasses; i++) {
            if (global.ItemData[i].Type == ItemType.Inv_Upg) for (var j = 0; j < array_length(data[i].NovaUnder); j++) NovaRulesHands_Add(things, i, data[i].NovaUnder[j], 1, $" {who}/under");
        }
        if (global.ItemData[ItemClass.Arrows].Type == ItemType.Pickup) NovaRulesHands_Add(things, ItemClass.Arrows, 0, data[ItemClass.Arrows].Amount[0], $" {who}/quiver");
        NovaRulesHands_Add(things, ItemClass.Rupee, 0, NovaRulesHands_Purse(), $" {who}/purse");
    }
    beyond_party_turn(before);
    with (oItem) if (NovaRulesHands_IsTheirs(id)) NovaRulesHands_Add(things, Class, Index, Amount, $" lies");
    return things;
}

function NovaRulesHands_IsTheirs(thing) { return !thing.ShopItem && variable_instance_exists(thing, "From") && (thing.From == ItemFrom.Inventory || thing.From == ItemFrom.Shop); }

function NovaRulesHands_Purse() { return global.Inventory.ItemData[ItemClass.Rupee].Amount + oHUD.AddRupees; }

function NovaRulesHands_Add(things, item_class, item_index, amount, where = " new") {
    if (item_index == 0 && (item_class == ItemClass.Sword || item_class == ItemClass.Shield || item_class == ItemClass.Tunic)) return;
    var name = NovaRulesHands_Name(item_class, item_index), is_pile = item_class == ItemClass.Arrows || item_class == ItemClass.Rupee || global.ItemData[item_class].Type == ItemType.Inv_Stk;
    if (!is_pile) amount = 1;
    if (!variable_struct_exists(things, name)) things[$ name] = {count: 0, where: ""};
    things[$ name].count += amount;
    things[$ name].where += $"{where} {amount}";
}

function NovaRulesHands_Name(item_class, item_index) { return $"{object_get_name(ObjIndexFromItemClass(item_class))} {item_index}"; }

function NovaRulesHands_Check(hands) {
    static none = {count: 0, where: " nowhere"};
    var now = NovaRulesHands_Count(), names = variable_struct_get_names(hands.things), more = variable_struct_get_names(now);
    for (var i = 0; i < array_length(more); i++) if (!variable_struct_exists(hands.things, more[i])) array_push(names, more[i]);
    for (var i = 0; i < array_length(names); i++) {
        var had = hands.things[$ names[i]] ?? none, has = now[$ names[i]] ?? none;
        if (has.count == had.count) continue;
        if (has.count < had.count) hands.gone++;
        else hands.twice++;
        if (hands.gone + hands.twice < 30) show_debug_message($"[hands] {hands.most - hands.left} {hands.last}: of {names[i]} there were {had.count} ({had.where}), and there are {has.count} ({has.where}). {NovaRulesHands_All()}");
    }
    hands.things = now;
    for (var who = 0; who >= 0; who = beyond_party_next(who)) {
        beyond_party_turn(who);
        var why = NovaRulesHands_IsTorn();
        if (why != "" && ++hands.torn < 10) show_debug_message($"[hands] {hands.most - hands.left} {hands.last}: hero {who} {why}");
    }
    beyond_party_turn(0);
}

// Whether what is in his bag is not what he can use
function NovaRulesHands_IsTorn() {
    var data = global.Inventory.ItemData, bags = global.Inventory.Bags;
    for (var i = 0; i < ItemClasses; i++) {
        if (global.ItemData[i].Type != ItemType.Inv_Upg) continue;
        var slot = Inventory_FindItem(i), under = data[i].NovaUnder, best = data[i].Index;
        if ((slot[0] == -1) != (best < 0) || (best >= 0 && bags[slot[0]].Slots[slot[1]].ItemIndex != best)) return $"wears {best} of {i}, and in his bag is another one";
        if (array_length(under) > 0 && under[array_length(under) - 1] > best) return $"has a better one of {i} than {best}";
    }
    var carry = [ItemClass.FoodBag, ItemClass.BombBag, ItemClass.PendantBag, ItemClass.GemBag];
    for (var i = 0; i < array_length(carry); i++) if (Inventory_ItemExists(carry[i]) != bags[NovaPartyBags_Which(carry[i])].Owns) return $"has a bag {carry[i]} and cannot use it, or the other way round";
    if (Inventory_ItemExists(ItemClass.ArrowQuiver) != (global.ItemData[ItemClass.Arrows].Type == ItemType.Pickup)) return "has a quiver and his arrows are not in it, or the other way round";
    return "";
}

// ---- What they do

// Nobody is in the middle of something
function NovaRulesHands_AllRest() {
    var rest = true;
    for (var who = 0; who >= 0; who = beyond_party_next(who)) {
        beyond_party_turn(who);
        with (oLink) {
            if (NovaParty_IsOn() && NovaDoes == NovaPartyDoes.Floats) rest = rest && NovaHeart == undefined && NovaLeaves == 0;
            else rest = rest && NovaBot_IsFreeToWalk() && ItemHolding == noone && (!NovaParty_IsOn() || NovaDoes == NovaPartyDoes.Himself) && LinkHealth > 0;
        }
    }
    beyond_party_turn(0);
    return rest;
}

// One hand by chance, and its number. -1: that is not possible now
function NovaRulesHands_Play(hands) {
    static often = [10, 8, 12, 6, 1, 1, 8, 4, 1, 20];
    var count = beyond_party_size(), stands = [], fallen = [], chance = irandom(70), hand = 0;
    for (var i = 0; i >= 0; i = beyond_party_next(i)) array_push(NovaPartyLight_IsOne(global.NovaParty.heroes[i]) ? fallen : stands, i);
    var who = stands[irandom(array_length(stands) - 1)];
    while (chance >= often[hand]) chance -= often[hand++];
    var can = true;
    switch (hand) {
        case NovaHand.Gives: case NovaHand.Falls: can = array_length(stands) > 1; break;
        case NovaHand.Helps: case NovaHand.Catches: can = array_length(fallen) > 0; break;
        case NovaHand.Leaves: can = count > 1; break;
        case NovaHand.Comes: can = count < hands.heroes; break;
    }
    if (!can) return -1;
    beyond_party_turn(who);
    switch (hand) {
        case NovaHand.Gives: can = NovaRulesHands_Give(hands, who); break;
        case NovaHand.Drops:
            var slot = NovaRulesHands_Slot(true);
            can = slot != undefined;
            if (can) hands.words = $"hero {who}: {NovaRulesHands_In(slot)}";
            if (can) NovaInventory_Drop(slot);
            break;
        case NovaHand.Takes: can = NovaRulesHands_Take(hands, who); break;
        case NovaHand.Finds: can = NovaRulesHands_Find(hands); break;
        case NovaHand.Buys:
            NovaRulesHands_Buy(hands, who);
            can = false; // it counts when it is over
            break;
        case NovaHand.Falls:
            hands.words = $"hero {who}";
            HealthAdd(-99);
            break;
        case NovaHand.Helps:
            NovaRulesHands_Help(hands, who, global.NovaParty.heroes[fallen[irandom(array_length(fallen) - 1)]]);
            can = false;
            break;
        case NovaHand.Catches: Item_Get(ItemClass.Fairy); break;
        case NovaHand.Leaves:
            beyond_party_turn(0);
            var gone = beyond_party_next(0);
            repeat (irandom(count - 2)) gone = beyond_party_next(gone);
            NovaParty_TakeBack(gone);
            global.NovaBots &= ~(1 << gone);
            break;
        case NovaHand.Comes:
            beyond_party_turn(0);
            can = NovaBot_Party(global.NovaBot, count + 1);
            break;
    }
    beyond_party_turn(0);
    return can ? hand : -1;
}

// A slot in which there is something, by chance. `drops`: something that can be put down
function NovaRulesHands_Slot(drops) {
    var slots = [], bags = global.Inventory.Bags;
    for (var i = 0; i < Inventory_Bags; i++) for (var j = 0; j < bags[i].SlotCount; j++) {
        var item_class = bags[i].Slots[j].ItemClass;
        if (item_class != -1 && (!drops || global.ItemData[item_class].CanDrop)) array_push(slots, [i, j]);
    }
    return array_length(slots) > 0 ? slots[irandom(array_length(slots) - 1)] : undefined;
}

function NovaRulesHands_In(slot) {
    var item = global.Inventory.Bags[slot[0]].Slots[slot[1]];
    return $"{NovaRulesHands_Name(item.ItemClass, item.ItemIndex)}, {item.Amount} in {slot[0]}/{slot[1]}";
}

function NovaRulesHands_Give(hands, who) {
    var slot = NovaRulesHands_Slot(false);
    if (slot == undefined) return false;
    hands.words = $"hero {who}: {NovaRulesHands_In(slot)}";
    var gift = NovaPartyBags_Gift(slot);
    return gift != undefined && NovaPartyBags_Give(slot, gift);
}

// Something that lies there is at his feet, and the game does the rest
function NovaRulesHands_Take(hands, who) {
    var things = [];
    with (oItem) if (NovaRulesHands_IsTheirs(id) && (!Spawning || Get_Allowed)) array_push(things, id);
    if (array_length(things) == 0) return false;
    var thing = things[irandom(array_length(things) - 1)];
    var px = oLink.x, py = oLink.y - 4;
    with (thing) {
        x = px;
        ObjSetY(py);
    }
    hands.words = $"hero {who}: {NovaRulesHands_Name(thing.Class, thing.Index)}, {thing.Amount}";
    return true;
}

// Something new lies beside him, as if he had opened a chest and put it down
function NovaRulesHands_Find(hands) {
    static kinds = undefined;
    if (kinds == undefined) {
        kinds = [];
        for (var i = 0; i < ItemClasses; i++) if (global.ItemData[i].Type != ItemType.Pickup && !array_contains(NovaPartyCommon, i) && i != ItemClass.Crystal && i != ItemClass.Treasure && ObjIndexFromItemClass(i) >= 0) array_push(kinds, i);
    }
    if (instance_number(oItem) > NovaHandsLying) return false;
    var item_class = kinds[irandom(array_length(kinds) - 1)], item_index = irandom(sprite_get_number(object_get_sprite(ObjIndexFromItemClass(item_class))) - 1);
    var type = global.ItemData[item_class].Type, amount = type == ItemType.Inv_Stk ? 1 + irandom(24) : 1, place = Item_DropPos();
    if (item_class == ItemClass.Bombs || item_class == ItemClass.Arrows) item_index = 0; // there is only one kind of them
    if (item_class == ItemClass.Pendant && item_index == Pendant.Revival) return false; // that one is used up by a fall
    var name = NovaRulesHands_Name(item_class, item_index), is_one = type == ItemType.Inv_Bool || type == ItemType.Inv_Chrg;
    if (is_one && variable_struct_exists(hands.things, name) && hands.things[$ name].count > 1) return false; // each of them has one
    ItemDrop(place[0], place[1], item_class, item_index, amount, ItemFrom.Inventory).Get_ShowDialogue = false;
    NovaRulesHands_Add(hands.things, item_class, item_index, amount);
    hands.words = $"{name}, {amount}";
    return true;
}

// He holds the button beside the friend who has fallen until that one stands
function NovaRulesHands_Help(hands, who, friend) {
    HealthAdd(16);
    hands.helped = friend;
    if (beyond_party_size() > 2) {
        friend.x = oLink.x + 10;
        friend.y = oLink.y;
    }
    global.NovaRules.held[who] = ["A"];
    hands.helps = 160;
    hands.words = $"hero {who}";
}
function NovaRulesHands_GoOnHelping(hands) {
    var over = !NovaPartyLight_IsOne(hands.helped);
    if (!over && --hands.helps > 0) return;
    global.NovaRules.held = [[], [], [], []];
    hands.helps = 0;
    if (over) NovaRulesHands_Played(hands, NovaHand.Helps);
    else if (++hands.stuck < 10) show_debug_message($"[hands] {hands.most - hands.left} {hands.last}: he cannot help him up. {NovaRulesHands_All()}");
}

// With his own buttons at a counter before him. He gets the money for it first
function NovaRulesHands_Buy(hands, who) {
    var there = [], made = [], thing = choose(["Potion", ItemClass.Potion, 1], ["Bombs", ItemClass.Bombs, 0], ["Arrows", ItemClass.Arrows, 0]);
    var had = NovaRulesHands_Purse();
    if (had < NovaHandsPrice) {
        Item_Consume(ItemClass.Rupee, 0, NovaHandsPrice * 3);
        NovaRulesHands_Add(hands.things, ItemClass.Rupee, 0, NovaRulesHands_Purse() - had); // with a pendant he finds more
    }
    global.Inventory.SlotEquiped = [-1, -1]; // no coupon in his hand
    with (all) array_push(there, id);
    NovaRules_Shop(thing[0], thing[2], NovaHandsPrice);
    with (all) if (!array_contains(there, id)) array_push(made, id);
    hands.buys = {who: who, thing: thing, made: made, purse: NovaRulesHands_Purse(), step: 0};
}
function NovaRulesHands_GoOnBuying(hands) {
    var buys = hands.buys, held = global.NovaRules.held;
    switch (++buys.step) {
        case 1: held[buys.who] = ["up"]; break;
        case 14: case 60: held[buys.who] = ["A"]; break;
        case 12: case 16: case 62: held[buys.who] = []; break;
    }
    if (buys.step < 70 || (buys.step < 600 && !NovaRulesHands_AllRest())) return;
    for (var i = 0; i < array_length(buys.made); i++) if (instance_exists(buys.made[i])) instance_destroy(buys.made[i], false);
    beyond_party_turn(buys.who);
    var paid = buys.purse - NovaRulesHands_Purse();
    beyond_party_turn(0);
    if (paid != 0 && paid != NovaHandsPrice) hands.torn++;
    if (paid != 0) {
        NovaRulesHands_Add(hands.things, ItemClass.Rupee, 0, -NovaHandsPrice);
        NovaRulesHands_Add(hands.things, buys.thing[1], buys.thing[2], 1);
        hands.words = $"hero {buys.who}: {buys.thing[0]}";
        NovaRulesHands_Played(hands, NovaHand.Buys);
    }
    hands.buys = undefined;
}
