// The items over the HD-2D picture, all on one page: the hero with what he wears, what he carries, his bags, and below them what the
// chosen thing does. What an open bag holds lies where the items lie. L and R lead from one part to the next, and the arrows go wherever
// the eye goes, also from one part into another. In a high window the hero has the upper part for himself, and the things below him are larger.
// These are functions of oInventory. Which cells there are and what happens to them: NovaInventory.gml. The flat view has its window.

function NovaItems_Init() {
    Hearts = NovaStatus_New();
    Shown = NovaInventoryPage.Items; // the page whose cells lie in the large panel
    Leaving = Shown;
    Turning = {part: 1, time: current_time};
    Lifts = array_create(Inventory_Bags * 64, 0); // how far each thing is lifted off its slot, 0 to 1
    LiftTime = current_time;
    Hand = NovaUI_NewCursor();
    Buttons = NovaUI_NewMotion();
    ButtonLight = NovaUI_NewCursor();
    Covering = NovaUI_NewMotion(); // a message of the game over the page
    Higher = 0; // so many units more than others has the page as it was drawn last (NovaMenu_Grow)
}

// ---- Where everything lies

#macro NovaItemsHigher 150

// The two upper panels as [x, y, width, height], the feet of the hero and his size, the line above the bags and what stands beside them
function NovaItems_Layout() {
    if (Higher <= 0) return {hero: [25, 12, 118, 138], x: 84, y: 102, size: 1.875, hearts_y: 121, carried: [151, 12, 224, 138], line_y: 106.5, purse_x: 331, purse_y: 112};
    return {hero: [25, 12, 350, 112], x: 200, y: 84, size: 2.1, hearts_y: 95, carried: [25, 132, 350, Higher + 18], line_y: Higher + 99.5, purse_x: 313, purse_y: Higher + 107};
}

function NovaItems_PlaceHigh(page, index, higher) {
    var down = 54 - (NovaItemsHigher - higher) / 2;
    switch (page) {
        case NovaInventoryPage.Gear: return {x: 37 + index * 46 + (index div 3) * 58, y: 43, size: 38};
        case NovaInventoryPage.Items: return {x: 45 + (index mod 5) * 66, y: 142 + (index div 5) * down, size: 46};
        case NovaInventoryPage.Bags: return {x: 50 + index * 66, y: higher + 106.5, size: 36}; // each of them below something
        case NovaInventoryPage.Treasure: return {x: 111 + (index mod 3) * 66, y: 142 + (index div 3) * down, size: 46};
        case NovaInventoryPage.Food:
        case NovaInventoryPage.Pendants: return {x: 111 + index * 66, y: 142 + down / 2, size: 46};
    }
}

function NovaItems_Place(page, index, higher) {
    if (higher > 0) return NovaItems_PlaceHigh(page, index, higher);
    switch (page) {
        case NovaInventoryPage.Gear: return {x: 33 + (index mod 2) * 74, y: 21 + (index div 2) * 32, size: 28};
        case NovaInventoryPage.Items: return {x: 158.5 + (index mod 5) * 43, y: 20 + (index div 5) * 43, size: 37};
        case NovaInventoryPage.Bags: return {x: 162 + index * 43, y: 112, size: 30};
        case NovaInventoryPage.Treasure: return {x: 201.5 + (index mod 3) * 43, y: 20 + (index div 3) * 43, size: 37};
        case NovaInventoryPage.Food:
        case NovaInventoryPage.Pendants: return {x: 201.5 + index * 43, y: 41.5, size: 37};
    }
}

// What lies in the large panel: the open bag, or the one whose bag is chosen. Beside the gear it stays the one that lay there (NovaInventory_Refresh). `Shown` is only the
// one that has been drawn, and nobody draws the bag of a friend who sits at another device
function NovaItems_Content() {
    if (Page == NovaInventoryPage.Gear) return array_contains(Pages, Content) ? Content : NovaInventoryPage.Items;
    if (Page != NovaInventoryPage.Bags) return Page;
    var page = NovaInventory_PageOf(NovaInventory_Selected().ItemClass);
    return page == -1 ? NovaInventoryPage.Items : page;
}

