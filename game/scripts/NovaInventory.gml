// The inventory: one page per bag, what can be done with a thing, and the window of the flat view. These are oInventory's functions.
// Over the HD-2D picture NovaItems.gml draws all of it on one page and leads the arrows across it.
// The bags and what they do are the author's, in __Inventory. Status and Position of the main bag open and close the window.

enum NovaInventoryPage {
    Gear,
    Items,
    Bags,
    Treasure,
    Food,
    Pendants
}

function NovaInventory_Init() {
    W = 208;
    H = 112;
    X = oCamera.X + floor((CAM_W - W) / 2);
    Y = oCamera.Y + 64;
    Titles = SayAll("play.bag.pages");
    Pages = [];
    Page = NovaInventoryPage.Items;
    Content = Page; // the page in the large panel of the HD-2D view
    Purse = undefined; // a gift of rupees, while its amount is being chosen
    Cells = []; // [bag, slot] each, or undefined for the purse, which has no item slot
    Cell = 0;
    Columns = 5;
    Inventory_Update();
    NovaInventory_Refresh();
    NovaItems_Init();
}

function NovaInventory_Free() {
    NovaUI_FreeBackdrop();
}

function NovaInventory_Alpha() { return global.Inventory.Bags[InventoryBag.Main].Position; }

// The item in the chosen cell
function NovaInventory_Selected() {
    var cell = Cells[Cell];
    if (cell == undefined) return {ItemClass: -1};
    return global.Inventory.Bags[cell[0]].Slots[cell[1]];
}

function NovaInventory_BagCells(bag) {
    var cells = [];
    for (var slot = 0; slot < global.Inventory.Bags[bag].SlotCount; slot++) array_push(cells, [bag, slot]);
    return cells;
}

// The gear lies in its bag in the order it was found, but every piece has its own place on the page
function NovaInventory_GearCells() {
    var places = [ItemClass.Sword, ItemClass.Shield, ItemClass.Tunic, ItemClass.Gloves, ItemClass.Lamp, ItemClass.ArrowQuiver];
    var slots = global.Inventory.Bags[InventoryBag.Gear].Slots;
    var cells = array_create(6, -1);
    var rest = [];
    for (var slot = 0; slot < 6; slot++) {
        var place = 0;
        while (place < 6 && places[place] != slots[slot].ItemClass) place++;
        if (place < 6) cells[place] = [InventoryBag.Gear, slot];
        else array_push(rest, slot);
    }
    var used = 0;
    for (var place = 0; place < 6; place++) {
        if (!is_array(cells[place])) cells[place] = [InventoryBag.Gear, rest[used++]];
    }
    return cells;
}

// The bomb bag has a single slot, so its cell stands for the bombs in it
function NovaInventory_BombCell() {
    var bombs = global.Inventory.Bags[InventoryBag.Bombs].Slots[0];
    return bombs.ItemClass != -1 ? [InventoryBag.Bombs, 0] : [InventoryBag.Main, InventoryBag.Bombs];
}

function NovaInventory_CellsOf(page) {
    switch (page) {
        case NovaInventoryPage.Gear: return NovaInventory_GearCells();
        case NovaInventoryPage.Items:
            var main = global.Inventory.Bags[InventoryBag.Main];
            var cells = [];
            for (var slot = main.Columns; slot < main.Rows * main.Columns; slot++) {
                if (!main.Slots[slot].Locked) array_push(cells, [InventoryBag.Main, slot]);
            }
            return cells;
        case NovaInventoryPage.Bags:
            var bags = [NovaInventory_BombCell(), [InventoryBag.Main, InventoryBag.Gems], [InventoryBag.Main, InventoryBag.Food], [InventoryBag.Main, InventoryBag.Pendants]];
            if (NovaParty_IsOn()) array_push(bags, undefined);
            return bags;
        case NovaInventoryPage.Treasure: return NovaInventory_BagCells(InventoryBag.Gems);
        case NovaInventoryPage.Food: return NovaInventory_BagCells(InventoryBag.Food);
        case NovaInventoryPage.Pendants: return NovaInventory_BagCells(InventoryBag.Pendants);
    }
}

