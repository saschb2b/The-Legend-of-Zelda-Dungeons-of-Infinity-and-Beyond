// The inventory: one page per bag, what can be done with a thing, and the window of the flat view. These are oInventory's functions.
// Over the HD-2D picture NovaItems.gml draws all of it on one page and leads the arrows across it.
// The bags and what they do are the author's, in __Inventory. Status and Position of the main bag open and close the window.

enum NovaInventoryPage {
    Gear,
    Items,
    Bags,
    Treasure,
    Food,
    Pendants,
    Overflow // and one more for every further twelve
}

#macro NovaOverflowCells 12

function NovaInventory_Init() {
    W = 208;
    H = 112;
    X = oCamera.X + floor((CAM_W - W) / 2);
    Y = oCamera.Y + 64;
    Titles = ["GEAR", "ITEMS", "BAGS", "TREASURE", "FOOD", "PENDANTS", "OVERFLOW"];
    Pages = [];
    Page = NovaInventoryPage.Items;
    Cells = []; // the slots on the page, [bag, slot] each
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
    return global.Inventory.Bags[cell[0]].Slots[cell[1]];
}

// What found no place when the save of an older version was converted lies in slots behind the main bag
function NovaInventory_OverflowCells() {
    var main = global.Inventory.Bags[InventoryBag.Main];
    var cells = [];
    for (var slot = main.Rows * main.Columns; slot < main.SlotCount; slot++) {
        if (main.Slots[slot].ItemClass != -1) array_push(cells, [InventoryBag.Main, slot]);
    }
    return cells;
}

function NovaInventory_AddSlot() {
    var main = global.Inventory.Bags[InventoryBag.Main];
    var slot = new Inventory_InitBagSlot();
    slot.Ignore = true; // the game puts nothing into it
    array_push(main.Slots, slot);
    main.SlotCount++;
    return main.SlotCount - 1;
}

// Moves it into the main bag as soon as there is room
function NovaInventory_Unpack() {
    var main = global.Inventory.Bags[InventoryBag.Main];
    for (var slot = main.Rows * main.Columns; slot < main.SlotCount; slot++) {
        if (main.Slots[slot].ItemClass == -1) continue;
        var free = Inventory_FindEmptySlot(InventoryBag.Main);
        if (free == -1) return;
        Inventory_MoveSlot([InventoryBag.Main, slot], [InventoryBag.Main, free]);
    }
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
        case NovaInventoryPage.Bags: return [NovaInventory_BombCell(), [InventoryBag.Main, InventoryBag.Gems], [InventoryBag.Main, InventoryBag.Food], [InventoryBag.Main, InventoryBag.Pendants]];
        case NovaInventoryPage.Treasure: return NovaInventory_BagCells(InventoryBag.Gems);
        case NovaInventoryPage.Food: return NovaInventory_BagCells(InventoryBag.Food);
        case NovaInventoryPage.Pendants: return NovaInventory_BagCells(InventoryBag.Pendants);
    }
    var overflow = NovaInventory_OverflowCells();
    var first = (page - NovaInventoryPage.Overflow) * NovaOverflowCells;
    var part = [];
    for (var i = first; i < min(array_length(overflow), first + NovaOverflowCells); i++) array_push(part, overflow[i]);
    return part;
}

function NovaInventory_ColumnsOf(page) {
    switch (page) {
        case NovaInventoryPage.Items: return global.Inventory.Bags[InventoryBag.Main].Columns;
        case NovaInventoryPage.Bags: return 4;
    }
    return page >= NovaInventoryPage.Overflow ? 6 : 3;
}

