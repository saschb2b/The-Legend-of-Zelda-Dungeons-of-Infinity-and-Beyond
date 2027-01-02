// The parchment and the inventory on the lower display. Coordinates are in the lower window only. A tap never touches the controls on the upper one.

function NovaCompanion_Draw() {
    var panel = global.NovaCompanion;
    if (panel == undefined) {
        if (!instance_exists(oHUD) || !instance_exists(oLink) || !is_struct(global.Level)) return;
        panel = {visible: false, rest: 0, picture: -1, map: NovaPartyMap_New(), tap: -1, touch: undefined, page: NovaInventoryPage.Items, bag: -1, selected: undefined, cursor: NovaUI_NewCursor()};
        global.NovaCompanion = panel;
        NovaWindow_SetCompanion(true);
    }
    var frame = NovaWindow_CompanionFrame();
    panel.visible = frame != undefined;
    if (!panel.visible) {
        if (surface_exists(panel.picture)) surface_free(panel.picture);
        panel.picture = -1;
        NovaPartyMap_Free(panel.map);
        return;
    }
    // A built-in lower LCD keeps its picture between updates. Paint a tap and any disclosure change immediately.
    if (NovaWindow_CompactHD() && is_struct(global.Level)) {
        var old = panel.map;
        if (panel.rest > 0 && frame[2] < 0 && panel.touch == undefined && !instance_exists(oMap)
            && surface_exists(panel.picture) && surface_exists(old.sheet)
            && old.asked != undefined && old.floor_index == global.Level.Index && old.hidden == global.MapHidden
            && instance_exists(oHUD) && old.MapOwned == oHUD.DrawMap && old.CompassOwned == oHUD.DrawCompass && old.visited == global.Level.RoomsVisted) {
            panel.rest--;
            return;
        }
        panel.rest = frame[2] >= 0 || panel.touch != undefined || instance_exists(oMap) ? 0 : 5;
    }
    // On a very tall display the map spans both columns. The buttons and their counters stay together beside the bags.
    var tall = frame[1] > frame[0] * 1.15;
    var scale = tall ? min(frame[0] / 390, frame[1] / 490) : min(frame[0] / 398, frame[1] / 320);
    var width = frame[0] / scale, height = frame[1] / scale;
    // A tap in the middle of a swing or a blow waits a moment for free hands. Only then it goes on its way, so the wait is this device's alone.
    if (frame[2] >= 0) panel.touch = [frame[2], frame[3], current_time];
    var touch = panel.touch, can = NovaCompanion_CanPlay();
    panel.x = touch == undefined ? -1 : touch[0] / scale;
    panel.y = touch == undefined ? -1 : touch[1] / scale;
    if (touch != undefined && (can || instance_exists(oMap) || current_time - touch[2] >= 1000)) panel.touch = undefined;
    panel.picture = NovaUI_BeginSurface(panel.picture, frame[0], frame[1], 0, 0, scale);
    draw_clear_alpha(#100E18, 1);
    global.NovaUI.lettering = global.NovaMenuText;
    if (instance_exists(oLink) && instance_exists(oHUD) && instance_exists(oCamera) && is_struct(global.Level) && global.Level.RoomCount > 0) {
        var right = clamp(width * (tall ? 0.48 : 0.43), 174, 210), left = width - right - 6;
        var items_y = tall ? height - 184 : 136;
        NovaCompanion_Map(panel, tall ? width : left, tall ? items_y : height - 49, scale);
        NovaCompanion_Faces(tall ? 6 : left, tall ? items_y : 6, tall ? left - 12 : right, 124, can);
        NovaCompanion_Items(panel, left, items_y, right, height - 6 - items_y, can);
        NovaCompanion_Footer(panel, 6, height - 49, left - 12, can);
    }
    NovaUI_EndSurface();
    NovaWindow_ShowCompanion(panel.picture);
}

function NovaCompanion_Hit(panel, x, y, width, height) {
    return panel.x >= x && panel.x < x + width && panel.y >= y && panel.y < y + height;
}

function NovaCompanion_Map(panel, width, height, scale) {
    var map = panel.map, size = [round(width * scale), round(height * scale), scale];
    if (map.asked == undefined || map.hidden != global.MapHidden || map.MapOwned != oHUD.DrawMap || map.CompassOwned != oHUD.DrawCompass
        || map.floor_index != global.Level.Index || map.visited != global.Level.RoomsVisted || abs(current_time - map.asked) >= 100) {
        NovaPartyMap_Ask(map, true);
        map.visited = global.Level.RoomsVisted;
        map.floor_index = global.Level.Index;
    }
    if (!surface_exists(map.sheet) || map.view.seen != map.seen || !array_equals(map.view.size, size)) NovaPartyMap_Paint(map, size, true);
    var open = instance_exists(oMap), lift = 0;
    if (open && NovaCompanion_Rise()) with (oMap) lift = NovaCompanion_Lift();
    if (lift > 0) NovaCompanion_Legend(map, width, height, lift);
    if (lift < 1) {
        NovaUI_Begin(0, -lift * height * scale, scale);
        NovaUI_DrawSurface(map.sheet, 0, 0, 1);
        if (!map.hidden) {
            if (NovaParty_IsOn()) NovaPartyMap_DrawHeads(map);
            else with (map) NovaMap_DrawLink(view, 0);
        }
        NovaUI_End();
    }
    if ((open || NovaCompanion_CanPlay()) && NovaCompanion_Hit(panel, 0, 0, width, height)) NovaCompanion_Tap(NovaCompanionTap.Map);
}

// The paper leaves its key behind. The player can still see the meaning of each sign and touch anywhere here to bring the page back.
function NovaCompanion_Legend(map, width, height, lift) {
    var name = NovaFloor_Name(global.Level.Index), middle = width / 2;
    var signs = NovaMap_Legend(map.Symbols), count = array_length(signs), rows = min(count, 5);
    var top = (height - rows * 24 - 81) / 2, across = min(width - 28, count > 5 ? 216 : 128);
    NovaUI_Panel(6, 6, width - 12, height - 12, lift);
    NovaUI_Heading(middle, top, name, min(15, (width - 36) / NovaUI_HeadingWidth(name, 1)), 0.5, lift, NovaGold);
    NovaUI_Line(middle - 51, top + 23, 102, lift);
    var column = count > 5 ? across / 2 : across;
    for (var i = 0; i < count; i++) {
        var sign = signs[i], px = middle - across / 2 + (i div 5) * column, py = top + 36 + (i mod 5) * 24;
        NovaUI_Icon(sign.sprite, sign.frame, px, py - 2, 19, lift);
        NovaUI_Text(px + 24, py, sign.label, NovaUI_Fitting(sign.label, column - 28, 1.08), NovaCream, 0, lift);
    }
    NovaUI_Button(middle - 46, top + 43 + rows * 24, 92, 34, Say("menus.hint.close"), false, 1.15, lift);
}

// A picture of the game for what a button does now, or undefined. The same names as NovaPrompt_Word.
function NovaCompanion_Sign(does) {
    switch (does) {
        case "SAVE": return [sSaveTent, 0];
        case "OPEN": return [sItem_Treasure, 0];
        case "FUSE": return [sItem_Kinstone, 0];
        case "READ": return [sItem_Book, 0];
        case "LIGHT": return [sItem_Lamp, 0];
        case "RAISE": return [sItem_Heart, 0];
    }
    return undefined;
}

// Read the actual bindings, including SNES positions and remapping. Reuse the interaction already found this step.
// Asking Interact a second time could change which solid is found first on one device of a party.
// Each button lies as it does under the thumb, with the thing or the short word for it inside. Only a word too long for that stands in a corner, and its button keeps the letter.
function NovaCompanion_Faces(x, y, width, height, can) {
    NovaUI_Panel(x, y, width, height);
    var buttons = array_create(4, undefined), rows = NovaRemap_Items(Input_Index.Gamepad);
    for (var i = 0; i < array_length(rows); i++) {
        var row = rows[i];
        if (row.kind != "action") continue;
        var binding = NovaRemap_Binding(row.verb, Input_Index.Gamepad);
        if (binding.__type != "gamepad button" || binding.__value < gp_face1 || binding.__value > gp_face4) continue;
        buttons[NovaPad_Place(binding.__value)] = {verb: row.verb, label: row.label, binding: binding};
    }
    var size = 38;
    for (var i = 0; i < 4; i++) {
        var button = buttons[i], dx = NovaPad_PlaceX(i), dy = NovaPad_PlaceY(i);
        var px = x + width / 2 + dx * 41, py = y + height / 2 + dy * 35;
        if (button == undefined) {
            NovaCompanion_Disc(px, py, size, false, 0.42);
            continue;
        }
        var verb = button.verb, label = button.label, held = input_check(verb), item = undefined, sign = undefined;
        var carrying = instance_exists(oLink.ItemHolding);
        if (verb == "action") {
            var motion = oRender.NovaContext;
            label = carrying ? Say("play.do.throw") : motion.action != "" ? NovaPrompt_Word(motion.action) : Say("play.do.run");
            if (!carrying) sign = NovaCompanion_Sign(motion.action);
        } else if (verb == "item" && !carrying && Inventory_ItemIsEquiped) item = Inventory_EquipedItem;
        else if (verb == "sword") {
            if (carrying) label = NovaInventory_CanPutDown() ? Say("play.bag.drop") : "";
            else if (global.Inventory.ItemData[ItemClass.Sword].Index != -1) item = {ItemClass: ItemClass.Sword, ItemIndex: global.Inventory.ItemData[ItemClass.Sword].Index};
        } else if (verb == "map") sign = [sItem_Map, 0];
        else if (verb == "inventory") sign = [sItem_Bag, 0];
        var empty = (verb == "item" || (verb == "sword" && !carrying)) && item == undefined;
        var lit = can && label != "" && !empty, alpha = lit || held ? 1 : 0.42;
        NovaCompanion_Disc(px, py, size, held, alpha);
        if (item != undefined && item.ItemClass >= 0) NovaItems_DrawThing(item.ItemClass, item.ItemIndex, {x: px - 15, y: py - 15, size: 30}, 0, alpha);
        else if (sign != undefined) NovaUI_Icon(sign[0], sign[1], px - 13, py - 13, 26, alpha);
        else if (label != "" && !empty) {
            var colour = held ? NovaGold : NovaCream, font_size = NovaUI_Fitting(label, size - 7, 1.1);
            if (font_size >= 0.8) NovaUI_Text(px, py - 7.5 * font_size, label, font_size, colour, 0.5, alpha);
            else {
                NovaUI_ButtonPicture(NovaGlyph(button.binding), px, py, 26, colour, alpha, held);
                // Below and right of it for the right one, and so on round the diamond: no two share a corner.
                var at_right = dx > 0 || dy < 0, at_top = dx < 0 || dy < 0;
                font_size = NovaUI_Fitting(label, width / 2 - size / 2 - 8, 1.05);
                NovaUI_Text(at_right ? x + width - 6 : x + 6, at_top ? y + 6 : y + height - 6 - 14 * font_size, label, font_size, colour, at_right ? 1 : 0, alpha);
            }
        }
    }
}

function NovaCompanion_Disc(x, y, size, held, alpha) {
    if (held) NovaSoft_Draw(NovaSoft.Pool, x - size * 0.7, y - size * 0.7, size * 1.4, size * 1.4, NovaGold, 0.8);
    NovaPen_Dot(x, y, size / 2, held ? #5A4020 : #2E2642, alpha);
    NovaPen_Stroke(NovaPen_Circle(0, 0, size / 2 - 0.5), x, y, 1, 1, held ? 1.8 : 1, held ? NovaGold : NovaCream, alpha * (held ? 1 : 0.7));
}

function NovaCompanion_Choose(panel, cell) {
    var item = global.Inventory.Bags[cell[0]].Slots[cell[1]];
    panel.selected = {cell: cell, kind: item.ItemClass, frame: item.ItemIndex};
}

// If a use, a gift or the wizard moved something else into this slot, a second tap cannot discard the newcomer.
function NovaCompanion_Selected(panel) {
    var chosen = panel.selected;
    if (chosen == undefined) return undefined;
    var cell = chosen.cell, item = global.Inventory.Bags[cell[0]].Slots[cell[1]];
    if (item.ItemClass == chosen.kind && item.ItemIndex == chosen.frame && !item.Locked) return item;
    panel.selected = undefined;
    return undefined;
}

function NovaCompanion_Items(panel, x, y, width, height, can) {
    var across = (width - 10) / 4, step = min(across, (height - 46) / 4), size = step - 3, start = x + 5 + (across - size) / 2;
    var bags_y = y + height - 1 - step, grid_y = y + 29;
    NovaUI_Panel(x, y, width, bags_y - y - 10);
    NovaUI_Panel(x, bags_y - 4, width, step + 5);
    var titles = SayAll("play.bag.pages");
    for (var i = 0; i < 2; i++) {
        var page = i == 0 ? NovaInventoryPage.Items : NovaInventoryPage.Gear, label = titles[page];
        var px = x + i * width / 2, chosen = panel.bag < 0 && panel.page == page;
        var extent = min(12, (width / 2 - 13) / NovaUI_HeadingWidth(label, 1));
        NovaUI_Heading(px + width / 4, y + 6, label, extent, 0.5, 1, chosen ? NovaGold : NovaQuiet);
        NovaUI_Line(px + 7, y + 22, width / 2 - 14, chosen ? 1 : 0.24, chosen ? NovaGold : NovaQuiet);
        if (can && NovaCompanion_Hit(panel, px, y, width / 2, 26)) {
            panel.page = page;
            panel.bag = -1;
            panel.selected = undefined;
        }
    }
    var bags = [InventoryBag.Bombs, InventoryBag.Gems, InventoryBag.Food, InventoryBag.Pendants];
    if (panel.bag >= 0 && !global.Inventory.Bags[panel.bag].Owns) {
        panel.bag = -1;
        panel.selected = undefined;
    }
    for (var i = 0; i < 4; i++) {
        var bag = bags[i], cell = [InventoryBag.Main, bag], px = start + i * across;
        var slot = global.Inventory.Bags[InventoryBag.Main].Slots[bag], owned = global.Inventory.Bags[bag].Owns;
        NovaCompanion_Place(panel, cell, px, bags_y, size, panel.bag == bag, NovaItems_Missing(NovaInventoryPage.Bags, i), owned ? Inventory_CountBagItems(bag) : -1);
        if (can && owned && slot.ItemClass >= 0 && NovaCompanion_Hit(panel, px - (across - size) / 2, bags_y - 1.5, across, step)) {
            panel.bag = panel.bag == bag ? -1 : bag;
            panel.selected = undefined;
            if (panel.bag >= 0 && global.Inventory.Bags[bag].Slots[0].ItemClass >= 0) NovaCompanion_Choose(panel, [bag, 0]);
        }
    }
    var cells = panel.bag >= 0 ? NovaInventory_BagCells(panel.bag) : NovaInventory_CellsOf(panel.page);
    var gear = panel.bag < 0 && panel.page == NovaInventoryPage.Gear, count = array_length(cells);
    NovaCompanion_Selected(panel);
    var columns = gear ? 3 : 4, space = (bags_y - 17 - grid_y - size) / 2;
    for (var i = 0; i < (panel.bag < 0 && !gear ? 10 : count); i++) {
        var px = start + (i mod columns) * across + (gear ? across / 2 : 0), py = grid_y + (i div columns) * space;
        if (i >= count) {
            NovaUI_Slot(px, py, size, false, 0.26);
            continue;
        }
        var cell = cells[i], slot = global.Inventory.Bags[cell[0]].Slots[cell[1]], held = slot.ItemClass >= 0 && array_equals(cell, global.Inventory.SlotEquiped);
        NovaCompanion_Place(panel, cell, px, py, size, held, gear ? NovaItems_Missing(panel.page, i) : -1, slot.ItemClass < 0 ? -1 : NovaItems_Amount(slot));
        if (can && slot.ItemClass >= 0 && NovaCompanion_Hit(panel, px - (across - size) / 2, py - 1.5, across, step)) {
            NovaCompanion_Choose(panel, cell);
            if (!held && global.ItemData[slot.ItemClass].CanEquip) NovaCompanion_Tap(NovaCompanion_Number(cell));
        }
    }
    if (gear) {
        var middle = x + width / 2, row = grid_y + 2 * space + size / 2 - 6;
        NovaUI_Icon(sHUD_Icon_Attack, 0, middle - 34, row, 12);
        NovaUI_Text(middle - 18, row - 2, string(oLink.AttackPoints), 1.05);
        NovaUI_Icon(sHUD_Icon_Defense, 0, middle + 5, row, 12);
        NovaUI_Text(middle + 21, row - 2, string(oLink.DefensePoints), 1.05);
    }
}

function NovaCompanion_Place(panel, cell, x, y, size, held, missing, count) {
    var chosen = panel.selected != undefined && array_equals(cell, panel.selected.cell);
    NovaUI_Slot(x, y, size, chosen || held);
    var item = global.Inventory.Bags[cell[0]].Slots[cell[1]], place = {x: x, y: y, size: size};
    if (item.ItemClass >= 0) {
        NovaItems_DrawThing(item.ItemClass, item.ItemIndex, place, chosen, 1);
        if (count > 0) NovaUI_Text(x + size - 2.5, y + size - 14.5, string(count), 0.91, c_white, 1);
    } else if (missing >= 0) NovaItems_DrawThing(missing, 0, place, 0, 0.35, #0A0710);
    if (chosen) NovaUI_Cursor(panel.cursor, x, y, size, size);
}

function NovaCompanion_Footer(panel, x, y, width, can) {
    var item = NovaCompanion_Selected(panel), camera = NovaThird_Can() && NovaThird_Fits(), space = camera ? width - 68 : width;
    var actions = item != undefined && (global.ItemData[item.ItemClass].CanUse || NovaInventory_CanDrop(item));
    NovaUI_Panel(x, y, space, 43);
    if (item != undefined || (panel.bag >= 0 && Inventory_CountBagItems(panel.bag) == 0)) {
        var label = item == undefined ? Say("play.bag.empty") : Item_Name(item.ItemClass, item.ItemIndex, item.Amount);
        var font_size = NovaUI_Fitting(label, space - 9, 1.05);
        NovaUI_Text(x + space / 2, y + (actions ? 10 : 21) - font_size * 7.5, label, font_size, NovaGold, 0.5);
    } else {
        var items = global.Inventory.ItemData, middle = x + space / 2;
        NovaUI_Icon(sItem_Rupee, 2, middle - 43, y + 13, 17);
        NovaUI_Text(middle - 27, y + 13, string(items[ItemClass.Rupee].Amount), 1.05);
        NovaUI_Icon(items[ItemClass.MasterKey].Owns[0] ? sItem_Key_Master : sItem_Key, 0, middle + 9, y + 13, 17);
        NovaUI_Text(middle + 30, y + 13, string(items[ItemClass.Key].Amount), 1.05);
    }
    if (actions) {
        var cell = panel.selected.cell;
        for (var i = 0; i < 2; i++) {
            var allowed = can && (i == 0 ? NovaInventory_CanUse(item) : NovaInventory_CanDrop(item));
            var px = x + 3 + i * (space - 4) / 2, wide = (space - 8) / 2;
            NovaUI_Button(px, y + 19, wide, 21, i == 0 ? Say("play.bag.use") : Say("play.bag.drop"), false, 0.96, allowed ? 1 : 0.36);
            if (allowed && NovaCompanion_Hit(panel, px, y + 18, wide, 24)) NovaCompanion_Tap((i == 0 ? NovaCompanionTap.Use : NovaCompanionTap.Drop) + NovaCompanion_Number(cell));
        }
    }
    if (camera) {
        var px = x + width - 62, above = global.NovaCamera == 0;
        NovaUI_Button(px, y, 62, 43, "", false, 1, can ? 1 : 0.5);
        var word = Say("options.camera"), next = above ? Say("options.camera.2") : Say("options.camera.1");
        NovaUI_Text(px + 31, y + 5, word, NovaUI_Fitting(word, 55, 0.96), NovaQuiet, 0.5);
        NovaUI_Text(px + 31, y + 22, next, NovaUI_Fitting(next, 55, 1.06), NovaCream, 0.5);
        if (can && NovaCompanion_Hit(panel, px, y, 62, 43)) NovaCompanion_Tap(NovaCompanionTap.Camera);
    }
}