function NovaInventory_ColumnsOf(page) {
    switch (page) {
        case NovaInventoryPage.Items: return global.Inventory.Bags[InventoryBag.Main].Columns;
        case NovaInventoryPage.Bags: return NovaParty_IsOn() ? 5 : 4;
    }
    return 3;
}

function NovaInventory_Refresh() {
    var bags = global.Inventory.Bags;

    // The wizard takes the bag with all its slots, and then there is no page for them
    var carries = array_length(NovaInventory_CellsOf(NovaInventoryPage.Items)) > 0;
    Pages = carries ? [NovaInventoryPage.Gear, NovaInventoryPage.Items, NovaInventoryPage.Bags] : [NovaInventoryPage.Gear, NovaInventoryPage.Bags];
    if (bags[InventoryBag.Gems].Owns) array_push(Pages, NovaInventoryPage.Treasure);
    if (bags[InventoryBag.Food].Owns) array_push(Pages, NovaInventoryPage.Food);
    if (bags[InventoryBag.Pendants].Owns) array_push(Pages, NovaInventoryPage.Pendants);

    var exists = false;
    for (var i = 0; i < array_length(Pages); i++) if (Pages[i] == Page) exists = true;
    if (!exists) Page = carries ? NovaInventoryPage.Items : NovaInventoryPage.Gear;

    Cells = NovaInventory_CellsOf(Page);
    Columns = NovaInventory_ColumnsOf(Page);
    Cell = clamp(Cell, 0, array_length(Cells) - 1);
    if (!NovaPurse_Selected()) global.Inventory.SlotSelected = [Cells[Cell][0], Cells[Cell][1]];
    Content = NovaItems_Content();
}

function NovaInventory_Show(page, first = 0) {
    Page = page;
    Cell = first;
    MenuEnable = false;
    NovaInventory_Refresh();
    audio_play_sound_stopall(Sound_Text);
}

function NovaInventory_Turn(direction) {
    var count = array_length(Pages);
    var index = 0;
    for (var i = 0; i < count; i++) if (Pages[i] == Page) index = i;
    NovaInventory_Show(Pages[(index + direction + count) mod count], direction > 0 && NovaPurse_ShowsWay() ? NovaPurseCell : 0);
}

function NovaInventory_Close() {
    Purse = undefined;
    global.Inventory.Bags[InventoryBag.Main].Status = InventoryBagStatus.Closing;
    if (!audio_is_playing(Sound_Throw)) audio_play_sound(Sound_Throw, 1, false);
}

// The page a bag opens, or -1
function NovaInventory_PageOf(item_class) {
    switch (item_class) {
        case ItemClass.GemBag: return NovaInventoryPage.Treasure;
        case ItemClass.FoodBag: return NovaInventoryPage.Food;
        case ItemClass.PendantBag: return NovaInventoryPage.Pendants;
    }
    return -1;
}

// Whether the chosen thing lies on the item button
function NovaInventory_IsInHand() {
    if (NovaPurse_Selected()) return false;
    var equiped = global.Inventory.SlotEquiped;
    return Cells[Cell][0] == equiped[0] && Cells[Cell][1] == equiped[1];
}

function NovaInventory_CanEquip() {
    var item_class = NovaInventory_Selected().ItemClass;
    return item_class != -1 && global.ItemData[item_class].CanEquip && !NovaInventory_IsInHand();
}

// Without enough magic a ring, the cape and a medallion only make a sound
function NovaInventory_CanUse(item = NovaInventory_Selected()) {
    return item.ItemClass != -1 && global.ItemData[item.ItemClass].CanUse && Item_CanUse(item.ItemClass, item.ItemIndex) && NovaInventory_HasMagic(item.ItemClass);
}

