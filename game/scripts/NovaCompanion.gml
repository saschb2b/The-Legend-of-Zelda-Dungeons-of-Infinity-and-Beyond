// The second display is local. Only a choice that changes the adventure travels, through the same buttons as a tap in the inventory.
// NovaCompanionPicture draws it. The item and the action are checked again in the step that takes the choice, even on a device with no second display.

global.NovaCompanionWanted = false;
global.NovaCompanion = undefined;

function NovaCompanion_Close() {
    var panel = global.NovaCompanion;
    if (panel == undefined) return;
    if (surface_exists(panel.picture)) surface_free(panel.picture);
    NovaPartyMap_Free(panel.map);
    global.NovaCompanion = undefined;
    NovaWindow_SetCompanion(false);
}

function NovaCompanion_Here() {
    return beyond_party_now() == max(0, beyond_party_only());
}

function NovaCompanion_CanPlay() {
    return !NovaContextBlocked() && !global.LinkDead && !global.DisableMenus && global.DB_Inst == noone && !instance_exists(oChessBoard)
        && (oLink.State == LinkState.Standing || oLink.State == LinkState.Walking);
}

// Physical slots, independent of the order of the page. Six pieces of gear, three foods, one bomb slot, three pendants, six gems and ten loose items.
// The main bag's first row holds the bags themselves. A tap opens those here without sending anything.
function NovaCompanion_First(bag) {
    static first = [0, 6, 9, 10, 13, 19, 29];
    return first[bag];
}

function NovaCompanion_Number(cell) {
    return NovaCompanion_First(cell[0]) + cell[1] - (cell[0] == InventoryBag.Main ? global.Inventory.Bags[InventoryBag.Main].Columns : 0);
}

function NovaCompanion_Cell(number) {
    if (number < 0 || number >= NovaCompanion_First(Inventory_Bags)) return undefined;
    var bag = 0;
    while (number >= NovaCompanion_First(bag + 1)) bag++;
    var held = global.Inventory.Bags[bag], slot = number - NovaCompanion_First(bag) + (bag == InventoryBag.Main ? held.Columns : 0);
    if (slot >= held.SlotCount || held.Slots[slot].Locked || held.Slots[slot].ItemClass == -1) return undefined;
    if (bag != InventoryBag.Main && bag != InventoryBag.Gear && !held.Owns) return undefined;
    return [bag, slot];
}

// Each of the six pages uses at most ten of its 32 numbers. The upper sixteen give 96 distinct taps without changing any existing number.
enum NovaCompanionTap { Equip = 0, Use = 30, Drop = 60, Map = 90, Camera = 91 }
function NovaCompanion_Tap(choice) {
    if (beyond_party_apart()) {
        if (choice != NovaCompanionTap.Camera) NovaPartyWire_Tap(NovaWireTap.Thing + (choice div 16) * 32 + 16 + (choice mod 16));
    } else global.NovaCompanion.tap = choice;
}

function NovaCompanion_Take() {
    if (beyond_party_apart()) {
        var tap = NovaPartyWire_Tapped(beyond_party_now()) - NovaWireTap.Thing;
        if (tap < 0 || tap >= NovaWireTap.Action - NovaWireTap.Thing || tap mod 32 < 16) return -1;
        return (tap div 32) * 16 + (tap mod 16);
    }
    var panel = global.NovaCompanion;
    if (panel == undefined || beyond_party_now() != 0) return -1;
    var choice = panel.tap;
    panel.tap = -1;
    return choice;
}

// In oGame, once for each player. True is a press of the ordinary map button.
function NovaCompanion_Step() {
    var choice = NovaCompanion_Take();
    if (choice < 0) return false;
    if (choice == NovaCompanionTap.Map) return instance_exists(oMap) || NovaCompanion_CanPlay();
    if (!NovaCompanion_CanPlay() || input_check_pressed("inventory") || input_check_pressed("map") || input_check_pressed("menu_access")
        || input_check_pressed("item") || input_check_pressed("action") || input_check_pressed("sword")) return false;
    if (choice == NovaCompanionTap.Camera) {
        if (!beyond_party_apart() && NovaThird_Can() && NovaThird_Fits()) NovaOption_Set("camera", 1 - global.NovaCamera);
        return false;
    }
    if (choice >= NovaCompanionTap.Map) return false;
    var cell = NovaCompanion_Cell(choice mod 30);
    if (cell == undefined) return false;
    var item = global.Inventory.Bags[cell[0]].Slots[cell[1]];
    if (choice < NovaCompanionTap.Use) {
        if (!global.ItemData[item.ItemClass].CanEquip || array_equals(cell, global.Inventory.SlotEquiped)) return false;
        NovaInventory_Equip(cell);
    } else if (choice < NovaCompanionTap.Drop) {
        if (!NovaInventory_CanUse(item) || !Inventory_UseItem(cell, true)) return false;
        if (item.ItemClass == ItemClass.Cape) global.Inventory.SlotEquiped = cell;
        audio_play_sound(Sound_TextDone, 1, false);
    } else if (NovaInventory_CanDrop(item)) {
        NovaInventory_Drop(cell);
        audio_play_sound(Sound_TextDone, 1, false);
    }
    return false;
}

// Only the picture takes longer. Back, the map button and the pause still follow the ordinary six steps on every device.
function NovaCompanion_Rise() {
    return global.NovaCompanion != undefined && global.NovaCompanion.visible && NovaCompanion_Here() && global.NovaBetweenRooms != 1;
}

// A function of oMap. On the way down Alpha alone brings the page home, also if closed very early.
function NovaCompanion_Lift() { return NovaUI_Ease(min(Alpha, clamp((current_time - NovaOpened) / 260, 0, 1))); }