function NovaInventory_Refresh() {
    var bags = global.Inventory.Bags;
    var overflow_pages = ceil(array_length(NovaInventory_OverflowCells()) / NovaOverflowCells);

    // The wizard takes the bag with all its slots, and then there is no page for them
    var carries = array_length(NovaInventory_CellsOf(NovaInventoryPage.Items)) > 0;
    Pages = carries ? [NovaInventoryPage.Gear, NovaInventoryPage.Items, NovaInventoryPage.Bags] : [NovaInventoryPage.Gear, NovaInventoryPage.Bags];
    if (bags[InventoryBag.Gems].Owns) array_push(Pages, NovaInventoryPage.Treasure);
    if (bags[InventoryBag.Food].Owns) array_push(Pages, NovaInventoryPage.Food);
    if (bags[InventoryBag.Pendants].Owns) array_push(Pages, NovaInventoryPage.Pendants);
    for (var i = 0; i < overflow_pages; i++) array_push(Pages, NovaInventoryPage.Overflow + i);

    var exists = false;
    for (var i = 0; i < array_length(Pages); i++) if (Pages[i] == Page) exists = true;
    if (!exists) Page = overflow_pages > 0 && Page >= NovaInventoryPage.Overflow ? NovaInventoryPage.Overflow
        : carries ? NovaInventoryPage.Items : NovaInventoryPage.Gear;

    Cells = NovaInventory_CellsOf(Page);
    Columns = NovaInventory_ColumnsOf(Page);
    Cell = clamp(Cell, 0, array_length(Cells) - 1);
    global.Inventory.SlotSelected = [Cells[Cell][0], Cells[Cell][1]];
}

function NovaInventory_Show(page) {
    Page = page;
    Cell = 0;
    MenuEnable = false;
    NovaInventory_Refresh();
    audio_play_sound_stopall(Sound_Text);
}

function NovaInventory_Turn(direction) {
    var count = array_length(Pages);
    var index = 0;
    for (var i = 0; i < count; i++) if (Pages[i] == Page) index = i;
    NovaInventory_Show(Pages[(index + direction + count) mod count]);
}