// The amounts are those of Inventory_UseItem
function NovaInventory_HasMagic(item_class) {
    var needs = 0;
    switch (item_class) {
        case ItemClass.Ring: needs = 8; break;
        case ItemClass.Cape: needs = 1; break;
        case ItemClass.Medallion: needs = MAGICAMOUNT_QUARTER; break;
        default: return true;
    }
    return MagicUse(needs, true) > 0;
}

// What can be done with the chosen thing, as the list of actions has it. Over the HD-2D picture its text is always there, so that needs none
function NovaInventory_Actions() {
    var item = NovaInventory_Selected();
    if (item.ItemClass == -1) return [false, false, false, false];
    return [NovaInventory_CanEquip(), NovaInventory_CanUse(),
        NovaInventory_CanDrop(item), !NovaPartyWire_SeesHD()];
}

// Both the sword button and its picture ask this before putting down what Link carries.
function NovaInventory_CanPutDown() {
    var held = oLink.ItemHolding;
    if (held == noone || !instance_exists(held) || oLink.InDoor_Facing) return false;
    switch (held.object_index) {
        case oBomb: return !held.Red;
        case oOrb:
        case oGem:
        case oWishStone: return true;
    }
    return false;
}

function NovaInventory_CanDrop(item) {
    return (global.ItemData[item.ItemClass].CanDrop && !oLink.InDoor_Facing) || (item.ItemClass == ItemClass.Sword && global.Level.Index == DungeonLevel.Start);
}

function NovaInventory_CanAct() {
    var actions = NovaInventory_Actions();
    return actions[0] || actions[1] || actions[2] || actions[3];
}

// What can be used up or dropped has a word before that, so that whoever presses the button twice loses nothing. If it is not "Equip", it only tells
// how the thing is
function NovaInventory_FirstAction(actions) {
    if (actions[0] || !(actions[1] || actions[2])) return Say("play.bag.equip");
    return NovaInventory_IsInHand() ? Say("play.bag.equipped") : Say("play.bag.keep");
}