// The nearest cell in this direction, whichever part it belongs to
function NovaItems_Move(move_x, move_y) {
    var higher = beyond_party_apart() ? NovaItemsHigher * NovaPartyWire_Page("high", false) : Higher;
    var from = NovaItems_Place(Page, Cell, higher);
    var from_x = from.x + from.size / 2;
    var from_y = from.y + from.size / 2;
    var pages = [NovaInventoryPage.Gear, NovaItems_Content(), NovaInventoryPage.Bags];
    var best = 100000;
    var page = Page;
    var cell = Cell;
    for (var i = 0; i < 3; i++) {
        var count = array_length(NovaInventory_CellsOf(pages[i]));
        for (var j = 0; j < count; j++) {
            var place = NovaItems_Place(pages[i], j, higher);
            var way_x = place.x + place.size / 2 - from_x;
            var way_y = place.y + place.size / 2 - from_y;
            var along = way_x * move_x + way_y * move_y;
            var beside = abs(way_x * move_y) + abs(way_y * move_x);
            if (along < 5 || beside > along * 1.5 || along + beside * 3 >= best) continue;
            best = along + beside * 3;
            page = pages[i];
            cell = j;
        }
    }
    // At the end of a row the next one follows
    if (best == 100000 && move_x > 0 && Cell + 1 < array_length(Cells)) cell = Cell + 1;
    if (page == Page && cell == Cell) return;
    Page = page;
    Cell = cell;
    audio_play_sound_stopall(Sound_Text);
    NovaInventory_Refresh();
}

// ---- Things

function NovaItems_Picture(item_class) { return item_class == ItemClass.Sword ? sItem_Sword_Inventory : object_get_sprite(ObjIndexFromItemClass(item_class)); }

// A thing in the middle of its slot, in whole pixels of the screen, `lift` above the ground. Without colour it is only a dark shape
function NovaItems_DrawThing(item_class, item_index, place, lift, alpha, colour = c_white) {
    var ui = global.NovaUI;
    if (item_class == ItemClass.MoonPearl) item_index = global.Level.SwitchBlock_ActiveColor;
    var picture = NovaItems_Picture(item_class);
    var scale = max(1, round(place.size * 0.05 * ui.pixels)) / ui.pixels;
    var offset = Inventory_GetPosOffset(picture, item_index);
    var middle = place.x + place.size / 2;
    if (colour == c_white) NovaStage_Shade(middle, place.y + place.size * 0.84, place.size * (0.72 - 0.10 * lift), alpha * (0.75 - 0.2 * lift), 0.3);
    NovaUI_Sprite(picture, item_index, NovaUI_SnapX(middle + (offset[0] - 8) * scale), NovaUI_SnapY(place.y + place.size / 2 - lift * place.size * 0.07 + (offset[1] - 8) * scale),
        scale, alpha, colour, colour == c_white ? 0.4 : 0);
}

// The number beside a thing, or -1
function NovaItems_Amount(item) {
    switch (item.ItemClass) {
        case ItemClass.ArrowQuiver: return global.Inventory.ItemData[ItemClass.Arrows].Amount[0];
        case ItemClass.FoodBag:
        case ItemClass.BombBag:
        case ItemClass.PendantBag:
        case ItemClass.GemBag:
            var count = BagCount[ItemClassToInventoryBag(item.ItemClass)];
            return count > 0 ? count : -1;
    }
    return global.ItemData[item.ItemClass].Type == ItemType.Inv_Chrg || item.Amount > 1 ? item.Amount : -1;
}

// What belongs into a place that is still empty
function NovaItems_Missing(page, index) {
    var gear = [ItemClass.Sword, ItemClass.Shield, ItemClass.Tunic, ItemClass.Gloves, ItemClass.Lamp, ItemClass.ArrowQuiver];
    var bags = [ItemClass.BombBag, ItemClass.GemBag, ItemClass.FoodBag, ItemClass.PendantBag];
    if (page == NovaInventoryPage.Gear) return gear[index];
    return page == NovaInventoryPage.Bags ? bags[index] : -1;
}