function NovaInventory_Close() {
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

// What can be done with the chosen thing, as the list of actions has it. Over the HD-2D picture its text is always there, so that needs none
function NovaInventory_Actions() {
    var item = NovaInventory_Selected();
    if (item.ItemClass == -1) return [false, false, false, false];
    var data = global.ItemData[item.ItemClass];
    return [data.CanEquip, data.CanUse && Item_CanUse(item.ItemClass, item.ItemIndex),
        (data.CanDrop && !oLink.InDoor_Facing) || (item.ItemClass == ItemClass.Sword && global.Level.Index == DungeonLevel.Start), !NovaHD_On()];
}

function NovaInventory_CanAct() {
    var actions = NovaInventory_Actions();
    return actions[0] || actions[1] || actions[2] || actions[3];
}

function NovaInventory_OpenMenu() {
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
    MenuSelectionIndex = 0;
    while (!MenuItemGrid[# 1, MenuSelectionIndex]) MenuSelectionIndex++;
    MenuEnable = true;
    audio_play_sound(Sound_TextDone, 1, false);
}

function NovaInventory_Equip() {
    global.Inventory.SlotEquiped = [Cells[Cell][0], Cells[Cell][1]];
    audio_play_sound(Sound_TextDone, 1, false);
}

function NovaInventory_Act() {
    var cell = Cells[Cell];
    var item = NovaInventory_Selected();
    var item_class = item.ItemClass;
    MenuEnable = false;

    switch (MenuSelectionIndex) {

        case 0: NovaInventory_Equip(); break;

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
                    MenuEnable = Item_CanUse(item_class, item.ItemIndex);
                    break;
            }
            break;

        case 2:
            var place = Item_DropPos();
            var dropped = ItemDrop(place[0], place[1], item_class, item.ItemIndex, item.Amount, ItemFrom.Inventory);
            dropped.Get_ShowDialogue = false;
            Inventory_DeleteSlot(cell);
            Inventory_Update();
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

function NovaInventory_Step() {
    if (global.Inventory.Bags[InventoryBag.Main].Status != InventoryBagStatus.Open) return;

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
        if (MenuEnable) MenuEnable = false;
        else NovaInventory_Close();
        input_clear_momentary(true);
        return;
    }

    var turn = NovaPage_Pressed("nova_bag_next") - NovaPage_Pressed("nova_bag_previous");
    if (turn != 0) {
        NovaInventory_Turn(turn);
        input_clear_momentary(true);
        return;
    }

    var move_x = input_check_pressed("right") - input_check_pressed("left");
    var move_y = input_check_pressed("down") - input_check_pressed("up");
    var confirm = input_check_pressed(NovaVerb_Confirm);

    if (MenuEnable) {
        if (move_x != 0) {
            do {
                MenuSelectionIndex = (MenuSelectionIndex + move_x + MenuItems) mod MenuItems;
            } until (MenuItemGrid[# 1, MenuSelectionIndex]);
            audio_play_sound(Sound_Text, 1, false);
        }
        if (confirm) NovaInventory_Act();
        return;
    }

    if (NovaHD_On() && (move_x != 0 || move_y != 0)) NovaItems_Move(move_x, move_y);
    else if (move_x != 0 || move_y != 0) {
        var before = Cell;
        Cell = clamp(clamp(Cell + move_y * Columns, 0, array_length(Cells) - 1) + move_x, 0, array_length(Cells) - 1);
        if (Cell != before) audio_play_sound_stopall(Sound_Text);
        NovaInventory_Refresh();
    }
    if (confirm) NovaInventory_OpenMenu();
    else if (NovaPage_Pressed("item")) {
        var item = NovaInventory_Selected();
        if (item.ItemClass != -1 && global.ItemData[item.ItemClass].CanEquip) NovaInventory_Equip();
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
    draw_set_alpha(alpha);
    draw_set_color(c_white);
    draw_sprite_stretched(sprite_index, 0, X, Y, W, H);
    draw_set_font(global.Font_Small);
    draw_set_halign(fa_center);
    draw_set_valign(fa_top);

    var center = X + W / 2;
    if (DB_Started) {
        draw_text(center, Y + 10, "ITEM INFO");
        draw_set_halign(fa_left);
        draw_set_alpha(1);
        return;
    }
    draw_text(center, Y + 10, NovaInventory_Heading());

    var left = X + floor((W - Columns * 24) / 2);
    var top = Y + 28;
    var equiped = global.Inventory.SlotEquiped;
    for (var i = 0; i < array_length(Cells); i++) {
        var bag = Cells[i][0];
        var slot = Cells[i][1];
        var px = left + (i mod Columns) * 24;
        var py = top + (i div Columns) * 24;
        draw_sprite(sInventory_Slot, 0, px, py);
        if (bag == InventoryBag.Bombs) NovaInventory_DrawItem(InventoryBag.Main, InventoryBag.Bombs, px, py);
        else NovaInventory_DrawItem(bag, slot, px, py);
        if (i == Cell) draw_sprite_stretched(sInventory_Selection, 0, px, py, 20, 20);
        if (bag == equiped[0] && slot == equiped[1]) {
            draw_set_color(c_yellow);
            draw_rectangle(px - 1, py - 1, px + 20, py + 20, true);
            draw_set_color(c_white);
        }
    }

    draw_set_font(global.Font_Small);
    draw_set_halign(fa_center);
    var item = NovaInventory_Selected();
    draw_text(center, Y + 78, item.ItemClass == -1 ? "EMPTY" : string_upper(Item_Name(item.ItemClass, item.ItemIndex, item.Amount)));

    if (MenuEnable) {
        var menu_x = X + floor((W - MenuStrW) / 2);
        draw_set_halign(fa_left);
        for (var i = 0; i < MenuItems; i++) {
            draw_set_color(MenuItemGrid[# 1, i] ? c_white : c_dkgray);
            draw_text(menu_x + MenuItemPos[i], Y + 93, MenuItemGrid[# 0, i]);
        }
        draw_set_color(c_white);
        draw_sprite_stretched(sInventory_Selection, 0, menu_x + MenuItemPos[MenuSelectionIndex] - 2, Y + 90, MenuItemW[MenuSelectionIndex] + 3, 12);
        draw_set_halign(fa_center);
    } else if (Cells[Cell][0] == equiped[0] && Cells[Cell][1] == equiped[1]) draw_text(center, Y + 93, "EQUIPPED");
    else if (Page >= NovaInventoryPage.Overflow) draw_text(center, Y + 93, "USE OR DROP TO FREE SPACE");

    if (global.Cursed) {
        draw_text(center, Y + H + 5, "CURSED: " + string_upper(string_replace(global.CurseEffectStr, "\\", " ")));
        draw_text(center, Y + H + 15, string_upper(string_replace(global.CurseTaskStr, "\\", " ")) + " (" + string(global.CurseTaskCount) + ")");
    }
    draw_set_halign(fa_left);
    draw_set_alpha(1);
}

// The author's drawing of an item with its number, at our place instead of the slot's own
function NovaInventory_DrawItem(bag, slot, px, py) {
    var place = global.Inventory.Bags[bag].Slots[slot];
    Inventory_DrawItem(bag, slot, px - oCamera.X - place.X, py - oCamera.Y - place.Y);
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
    if (MenuEnable) return MenuItemGrid[# 0, MenuSelectionIndex];
    var item_class = NovaInventory_Selected().ItemClass;
    if (item_class == -1) return "";
    return NovaInventory_PageOf(item_class) != -1 ? "OPEN" : "ACTIONS";
}

function NovaInventory_Heading() {
    var part = Page - NovaInventoryPage.Overflow;
    if (part < 0) return Titles[Page];
    var several = Pages[array_length(Pages) - 1] > NovaInventoryPage.Overflow;
    return Titles[NovaInventoryPage.Overflow] + (several ? " " + string(part + 1) : "");
}

function NovaInventory_Pager(layout) {
    var font = draw_get_font();
    draw_set_font(global.Font_Small);
    // The buttons stay where they are on every page, so the widest title counts
    var heading_width = string_width(Titles[NovaInventoryPage.Overflow] + " 2");
    for (var i = 0; i < array_length(Titles); i++) heading_width = max(heading_width, string_width(Titles[i]));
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
    var item_class = NovaInventory_Selected().ItemClass;
    var action = info ? "MORE" : NovaInventory_Action();
    var prompts = [
        {binding: NovaPage_Binding("item"), label: "EQUIP", visible: !info && !MenuEnable && item_class != -1 && global.ItemData[item_class].CanEquip},
        {binding: NovaBinding(NovaVerb_Confirm), label: action, reserve: "ACTIONS", visible: info ? global.DB_Inst.LinesLeft > 3 : action != ""},
        {binding: NovaBinding(NovaVerb_Back), label: "CLOSE", visible: true}
    ];
    var font = draw_get_font();
    draw_set_font(global.Font_Small);
    var scale = layout.scale;
    prompts = NovaHintRow(prompts, layout.right, layout.footer_y, scale, scale, 12 * scale, 8 * scale, layout.footer_width);
    draw_set_font(font);
    return prompts;
}

function NovaInventory_Prompts(layout) {
    draw_set_font(global.Font_Small);
    draw_set_alpha(NovaInventory_Alpha());
    if (!NovaInventory_Info()) {
        var pager = NovaInventory_Pager(layout);
        for (var i = 0; i < array_length(pager); i++) {
            var prompt = pager[i];
            NovaPromptDraw(prompt.binding, "", prompt.x, prompt.y, prompt.scale, prompt.scale, prompt.size);
        }
    }
    var prompts = NovaInventory_Footer(layout);
    for (var i = 0; i < array_length(prompts); i++) NovaHintDraw(prompts[i]);
    draw_set_alpha(1);
}