// Whether this entry of the open list does nothing but close it
function NovaInventory_OnlyTells(index) { return index == 0 && beyond_key(MenuItemGrid[# 0, 0]) != "play.bag.equip"; }

function NovaInventory_OpenMenu() {
    if (NovaPurse_Selected()) return NovaPurse_Open();
    var item = NovaInventory_Selected();
    if (item.ItemClass == -1) return;

    var page = NovaInventory_PageOf(item.ItemClass);
    if (page != -1) {
        NovaInventory_Show(page);
        return;
    }

    if (!NovaInventory_CanAct()) return;
    var actions = NovaInventory_Actions();
    for (var i = 0; i < MenuItems; i++) MenuItemGrid[# 1, i] = actions[i];
    MenuItemGrid[# 0, 0] = NovaInventory_FirstAction(actions);
    if (NovaInventory_OnlyTells(0)) MenuItemGrid[# 1, 0] = true;
    MenuSelectionIndex = 0;
    while (!MenuItemGrid[# 1, MenuSelectionIndex]) MenuSelectionIndex++;
    MenuEnable = true;
    audio_play_sound(Sound_TextDone, 1, false);
}

function NovaInventory_Equip(cell = Cells[Cell]) {
    global.Inventory.SlotEquiped = [cell[0], cell[1]];
    audio_play_sound(Sound_TextDone, 1, false);
}

// What Link gets goes onto the item button by itself as long as nothing is there. A coupon does nothing with that button, but the next shop would take it
function NovaInventory_FillHand(slot) {
    var item_class = global.Inventory.Bags[slot[0]].Slots[slot[1]].ItemClass;
    if (Inventory_NoItemIsEquiped && item_class != -1 && item_class != ItemClass.Coupon && global.ItemData[item_class].CanEquip) global.Inventory.SlotEquiped = [slot[0], slot[1]];
}

// Why a thing that he has just got lies behind him: for two seconds the same words as when he stands on one that does not fit. A function of oLink
function NovaInventory_TellNoRoom(item_class) {
    if (!instance_exists(InventoryFullInst)) InventoryFullInst = instance_create_layer(0, 0, "System", oInventoryFull);
    InventoryFullInst.Stays = 120;
    InventoryFullInst.MaxedOut = (item_class == ItemClass.Bombs || item_class == ItemClass.Arrows)
        && global.Inventory.ItemData[item_class].Amount[0] >= Inventory_MaxAmount(item_class);
}

// What is in this cell lies beside him. Of what he wears he has the one before it again, if there have been two of us
function NovaInventory_Drop(cell) {
    var item = global.Inventory.Bags[cell[0]].Slots[cell[1]], item_class = item.ItemClass, place = Item_DropPos();
    var dropped = ItemDrop(place[0], place[1], item_class, item.ItemIndex, item.Amount, ItemFrom.Inventory);
    dropped.Get_ShowDialogue = false;
    if (global.ItemData[item_class].Type == ItemType.Inv_Upg) NovaPartyBags_TakeOff(item_class);
    else Inventory_DeleteSlot(cell);
    Inventory_Update();
    return dropped;
}

function NovaInventory_Act() {
    var cell = Cells[Cell];
    var item = NovaInventory_Selected();
    var item_class = item.ItemClass;
    MenuEnable = false;

    switch (MenuSelectionIndex) {

        case 0: if (NovaInventory_CanEquip()) NovaInventory_Equip(); break;

        case 1:
            if (!Inventory_UseItem(cell, true)) {
                MenuEnable = true;
                break;
            }
            audio_play_sound(Sound_TextDone, 1, false);
            switch (item_class) {
                case ItemClass.Bombs: // Link holds these over his head
                case ItemClass.Orb:
                case ItemClass.Star:
                case ItemClass.Gem:
                case ItemClass.WishStone:
                    global.Inventory.Bags[InventoryBag.Main].Status = InventoryBagStatus.Closing;
                    break;
                case ItemClass.Cape:
                    global.Inventory.SlotEquiped = [cell[0], cell[1]];
                    global.Inventory.Bags[InventoryBag.Main].Status = InventoryBagStatus.Closing;
                    break;
                case ItemClass.Ring: // mostly used several times in a row
                    MenuEnable = NovaInventory_CanUse();
                    break;
            }
            break;

        case 2:
            NovaInventory_Drop(cell);
            audio_play_sound(Sound_TextDone, 1, false);
            break;

        case 3:
            global.DB_Inst = instance_create_layer(0, 0, "System", oDialogueBox);
            global.DB_Inst.depth = depth - 1;
            global.DB_Inst.Y = Y + 28 - oCamera.Y;
            global.DB_Inst.ShowBox = false;
            global.DB_Inst.IsMenu = true;
            global.DB_Inst.Script = DBScript_Info;
            DB_Started = true;
            break;
    }

    NovaInventory_Refresh();
}

// The cell that the arrow leads to in the window of the flat view. Above the first row and below the last one there is none, and a last row that is
// shorter is entered at its end
function NovaInventory_Beside(way) {
    var last = array_length(Cells) - 1;
    var below = Cell + way.y * Columns;
    if (way.y > 0 && Cell div Columns < last div Columns) below = min(below, last);
    return below < 0 || below > last ? Cell : clamp(below + way.x, 0, last);
}

// It listens while the window still opens: a thumb that knows the way does not wait for the picture, and would take the thing before the one it means.
// In the very first step START is only the button that opened it
function NovaInventory_Step() {
    var main = global.Inventory.Bags[InventoryBag.Main];
    if (main.Position == 0 || (main.Status != InventoryBagStatus.Opening && main.Status != InventoryBagStatus.Open)) return;

    if (DB_Started) {
        if (!instance_exists(global.DB_Inst)) DB_Started = false;
        return;
    }
    if (instance_exists(global.DB_Inst)) return;

    if (input_check_pressed("menu_access") || NovaPage_ClosesInventory() || keyboard_check_pressed(vk_escape)) {
        NovaInventory_Close();
        input_clear_momentary(true);
        return;
    }
    if (input_check_pressed(NovaVerb_Back)) {
        if (Purse != undefined) Purse = undefined;
        else if (MenuEnable) MenuEnable = false;
        else NovaInventory_Close();
        input_clear_momentary(true);
        return;
    }

    if (Page == NovaInventoryPage.Bags && Columns != NovaInventory_ColumnsOf(Page)) {
        Purse = undefined;
        NovaInventory_Refresh();
        return;
    }
    var tap = NovaPartyWire_Tapped(beyond_party_now());
    var turn = NovaPage_Pressed("nova_bag_next") - NovaPage_Pressed("nova_bag_previous");
    if (Purse != undefined) return NovaPurse_Step(turn, tap);
    if (tap >= NovaWireTap.Thing && tap < NovaWireTap.Action) {
        var page = (tap - NovaWireTap.Thing) div 32, cell = (tap - NovaWireTap.Thing) mod 32;
        if (array_get_index(Pages, page) < 0 || cell >= array_length(NovaInventory_CellsOf(page))) return;
        if (Page == page && Cell == cell && !MenuEnable) NovaInventory_OpenMenu();
        else NovaTap_Select(page, cell);
        return;
    }
    if (MenuEnable && tap >= NovaWireTap.Action && tap < NovaWireTap.Action + MenuItems && MenuItemGrid[# 1, tap - NovaWireTap.Action]) {
        MenuSelectionIndex = tap - NovaWireTap.Action;
        NovaInventory_Act();
        return;
    }
    if (turn != 0) {
        NovaInventory_Turn(turn);
        input_clear_momentary(true);
        return;
    }

    var way = NovaWay(true);
    var confirm = input_check_pressed(NovaVerb_Confirm);

    if (MenuEnable) {
        if (way.x != 0) {
            do {
                MenuSelectionIndex = (MenuSelectionIndex + way.x + MenuItems) mod MenuItems;
            } until (MenuItemGrid[# 1, MenuSelectionIndex]);
            audio_play_sound(Sound_Text, 1, false);
        }
        if (confirm) NovaInventory_Act();
        return;
    }

    if (NovaPartyWire_SeesHD() && (way.x != 0 || way.y != 0)) NovaItems_Move(way.x, way.y);
    else if (way.x != 0 || way.y != 0) {
        var before = Cell;
        Cell = NovaInventory_Beside(way);
        if (Cell != before) audio_play_sound_stopall(Sound_Text);
        NovaInventory_Refresh();
    }
    if (NovaPurse_Selected()) {
        if (confirm) NovaPurse_Open();
        return;
    }
    var gift = NovaPartyBags_Gift(Cells[Cell]);
    if (confirm) NovaInventory_OpenMenu();
    else if (NovaPage_Pressed("item") && NovaInventory_CanEquip()) NovaInventory_Equip();
    else if (gift != undefined && input_check_pressed("map")) {
        NovaPartyBags_Give(Cells[Cell], gift);
        NovaInventory_Refresh();
    }
}

// Opens and closes the window, once per step
function NovaInventory_Fade() {
    var main = global.Inventory.Bags[InventoryBag.Main];
    if (main.Status == InventoryBagStatus.Opening) {
        main.Position = min(1, main.Position + OpenSpeed);
        if (main.Position == 1) main.Status = InventoryBagStatus.Open;
    } else if (main.Status == InventoryBagStatus.Closing) {
        main.Position = max(0, main.Position - OpenSpeed);
        if (main.Position == 0) {
            main.Status = InventoryBagStatus.Closed;
            instance_destroy();
        }
    }
}

function NovaInventory_Draw() {
    var alpha = NovaInventory_Alpha();
    draw_set_alpha(alpha * 0.6);
    draw_set_color(c_black);
    draw_rectangle(oCamera.X, oCamera.Y, oCamera.X + CAM_W, oCamera.Y + CAM_H, false);
    draw_set_color(c_white);
    if (Purse != undefined) {
        draw_set_alpha(1);
        return;
    }
    draw_set_alpha(alpha);
    draw_sprite_stretched(sprite_index, 0, X, Y, W, H);
    draw_set_font(global.Font_Small);
    draw_set_halign(fa_center);
    draw_set_valign(fa_top);

    var center = X + W / 2;
    if (DB_Started) {
        draw_text(center, Y + 10, beyond_capitals(Say("play.bag.info.title")));
        draw_set_halign(fa_left);
        draw_set_alpha(1);
        return;
    }
    draw_text(center, Y + 10, beyond_capitals(Titles[Page]));

    var left = X + floor((W - Columns * 24) / 2);
    var top = Y + 28;
    var equiped = global.Inventory.SlotEquiped;
    for (var i = 0; i < array_length(Cells); i++) {
        var px = left + (i mod Columns) * 24;
        var py = top + (i div Columns) * 24;
        draw_sprite(sInventory_Slot, 0, px, py);
        if (Cells[i] == undefined) draw_sprite(sItem_Rupee, 2, px + 10, py + 17);
        else if (Cells[i][0] == InventoryBag.Bombs) NovaInventory_DrawItem(InventoryBag.Main, InventoryBag.Bombs, px, py);
        else NovaInventory_DrawItem(Cells[i][0], Cells[i][1], px, py);
        if (alpha >= 1 && !instance_exists(oDialogueBox)) NovaTap_Thing(Page, i, NovaTap_RoomPlace(px - 2, py - 2, 24, 24));
        if (i == Cell) draw_sprite_stretched(sInventory_Selection, 0, px, py, 20, 20);
        if (Cells[i] != undefined && Cells[i][0] == equiped[0] && Cells[i][1] == equiped[1]) {
            draw_set_color(c_yellow);
            draw_rectangle(px - 1, py - 1, px + 20, py + 20, true);
            draw_set_color(c_white);
        }
    }

    draw_set_font(global.Font_Small);
    draw_set_halign(fa_center);
    var item = NovaInventory_Selected();
    if (NovaPurse_Selected()) {
        draw_text(center, Y + 78, beyond_capitals(NovaPurse_Label()));
        if (NovaPurse_TooFar()) draw_text(center, Y + 93, beyond_capitals(Say("play.bag.move_closer")));
    } else draw_text(center, Y + 78, beyond_capitals(item.ItemClass == -1 ? Say("play.bag.empty") : Item_Name(item.ItemClass, item.ItemIndex, item.Amount)));

    if (MenuEnable) {
        var gap = string_width("   ");
        var wide = -gap;
        var finger = NovaTap_RoomFinger(), beside = []; // on the glass of a phone they stand as far from each other as it needs
        for (var i = 0; i < MenuItems; i++) {
            var width = string_width(beyond_capitals(MenuItemGrid[# 0, i]));
            beside[i] = ceil(max(0, finger[0] - width - gap) / 2);
            wide += width + gap + 2 * beside[i];
        }
        var menu_x = X + floor((W - wide) / 2);
        var tap = NovaTouch_There() ? {y: Y + 78, height: max(30, finger[1])} : {y: Y + 86, height: 20};
        draw_set_halign(fa_left);
        for (var i = 0; i < MenuItems; i++) {
            var label = beyond_capitals(MenuItemGrid[# 0, i]);
            var width = string_width(label);
            var around = max(4, (finger[0] - width) / 2);
            menu_x += beside[i];
            if (NovaTap_Action(i, NovaTap_RoomPlace(menu_x - around, tap.y, width + 2 * around, tap.height)) == NovaPress.Down) NovaTap_DrawPress(menu_x - 2, Y + 90, width + 3, 12);
            draw_set_color(MenuItemGrid[# 1, i] ? c_white : c_dkgray);
            draw_text(menu_x, Y + 93, label);
            draw_set_color(c_white);
            if (i == MenuSelectionIndex) draw_sprite_stretched(sInventory_Selection, 0, menu_x - 2, Y + 90, width + 3, 12);
            menu_x += width + gap + beside[i];
        }
        draw_set_halign(fa_center);
    } else if (NovaInventory_IsInHand()) draw_text(center, Y + 93, beyond_capitals(Say("play.bag.equipped")));

    if (global.Cursed) {
        draw_text(center, Y + H + 5, beyond_capitals(NovaWords_Plain(string_replace_all(Say("play.curse.cursed", {effect: global.CurseEffectStr}), "\n", " "))));
        draw_text(center, Y + H + 15, beyond_capitals(NovaWords_Plain(string_replace_all(Say("play.curse.flat", {task: global.CurseTaskStr, count: global.CurseTaskCount}), "\n", " "))));
    }
    draw_set_halign(fa_left);
    draw_set_alpha(1);
}

// The author's drawing of an item with its number, at our place instead of the slot's own
function NovaInventory_DrawItem(bag, slot, px, py) {
    var place = global.Inventory.Bags[bag].Slots[slot];
    Inventory_DrawItem(bag, slot, px - oCamera.X - place.X, py - oCamera.Y - place.Y);
}

// On a shared touch screen the buttons are laid out for the whole phone. Each inventory has only its hero's part of it.
// Keep the page between the buttons, including after a turn of the phone while a gift is open.
function NovaInventory_BeginPage() {
    var part = NovaTouch_Part(), wide = window_get_width(), high = window_get_height();
    if (NovaParty_IsOn() && !beyond_party_apart() && NovaTouch_There() && (part[2] > wide || part[3] > high)) {
        NovaTouch_Need(NovaMenu_Verbs());
        var free = NovaTouch_Free(NovaSidesButtons, high);
        NovaUI_BeginPage(0, free[0], wide, max(1, free[1] - free[0]));
    } else {
        NovaUI_BeginPage(part[0], part[1], part[2], part[3]);
        NovaMenu_Fit();
    }
}

// ---- Hints, drawn over the finished picture (NovaPicture)

// The text about an item is open
function NovaInventory_Info() {
    return instance_exists(oInventory) && oInventory.DB_Started && instance_exists(global.DB_Inst) && global.DB_Inst.Script == oInventory.DBScript_Info;
}

// The strip with hearts and counters stays over the window of the flat view
function NovaInventory_ShowsHUD() {
    return instance_exists(oInventory) && !NovaHD_On() && !instance_exists(oMenu_Game) && (!instance_exists(oDialogueBox) || NovaInventory_Info()) && !global.ArcadeVP_Show;
}

function NovaInventory_Action() {
    if (NovaPurse_Selected()) return NovaPurse_CanGive() ? Say("menus.hint.open") : "";
    if (MenuEnable) return NovaInventory_OnlyTells(MenuSelectionIndex) ? "" : MenuItemGrid[# 0, MenuSelectionIndex];
    var item_class = NovaInventory_Selected().ItemClass;
    if (item_class == -1) return "";
    return NovaInventory_PageOf(item_class) != -1 ? Say("menus.hint.open") : Say("play.bag.actions");
}

function NovaInventory_Pager(layout) {
    var font = draw_get_font();
    draw_set_font(global.Font_Small);
    // The buttons stay where they are on every page, so the widest title counts
    var heading_width = 0;
    for (var i = 0; i < array_length(Titles); i++) heading_width = max(heading_width, string_width(beyond_capitals(Titles[i])));
    var bindings = [NovaPage_Binding("nova_bag_previous"), NovaPage_Binding("nova_bag_next")];
    // The title is part of the game's picture, the buttons have the square pixels of the screen
    var scale = layout.scale;
    var size = 12 * scale;
    var widths = [NovaPromptWidth(bindings[0], "", scale, size), NovaPromptWidth(bindings[1], "", scale, size)];
    var center = layout.world_left + round((X - oCamera.X + W / 2) * layout.world_x);
    var offset = ceil((heading_width / 2 + 8) * layout.world_x);
    var py = layout.world_top + round((Y - oCamera.Y + 14) * layout.world_y);
    draw_set_font(font);
    return [
        {binding: bindings[0], x: center - offset - widths[0], y: py, width: widths[0], size: size, scale: scale},
        {binding: bindings[1], x: center + offset, y: py, width: widths[1], size: size, scale: scale}
    ];
}

function NovaInventory_Footer(layout) {
    var info = NovaInventory_Info();
    var action = beyond_capitals(info ? Say("menus.hint.more") : NovaInventory_Action());
    var gift = info || MenuEnable || NovaPurse_Selected() ? undefined : NovaPartyBags_Gift(Cells[Cell]), whom = gift == undefined ? undefined : NovaPartyBags_Whom(gift), give = beyond_capitals(Say("play.bag.give"));
    var prompts = [
        {binding: NovaPage_Binding("item"), label: beyond_capitals(Say("play.bag.equip")), visible: !info && !MenuEnable && NovaInventory_CanEquip()},
        {binding: NovaBinding(NovaVerb_Confirm), label: action, reserve: beyond_capitals(Say("play.bag.actions")), visible: info ? global.DB_Inst.LinesLeft > 3 : action != ""},
        {binding: NovaBinding("map"), label: give, reserve: give + (whom == undefined ? "" : "       "), visible: gift != undefined, who: whom},
        {binding: NovaBinding(NovaVerb_Back), label: beyond_capitals(Say("menus.hint.close")), visible: true}
    ];
    var font = draw_get_font();
    draw_set_font(global.Font_Small);
    prompts = NovaHint_FlatRow(prompts, layout);
    // Above BAG, which closes the window, too, where that lies on the lower edge of the picture
    var last = NovaTouch_Free([NovaTouch.Select, NovaTouch.Start], layout.screen_height)[1];
    if (last < layout.screen_height) for (var i = 0; i < array_length(prompts); i++) prompts[i].y = min(layout.footer_y, last - 8 * layout.scale);
    draw_set_font(font);
    return prompts;
}

function NovaInventory_Prompts(layout) {
    if (Purse != undefined) return NovaPurse_Draw();
    draw_set_font(global.Font_Small);
    draw_set_alpha(NovaInventory_Alpha());
    NovaTouch_Need(NovaMenu_Verbs());
    if (!NovaInventory_Info()) {
        var pager = NovaInventory_Pager(layout);
        for (var i = 0; i < array_length(pager); i++) {
            var prompt = pager[i];
            // Keep the page button in its usual place. The other actions have the whole footer to themselves.
            if (i == 1 && NovaPurse_ShowsWay()) {
                var way = NovaPurse_Way(), words = beyond_capitals(way.label);
                var left = prompt.x + prompt.width + 4 * prompt.scale;
                var right = layout.world_left + (X - oCamera.X + W - 6) * layout.world_x;
                var scale_x = clamp((right - left) / max(1, string_width(words)), 0, prompt.scale);
                NovaPromptLabelDraw(words, left, prompt.y, scale_x, prompt.scale);
                prompt.width = left - prompt.x + string_width(words) * scale_x;
                prompt.wire = way.wire;
            }
            NovaTap_FlatHint(prompt);
            NovaPromptDraw(prompt.binding, "", prompt.x, prompt.y, prompt.scale, prompt.scale, prompt.size);
        }
    }
    var prompts = array_filter(NovaInventory_Footer(layout), function(prompt) { return prompt.visible; });
    NovaTap_FlatHints(prompts);
    for (var i = 0; i < array_length(prompts); i++) {
        NovaHintDraw(prompts[i]);
        if (prompts[i][$ "who"] == undefined) continue;
        var scale = prompts[i].scale_x, alpha = draw_get_alpha(); // before the word: here a button stands behind it
        NovaUI_Begin(0, 0, scale);
        NovaPartyStatus_Stones(prompts[i].x / scale - 11, prompts[i].y / scale + (prompts[i].who > 1 ? 3.5 : 0), prompts[i].who, alpha);
        NovaUI_End();
        draw_set_alpha(alpha);
    }
    draw_set_alpha(1);
}