// Its kind and no more: the sword that somebody has taken need not have been the first one
function NovaItems_MissingText(page, index) {
    if (page == NovaInventoryPage.Gear) {
        return Say(["play.bag.no.sword", "play.bag.no.shield", "play.bag.no.tunic", "play.bag.no.gloves", "play.bag.no.lamp", "play.bag.no.arrow_quiver"][index]);
    }
    if (page != NovaInventoryPage.Bags) return Say("play.bag.empty");
    return Say(["play.bag.no.bomb_bag", "play.bag.no.gem_bag", "play.bag.no.food_bag", "play.bag.no.pendant_bag"][index]);
}

function NovaItems_DrawCell(page, index, cell, alpha, passed) {
    var place = NovaItems_Place(page, index, Higher);
    var bag = cell[0];
    var slot = cell[1];
    var chosen = page == Page && index == Cell;
    // The bombs lie in a bag of their own, but one sees the bag
    var item = bag == InventoryBag.Bombs ? global.Inventory.Bags[InventoryBag.Main].Slots[InventoryBag.Bombs] : global.Inventory.Bags[bag].Slots[slot];
    var open = page == NovaInventoryPage.Bags && Shown != NovaInventoryPage.Items && NovaInventory_PageOf(item.ItemClass) == Shown;
    NovaUI_Slot(place.x, place.y, place.size, chosen || open, alpha);
    if (item.ItemClass == -1) {
        var missing = NovaItems_Missing(page, index);
        if (missing != -1) NovaItems_DrawThing(missing, 0, place, 0, alpha * 0.34, #0A0710);
        return;
    }
    var key = bag * 64 + slot;
    Lifts[key] = clamp(Lifts[key] + (chosen ? passed : -passed) / 7, 0, 1);
    var lift = NovaUI_Ease(Lifts[key]);
    NovaSoft_Draw(NovaSoft.Pool, place.x + 1, place.y + place.size * 0.42, place.size - 2, place.size * 0.56, #E8B070, alpha * (0.13 + 0.17 * lift));
    NovaItems_DrawThing(item.ItemClass, item.ItemIndex, place, lift, alpha);
    var amount = NovaItems_Amount(item);
    if (amount >= 0) NovaUI_Text(place.x + place.size - 2.5, place.y + place.size - 14.5, string(amount), 0.85, amount == 0 ? NovaKeyWord : c_white, 1, alpha);
}

// The cells of a page, and the places that do not exist yet
function NovaItems_DrawCells(page, alpha, passed) {
    var cells = NovaInventory_CellsOf(page);
    for (var i = 0; i < array_length(cells); i++) {
        if (cells[i] == undefined) continue; // the purse is drawn beside the keys
        NovaItems_DrawCell(page, i, cells[i], alpha, passed);
        if (page == Leaving && page != Shown) continue;
        var place = NovaItems_Place(page, i, Higher);
        if (NovaTap_Reaches()) NovaTap_Thing(page, i, NovaTap_Place(place.x - 2, place.y - 2, place.size + 4, place.size + 4));
    }
    if (page != NovaInventoryPage.Items) return;
    for (var i = array_length(cells); i < 10; i++) {
        var place = NovaItems_Place(page, i, Higher);
        NovaUI_Slot(place.x, place.y, place.size, false, alpha * 0.28);
    }
}

// The button at the thing it uses, or at the bag in which that lies. It glides there from the last one
function NovaItems_DrawHand() {
    if (!Inventory_ItemIsEquiped || Inventory_EquipedItem.ItemClass == -1) return;
    var equiped = global.Inventory.SlotEquiped;
    var pages = [Shown, NovaInventoryPage.Bags];
    for (var i = 0; i < 2; i++) {
        var cells = NovaInventory_CellsOf(pages[i]);
        for (var j = 0; j < array_length(cells); j++) {
            if (cells[j] == undefined) continue;
            var here = cells[j][0] == equiped[0] && cells[j][1] == equiped[1];
            if (i == 1 && !here) {
                var bag = global.Inventory.Bags[InventoryBag.Main].Slots[cells[j][1]].ItemClass;
                here = cells[j][0] == InventoryBag.Main && bag != -1 && ItemClassToInventoryBag(bag) == equiped[0];
            }
            if (!here) continue;
            var place = NovaItems_Place(pages[i], j, Higher);
            var passed = current_time - Hand.time;
            var part = Hand.time < 0 || passed > 250 ? 1 : 1 - power(0.65, passed * 0.06);
            Hand.time = current_time;
            Hand.x = lerp(Hand.x, place.x, part);
            Hand.y = lerp(Hand.y, place.y, part);
            var binding = NovaBinding("item");
            var size = NovaHint_Size();
            NovaUI_Shade(Hand.x + 2, Hand.y + 3, NovaUI_GlyphWidth(binding, size) - size, 1, 8, 0.5);
            NovaUI_Glyph(binding, Hand.x + 3 - size / 2, Hand.y + 3, size);
            return;
        }
    }
}

// ---- The parts of the page

function NovaItems_DrawHero(passed) {
    var layout = NovaItems_Layout(), box = layout.hero, x = layout.x, y = layout.y;
    NovaUI_Glass(Page == NovaInventoryPage.Gear ? NovaGlass.Panel : NovaGlass.Plain, box[0], box[1], box[2], box[3]);
    var tunic = max(global.Inventory.ItemData[ItemClass.Tunic].Index, 0);
    NovaFigures_Dress(global.LinkCharacterIndex, tunic);
    NovaStage_Beam(x, 14, y + 2, 50, 0.9, 6);
    NovaSoft_Draw(NovaSoft.Pool, x - 24, y - 14, 48, 22, #D8A868, 0.30);
    NovaFigure_Ground(x, y - 1, 27);
    NovaFigure_Draw(global.LinkCharacterIndex, NovaPose.Down, x, y, layout.size);
    // How strong he is with all of it
    NovaUI_Icon(sHUD_Icon_Attack, 0, x - 21, 20, 10);
    NovaUI_Text(x - 10, 18, string(oLink.AttackPoints), 0.9, NovaCream);
    NovaUI_Icon(sHUD_Icon_Defense, 0, x + 2, 20, 10);
    NovaUI_Text(x + 13, 18, string(oLink.DefensePoints), 0.9, NovaCream);
    NovaItems_DrawCells(NovaInventoryPage.Gear, 1, passed);

    var capacity = global.Inventory.ItemData[ItemClass.HeartPiece].Amount;
    NovaStatus_Hearts(Hearts, x - 10.1 * min(capacity, 10) / 2, layout.hearts_y - (capacity > 10 ? 2.5 : 0), 10.1, capacity, passed);
    var magic = clamp(oHUD.MagicW / MAGICAMOUNT_MAX, 0, 1);
    Hearts.magic = Hearts.seen ? lerp(Hearts.magic, magic, 1 - power(0.8, passed)) : magic;
    NovaUI_Bar(x - 51, layout.hearts_y + 19.5, 102, 5, Hearts.magic, NovaMagicGreen);
    Hearts.seen = true;
}

function NovaItems_DrawCarried(passed) {
    var layout = NovaItems_Layout(), box = layout.carried;
    NovaUI_Glass(Page == NovaInventoryPage.Gear ? NovaGlass.Plain : NovaGlass.Panel, box[0], box[1], box[2], box[3]);
    var content = NovaItems_Content();
    if (content != Shown) {
        Leaving = Shown;
        Shown = content;
        Turning = NovaUI_NewMotion();
    }
    var part = NovaUI_Move(Turning, true, 6);
    if (part < 1) NovaItems_DrawCells(Leaving, 1 - part, passed);
    NovaItems_DrawCells(Shown, part, passed);
    NovaUI_Line(box[0] + 9, layout.line_y, box[2] - 18, 0.5, NovaGold);
    NovaItems_DrawCells(NovaInventoryPage.Bags, 1, passed);

    // The purse and the keys
    var items = global.Inventory.ItemData, x = layout.purse_x, y = layout.purse_y;
    if (NovaParty_IsOn()) {
        var slot = NovaItems_Place(NovaInventoryPage.Bags, NovaPurseCell, Higher);
        NovaUI_Glass(NovaPurse_Selected() ? NovaGlass.Chosen : NovaGlass.Slot, x - 3, y - 2, 43, 17);
        if (NovaTap_Reaches()) NovaTap_Thing(NovaInventoryPage.Bags, NovaPurseCell, NovaTap_Place(x - 5, y - 4, 48, slot.size));
    }
    NovaUI_Icon(sItem_Rupee, 2, x, y, 14);
    NovaUI_Text(x + 14, y - 0.5, string(NovaParty_IsOn() ? NovaPurse_Total() : items[ItemClass.Rupee].Amount), 0.9, NovaCream);
    var master = items[ItemClass.MasterKey].Owns[0];
    NovaUI_Icon(master ? sItem_Key_Master : sItem_Key, 0, x, y + 16, 14);
    if (master) NovaUI_Icon(sHUD_Infinite, 0, x + 14, y + 17, 12);
    else NovaUI_Text(x + 14, y + 15.5, string(items[ItemClass.Key].Amount), 0.9, items[ItemClass.Key].Amount > 0 ? NovaCream : NovaQuiet);
}

// Those that this thing has, one beside the other up to the right end
function NovaItems_Button(index) {
    var behind = 0;
    for (var i = index + 1; i < 3; i++) if (MenuItemGrid[# 1, i]) behind++;
    return {x: 307 - behind * 57, y: 163, width: 53, height: 18};
}

// What a curse does has the last line there, and the others stand closer then
function NovaItems_DrawChosen() {
    NovaUI_Panel(25, 158, 350, 60);
    if (global.Cursed) NovaItems_DrawCurse();
    if (NovaPurse_Selected()) {
        NovaUI_Text(39, 163, NovaPurse_Label(), 1.1, NovaGold);
        if (NovaPurse_TooFar()) NovaUI_Text(39, 182, Say("play.bag.move_closer"), 1, NovaCream);
        return;
    }
    var item = NovaInventory_Selected();
    if (item.ItemClass == -1) {
        NovaUI_Text(39, 163, NovaItems_MissingText(Page, Cell), 1.1, NovaQuiet);
        return;
    }
    var name = Item_Name(item.ItemClass, item.ItemIndex, item.Amount), first = 361;
    if (MenuEnable) for (var i = 2; i >= 0; i--) if (MenuItemGrid[# 1, i]) first = NovaItems_Button(i).x;
    NovaUI_Text(39, 163, name, NovaUI_Fitting(name, first - 43, 1.1), NovaGold);
    NovaUI_Paragraph(39, global.Cursed ? 179.5 : 184.5, NovaWords_Plain(Item_Info(item.ItemClass, item.ItemIndex)), 322, 0.92, NovaCream, 0, 1, global.Cursed ? 13 : 14);

    var part = NovaUI_Move(Buttons, MenuEnable, 5);
    if (part > 0) {
        var offered = [], edges = [];
        for (var i = 0; i < 3; i++) if (MenuItemGrid[# 1, i]) array_push(offered, i);
        for (var i = 0; i < array_length(offered); i++) array_push(edges, NovaItems_Button(offered[i]).x - 2);
        array_push(edges, 362);
        var finger = NovaMenu_Finger(), tall = max(26, finger), top = max(148, 185 - tall); // from below the cells down into the text, which takes no finger
        NovaPress_Widen(edges, NovaPress_Wide(finger));
        for (var i = 0; i < array_length(offered); i++) {
            var action = offered[i], place = NovaItems_Button(action), label = MenuItemGrid[# 0, action];
            var press = NovaTap_Action(action, NovaTap_Place(edges[i], top, edges[i + 1] - edges[i], tall));
            if (NovaInventory_OnlyTells(action)) NovaUI_Text(place.x + place.width / 2, 164.9, label, 0.95, NovaGold, 0.5, part);
            else NovaUI_Button(place.x, place.y, place.width, place.height, label, MenuEnable && action == MenuSelectionIndex, 0.95, part, press);
        }
        if (MenuEnable) {
            var chosen = NovaItems_Button(MenuSelectionIndex);
            NovaUI_Cursor(ButtonLight, chosen.x, chosen.y, chosen.width, chosen.height, part);
        }
    }
    if (part < 1 && NovaInventory_IsInHand()) NovaUI_Text(361, 164.9, Say("play.bag.equipped"), 0.95, NovaGold, 1, 1 - part);
}

function NovaItems_DrawHeading() {
    var name = Titles[Page];
    if (!NovaMenu_Layout().centred) {
        NovaMenu_Heading(name);
        return;
    }
    // The buttons stay where they are on every page, so the longest name counts
    var widest = 0;
    for (var i = 0; i < array_length(Titles); i++) widest = max(widest, NovaUI_HeadingWidth(Titles[i], 18));
    var wide = widest / 2 + 12;
    var bindings = [NovaPage_Binding("nova_bag_previous"), NovaPage_Binding("nova_bag_next")];
    NovaUI_Glyph(bindings[0], 200 - wide - NovaUI_GlyphWidth(bindings[0], NovaHint_Size()), -13, NovaHint_Size());
    NovaUI_Glyph(bindings[1], 200 + wide, -13, NovaHint_Size());
    NovaTap_Turn(200 - wide - NovaHint_Size(), 200 + wide, -13);
    NovaUI_Heading(200, -21, name, 18, 0.5);
}

function NovaItems_DrawCurse() {
    var words = NovaCurse_Effect() + "   " + NovaCurse_Task();
    NovaUI_Text(39, 202, words, min(0.85, 322 / NovaUI_TextWidth(words)), #F0A0E8);
}

function NovaItems_DrawHints() {
    var item_class = NovaInventory_Selected().ItemClass;
    var prompts = [];
    if (MenuEnable) {
        if (!NovaInventory_OnlyTells(MenuSelectionIndex)) array_push(prompts, NovaHint_Select(MenuItemGrid[# 0, MenuSelectionIndex], Say("play.bag.equip")));
    } else {
        if (NovaPurse_ShowsWay()) array_push(prompts, NovaPurse_Way());
        if (NovaInventory_CanEquip()) array_push(prompts, NovaHint_Item(Say("play.bag.equip")));
        if (NovaInventory_PageOf(item_class) != -1) array_push(prompts, NovaHint_Select(Say("menus.hint.open"), Say("play.bag.actions")));
        else if (NovaInventory_CanAct()) array_push(prompts, NovaHint_Select(Say("play.bag.actions")));
        if (NovaPurse_Selected() && NovaPurse_CanGive()) array_push(prompts, NovaHint_Select(Say("menus.hint.open")));
        var gift = NovaPurse_Selected() ? undefined : NovaPartyBags_Gift(Cells[Cell]);
        if (gift != undefined) array_push(prompts, {binding: NovaBinding("map"), label: Say("play.bag.give"), who: NovaPartyBags_Whom(gift)});
    }
    NovaMenu_Hints(prompts, MenuEnable ? Say("menus.hint.back") : Say("menus.hint.close"));
}

function NovaItems_Draw() {
    var passed = clamp((current_time - LiftTime) * 0.06, 0, 6);
    LiftTime = current_time;
    NovaItems_DrawHeading();
    NovaItems_DrawHero(passed);
    NovaItems_DrawCarried(passed);
    NovaItems_DrawHand();
    var place = NovaItems_Place(Page, Cell, Higher);
    if (NovaPurse_Selected()) {
        var layout = NovaItems_Layout();
        NovaMenu_Cursor(layout.purse_x - 3, layout.purse_y - 2, 43, 17);
    } else NovaMenu_Cursor(place.x, place.y, place.size, place.size, MenuEnable ? 0.4 : 1);
    NovaUI_Keep();
    NovaUI_Shrink(0, Higher, 1);
    NovaItems_DrawChosen();
    NovaUI_End();
    var covered = NovaUI_Move(Covering, instance_exists(oDialogueBox), 6);
    var alpha = global.NovaUI.alpha;
    global.NovaUI.alpha = alpha * (1 - covered);
    NovaItems_DrawHints();
    global.NovaUI.alpha = alpha;
    if (covered > 0) NovaMenu_Dim(0.5 * covered);
}

// Over the finished picture, in the pixels of the window
function NovaItems_DrawOver() {
    var part = NovaUI_Ease(NovaInventory_Alpha());
    NovaMenu_Backdrop(oRender.NovaFrame, part);
    if (Purse != undefined) return NovaPurse_Draw();
    NovaUI_BeginOver();
    NovaMenu_Fit();
    Higher = NovaMenu_Grow(NovaItemsHigher, 140);
    global.NovaPartyWire.high = Higher > 0; // his friend's device has to know it
    NovaMenu_Appear("items", part);
    NovaItems_Draw();
    NovaUI_End();
}
