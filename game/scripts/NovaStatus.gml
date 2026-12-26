// The status display over the HD-2D picture: magic, the item in hand, counters and hearts, where the strip of the flat picture has them
// (NovaHUD.gml). They stand on a soft shade, so that they can be read over snow and over black, and they answer when something changes:
// lost hearts flash and break, rupees count up, a key drops in. What they show is oHUD's.
// Only what he has had is there: the bar, the slot and each counter come with the first thing for them, and stay until the adventure ends,
// also when they are empty again.
// Most of the time nothing moves there. So that a weak device doesn't draw forty areas for it in every picture, each half is a surface
// then, the hearts and all the rest, and only drawn itself while something on it moves.
// Who stands behind it can be seen through it.
// The functions belong to oRender, which keeps in `Status` what the last picture showed.

#macro NovaMagicGreen #5CE070
#macro NovaMagicBlink 330     // milliseconds of one blink of the bar
#macro NovaStatusTall 54      // down to the button of the item in hand
#macro NovaCountersLeft 63    // beside the bar and the slot
#macro NovaCountersWidth 99   // of all four, without the three gaps between them
#macro NovaHeartStep 17.4     // from one heart to the next on the smallest handheld, in 160ths of an inch
#macro NovaHeartMost 13       // but never more pixels of the game than this, or they are louder than the hero

enum NovaStatusPart { Bar, Slot, Rupees, Bombs, Arrows, Keys, Count }

function NovaStatus_New() {
    var found = global.Continue ? NovaStatus_Kept() : 0;
    var parts = [];
    for (var i = 0; i < NovaStatusPart.Count; i++) parts[i] = (found >> i) & 1;
    return {motion: NovaUI_NewMotion(), time: current_time, seen: false,
        begun: false, any: found > 0, parts: parts, // 0: not there yet, 1: there
        hearts: [], pieces: [], magic: 0, magic_flash: 0, magic_asked: -10000, item: -1, item_new: 1,
        // Rupees, bombs, arrows, keys: the last number, how much it still moves, whether it went up. NovaStatus_ReadCounters adds the rest
        counters: [{last: 0, moves: 0, up: false}, {last: 0, moves: 0, up: false}, {last: 0, moves: 0, up: false}, {last: 0, moves: 0, up: false}],
        // Where the bar with the slot, the counters, the hearts and the word in the lower corner lie, in units: [x, y, width, height]
        places: [[0, 0, 0, 0], [0, 0, 0, 0], [0, 0, 0, 0], [0, 0, 0, 0]],
        passed: 0, halves: [NovaStatus_NewHalf(), NovaStatus_NewHalf()], corner: NovaStatus_NewHalf()};
}

// `clear`: how much one sees through it, 0 to 1. `waits`: so many steps it stays that way after nobody is behind it any more
function NovaStatus_NewHalf() { return {surface: -1, painted: false, shown: [], moves: true, clear: 0, waits: 0, motion: NovaUI_NewMotion()}; }

function NovaStatus_Free() {
    for (var i = 0; i < 2; i++) if (surface_exists(Status.halves[i].surface)) surface_free(Status.halves[i].surface);
}

// A unit is as large as a pixel of the flat picture on a small screen and three quarters of it on a large one
function NovaStatus_Scale(layout) {
    var fit = min(layout.world_x, layout.world_y);
    return max(min(fit, 2), fit * 0.75);
}

function NovaStatus_Draw(layout, there) {
    var status = Status;
    var part = NovaUI_Move(status.motion, there, 6);
    status.passed = clamp((current_time - status.time) * 0.06, 0, 6);
    status.time = current_time;
    if (part <= 0 || !instance_exists(oHUD)) {
        status.seen = false;
        return;
    }
    NovaStatus_LookForNew(status);
    var scale = NovaStatus_Scale(layout);
    var width = layout.world_width / scale;
    var alpha = part * oHUD.MainAlpha;
    var share = NovaStatus_Share(layout, scale);
    var capacity = global.Inventory.ItemData[ItemClass.HeartPiece].Amount;
    var hearts_x = share.edge - min(capacity, share.columns) * share.step;
    var tall = ceil(capacity / share.columns) * share.grown;
    NovaStatus_LookBehind(status, layout, scale);
    NovaUI_Begin(layout.world_left, layout.world_top, scale);
    if (status.any) NovaStatus_DrawHalf(status.halves[0], layout, NovaStatus_Things(status, share.gap), [-54, -64, 273, 130], alpha, NovaStatus_PaintThings, share.gap);
    NovaStatus_DrawHalf(status.halves[1], layout, [hearts_x, share.step, capacity, NovaStatus_Health(capacity), oHUD.HealthLowPulse > 0], [hearts_x - 40, -64, width + 104 - hearts_x, 108 + 9 * tall],
        alpha, NovaStatus_PaintHearts, [hearts_x, capacity, share]);
    NovaUI_End();
    status.seen = true;
}

// `shown` is everything that it depends on, `box` where it lies: [x, y, width, height]. `paint` answers whether something still moves
function NovaStatus_DrawHalf(half, layout, shown, box, alpha, paint, given) {
    alpha *= NovaStatus_Shown(half);
    array_push(shown, layout.world_left, layout.world_top, layout.world_width, layout.world_height, layout.screen_width);
    if (!array_equals(shown, half.shown)) {
        half.shown = shown;
        half.moves = true;
    }
    if (half.moves) {
        global.NovaUI.alpha = alpha;
        half.moves = paint(Status, given);
        half.painted = false;
        return;
    }
    // Its surface has whole pixels of the screen and none beside it
    var scale = global.NovaUI.scale;
    var left = max(0, floor(layout.world_left + box[0] * scale));
    var top = max(0, floor(layout.world_top + box[1] * scale));
    if (!half.painted || !surface_exists(half.surface)) {
        var right = min(layout.screen_width, ceil(layout.world_left + (box[0] + box[2]) * scale));
        var bottom = min(layout.screen_height, ceil(layout.world_top + (box[1] + box[3]) * scale));
        half.surface = NovaUI_BeginSurface(half.surface, right - left, bottom - top, layout.world_left - left, layout.world_top - top, scale);
        paint(Status, given);
        NovaUI_EndSurface();
        half.painted = true;
    }
    NovaUI_DrawSurface(half.surface, (left - layout.world_left) / scale, (top - layout.world_top) / scale, alpha);
}

// The gap between two counters, and the hearts: how far apart, how many in a row, where a row ends, how much larger than usual. On a
// phone they are as large for the eye as on the smallest handheld, where 640 x 480 are nine centimetres wide, if there is room
function NovaStatus_Share(layout, scale) {
    var width = layout.world_width / scale;
    var usual = width < 300 ? 8.6 : 9.8;
    var seen = min(NovaHeartStep * NovaWindow_Density(), NovaHeartMost * layout.world_y) / scale;
    var free = NovaStatus_FreeRoom(layout, scale, width);
    var gap = clamp((free.left - NovaCountersLeft - NovaCountersWidth) / 3, 4, width < 300 ? 6 : 11);
    var rows = NovaStatus_HeartRows(free.edge - max(free.right, NovaCountersLeft + NovaCountersWidth + 3 * gap + 8), usual, seen);
    return {gap: gap, step: rows.step, columns: rows.columns, edge: free.edge, grown: rows.step / usual};
}

// What the buttons on a touch screen leave: the counters end at `left`, the hearts stand between `right` and `edge`. Held across, a phone
// has STATUS over the middle of the picture's upper edge, and R may reach over its corner. The bag has other sizes for them than the game, and
// nothing moves when it opens
function NovaStatus_FreeRoom(layout, scale, width) {
    var free = {left: width, right: 0, edge: width - 14};
    if (!layout.touch) return free;
    for (var button = NovaTouch.A; button <= NovaTouch.Pad; button++) for (var use = NovaTouchUse.Page; use <= NovaTouchUse.Play; use++) {
        var place = NovaTouch_Place(button, use);
        var top = (place[1] - layout.world_top) / scale;
        if (top > NovaStatusTall || top + place[3] / scale < 10) continue;
        var from = (place[0] - layout.world_left) / scale;
        var to = from + place[2] / scale;
        if (from > width * 0.75) free.edge = min(free.edge, from - 5);
        else if (to > width * 0.4) {
            free.left = from - 4;
            free.right = to + 6;
        }
    }
    return free;
}

// How many hearts stand in a row, and how far apart. `usual` is as far as on a large screen, where ten have room. If the eye wants them
// larger, ten stand in a row only where they hardly get smaller for it, and otherwise eight: sixteen are the most, two such rows. Before a
// row has fewer than that, all shrink to the usual size
function NovaStatus_HeartRows(width, usual, seen) {
    if (seen <= usual) return {step: usual, columns: 10};
    var columns = width >= 9.4 * seen ? 10 : clamp(floor(width / usual), 5, 8);
    return {step: max(usual, min(seen, width / columns)), columns: columns};
}

// The hero or an enemy behind one half, or behind the word in the lower corner (NovaPrompt.gml), makes it clear. It comes back a while after
// he has left, so that nothing flickers while somebody walks along its edge
function NovaStatus_LookBehind(status, layout, scale) {
    var across = layout.world_x / scale;
    var down = layout.world_y / scale;
    var bodies = [];
    with (oLink) array_push(bodies, NovaStatus_Body(across, down));
    with (oEnemy) if (CanHurtLink) array_push(bodies, NovaStatus_Body(across, down)); // not one that waits unseen, and no chicken
    var halves = [status.halves[0], status.halves[1], status.corner];
    for (var i = 0; i < 3; i++) {
        var half = halves[i];
        var hides = false;
        for (var j = 0; j < array_length(bodies); j++) hides = hides || NovaStatus_Hides(status, i, bodies[j]);
        half.waits = hides ? 40 : max(0, half.waits - status.passed);
        half.clear = NovaUI_Move(half.motion, half.waits > 0, 12);
    }
}

function NovaStatus_Shown(half) { return 1 - 0.58 * half.clear; }

// Where an instance stands in the picture, in units: [x, y, width, height]. The box with which it touches others is flat, it is higher
function NovaStatus_Body(across, down) {
    var feet = NovaHD_Point((bbox_left + bbox_right) / 2, bbox_bottom);
    var width = bbox_right - bbox_left + 4;
    var height = max(24, bbox_bottom - bbox_top);
    return [(feet[0] - width / 2) * across, (feet[1] - height) * down, width * across, height * down];
}

// Whether one half hides something of a body: the first has two places. A corner that touches the other doesn't count, and above unit 10
// there is nothing to see
function NovaStatus_Hides(status, half, body) {
    for (var i = half == 0 ? 0 : half + 1; i <= half + 1; i++) {
        var place = status.places[i];
        var across = min(body[0] + body[2], place[0] + place[2]) - max(body[0], place[0]);
        var down = min(body[1] + body[3], place[1] + place[3]) - max(body[1], place[1], 10);
        if (across > 0 && down > 0 && across * down > 60) return true;
    }
    return false;
}

// ---- What is there

function NovaStatus_LookForNew(status) {
    var parts = status.parts;
    var items = global.Inventory.ItemData;
    if (parts[NovaStatusPart.Bar] < 1 || parts[NovaStatusPart.Slot] < 1) {
        var needs = NovaStatus_Needs();
        NovaStatus_Come(status, NovaStatusPart.Bar, needs[0]);
        NovaStatus_Come(status, NovaStatusPart.Slot, needs[1]);
    }
    NovaStatus_Come(status, NovaStatusPart.Rupees, items[ItemClass.Rupee].Amount > 0);
    NovaStatus_Come(status, NovaStatusPart.Bombs, items[ItemClass.Bombs].Amount[0] > 0);
    NovaStatus_Come(status, NovaStatusPart.Arrows, items[ItemClass.Arrows].Amount[0] > 0);
    NovaStatus_Come(status, NovaStatusPart.Keys, items[ItemClass.Key].Amount > 0 || items[ItemClass.MasterKey].Owns[0]);
    status.begun = NovaHD_On();
}

// What he has when the adventure begins is there at once. The flat picture shows none of it, but what he finds there counts too
function NovaStatus_Come(status, index, needed) {
    var part = status.parts[index];
    if (part == 1 || (part == 0 && !needed)) return;
    status.parts[index] = status.begun ? min(1, part + status.passed / 14) : 1;
    status.any = true;
}

// First the others make room for a new part, then it appears
function NovaStatus_Room(part) { return NovaUI_Ease(part * 1.5); }
function NovaStatus_Light(part) { return NovaUI_Ease(part * 1.5 - 0.5); }

// For the bar: magic, or a thing that uses it up. For the slot: whatever can lie in it
function NovaStatus_Needs() {
    var bar = global.Inventory.ItemData[ItemClass.Magic].Amount > 0;
    var slot = false;
    var bags = global.Inventory.Bags;
    for (var i = 0; i < array_length(bags); i++) {
        var slots = bags[i].Slots;
        for (var j = 0; j < array_length(slots); j++) {
            var item_class = slots[j].ItemClass;
            if (item_class == -1) continue;
            if (global.ItemData[item_class].CanEquip) slot = true;
            switch (item_class) {
                case ItemClass.Ring:
                case ItemClass.Powder:
                case ItemClass.Medallion:
                case ItemClass.Cape: bar = true; break;
            }
        }
    }
    return [bar, slot];
}

// Beside the save, for the adventure that goes on later. One without this note may have had everything
function NovaStatus_Keep() {
    var found = 0;
    for (var i = 0; i < NovaStatusPart.Count; i++) if (oRender.Status.parts[i] > 0) found += 1 << i;
    ini_open("nova-menu.ini");
    ini_write_real("Found", NovaPlayed_Key(global.UserIndex), found);
    ini_close();
}

function NovaStatus_Kept() {
    ini_open("nova-menu.ini");
    var found = ini_read_real("Found", NovaPlayed_Key(global.UserIndex), (1 << NovaStatusPart.Count) - 1);
    ini_close();
    return found;
}

// ---- Magic, the item in hand, counters

function NovaStatus_Things(status, gap) {
    var items = global.Inventory.ItemData;
    var shown = array_concat([gap, oHUD.MagicW, items[ItemClass.Rupee].Amount, items[ItemClass.Bombs].Amount[0], items[ItemClass.Arrows].Amount[0], items[ItemClass.Key].Amount,
        Inventory_MaxAmount(ItemClass.Bombs), Inventory_MaxAmount(ItemClass.Arrows), items[ItemClass.MasterKey].Owns[0], NovaStatus_MagicBlinks(status)], status.parts);
    if (Inventory_ItemIsEquiped) {
        var item = Inventory_EquipedItem;
        array_push(shown, item.ItemClass, item.ItemIndex, item.Amount, items[ItemClass.BombBag].Owns[0], NovaUI_GlyphKey(NovaBinding("item")), Known.item_button);
    }
    return shown;
}

function NovaStatus_PaintThings(status, gap) {
    var parts = status.parts;
    var counters = NovaStatus_ReadCounters(status, gap);
    var item_x = 14 + 13 * NovaStatus_Room(parts[NovaStatusPart.Bar]);
    var counters_x = item_x + 36 * NovaStatus_Room(parts[NovaStatusPart.Slot]);
    var end_x = counters_x;
    var any = max(parts[NovaStatusPart.Bar], parts[NovaStatusPart.Slot]);
    for (var i = 0; i < 4; i++) {
        end_x += counters[i].width * NovaStatus_Room(counters[i].part);
        any = max(any, counters[i].part);
    }
    status.places[0] = [0, 0, counters_x - 9, 60];
    status.places[1] = [0, 0, end_x - gap, 28];
    NovaUI_Shade(-20, -30, end_x + 10, 62, 34, 0.42 * NovaUI_Ease(any));
    var alpha = global.NovaUI.alpha;
    global.NovaUI.alpha = alpha * NovaStatus_Light(parts[NovaStatusPart.Bar]);
    var moves = parts[NovaStatusPart.Bar] > 0 && NovaStatus_Magic(status, 14, 12);
    global.NovaUI.alpha = alpha * NovaStatus_Light(parts[NovaStatusPart.Slot]);
    moves = (parts[NovaStatusPart.Slot] > 0 && NovaStatus_Item(status, item_x, 12)) || moves;
    for (var i = 0; i < 4; i++) {
        global.NovaUI.alpha = alpha * NovaStatus_Light(counters[i].part);
        if (counters[i].part > 0) NovaStatus_Counter(counters[i], counters_x, 18);
        counters_x += counters[i].width * NovaStatus_Room(counters[i].part);
        moves = moves || counters[i].moves > 0;
    }
    global.NovaUI.alpha = alpha;
    return moves;
}

// Somebody wants to use what needs more magic than there is: beside the tone for "no" the bar blinks twice, in both views, and once more for whoever
// tries again meanwhile
function NovaStatus_AskMagic() {
    with (oRender) {
        if (!NovaStatus_MagicBlinks(Status)) Status.magic_asked = current_time;
        else if (current_time - Status.magic_asked >= NovaMagicBlink) Status.magic_asked += NovaMagicBlink;
    }
}
function NovaStatus_MagicBlinks(status) { return current_time - status.magic_asked < 2 * NovaMagicBlink; }

// How bright it is now, 0 to 1
function NovaStatus_MagicBlink(status) {
    return NovaStatus_MagicBlinks(status) ? 0.5 - 0.5 * cos(2 * pi * (current_time - status.magic_asked) / NovaMagicBlink) : 0;
}

// A slim glass with a bright frame, so that one sees it when it is empty
function NovaStatus_Magic(status, x, y) {
    var height = 38;
    var passed = status.passed;
    var magic = clamp(oHUD.MagicW / MAGICAMOUNT_MAX, 0, 1);
    if (!status.seen) status.magic = magic;
    if (magic < status.magic - 0.02) status.magic_flash = 1;
    status.magic = abs(magic - status.magic) < 0.005 ? magic : lerp(status.magic, magic, 1 - power(0.8, passed));
    status.magic_flash = max(0, status.magic_flash - passed / 16);
    NovaUI_Glass(NovaGlass.Meter, x - 1, y - 1, 9, height + 2);
    var edge = max(1, round(global.NovaUI.pixels * 0.9)) / global.NovaUI.pixels;
    var tall = (height - 2 * edge) * status.magic;
    var blinks = NovaStatus_MagicBlinks(status);
    if (blinks) {
        var blink = NovaStatus_MagicBlink(status);
        NovaUI_Shade(x, y, 7, height, 9, 0.6 * blink, NovaMagicGreen);
        NovaUI_Fill(x + edge, y + edge, 7 - 2 * edge, height - 2 * edge, NovaMagicGreen, 0.5 * blink, 0.8);
    }
    var moves = status.magic != magic || status.magic_flash > 0 || blinks;
    if (tall <= 0) return moves;
    var top = y + height - edge - tall;
    NovaUI_Shade(x + 1, top, 5, tall, 4, 0.35, NovaMagicGreen);
    NovaUI_Fill(x + edge, top, 7 - 2 * edge, tall, merge_color(NovaMagicGreen, c_white, status.magic_flash * 0.8), 1, 0.8, 0.25);
    NovaUI_Fill(x + edge + 0.8, top + 0.6, 1, max(0, tall - 1.4), c_white, 0.35);
    return moves;
}

// The item in hand and its button
function NovaStatus_Item(status, x, y) {
    var size = 27;
    if (!Inventory_ItemIsEquiped) {
        status.item = -1;
        NovaUI_Glass(NovaGlass.Tag, x, y, size, size, 0.5);
        return false;
    }
    var item = Inventory_EquipedItem;
    var object = ObjIndexFromItemClass(item.ItemClass);
    var key = item.ItemClass * 100 + item.ItemIndex;
    if (status.item != key) status.item_new = status.seen ? 0 : 1;
    status.item = key;
    status.item_new = min(1, status.item_new + status.passed / 9);
    var shown = NovaUI_EaseOut(status.item_new);
    NovaUI_Glass(NovaGlass.Tag, x, y, size, size);
    if (object == -1) return false;
    // The game knows how each of them lies in a square of 16 pixels
    var scale = 1.25 * (0.7 + 0.3 * shown);
    var picture = object_get_sprite(object);
    var offset = Inventory_GetPosOffset(picture, item.ItemIndex);
    NovaUI_Sprite(picture, item.ItemIndex, x + size / 2 + (offset[0] - 8) * scale, y + size / 2 - 1 + (offset[1] - 8) * scale, scale, shown);
    var bomb_bag = item.ItemClass == ItemClass.Bombs && global.Inventory.ItemData[ItemClass.BombBag].Owns[0];
    if (item.Amount > 1 || bomb_bag || global.ItemData[item.ItemClass].Type == ItemType.Inv_Chrg) {
        // On a phone it grows with the hearts, up to the size of the counters
        var number = clamp(NovaWindow_Density() / global.NovaUI.scale, 0.72, 1);
        NovaUI_Text(x + size - 2.5, y + 23 - 13.2 * number, string(item.Amount), number, c_white, 1);
    }
    var binding = NovaBinding("item");
    NovaUI_Glyph(binding, x + (size - NovaUI_GlyphWidth(binding, NovaHint_Size())) / 2, y + size + 3, NovaHint_Size(), NovaUI_Ease(Known.item_button));
    return status.item_new < 1;
}

// Rupees, bombs, arrows, keys: how each of them stands now, and how much room it takes
function NovaStatus_ReadCounters(status, gap) {
    var items = global.Inventory.ItemData;
    var master = items[ItemClass.MasterKey].Owns[0];
    var values = [items[ItemClass.Rupee].Amount, items[ItemClass.Bombs].Amount[0], items[ItemClass.Arrows].Amount[0], items[ItemClass.Key].Amount];
    var most = [-1, Inventory_MaxAmount(ItemClass.Bombs), Inventory_MaxAmount(ItemClass.Arrows), -1];
    // From where on a picture has colour, and how wide that is
    var sprites = [sItem_Rupee, sItem_Bombs, sItem_Arrows, master ? sItem_Key_Master : sItem_Key];
    var lefts = [0, 2, 5, master ? 2 : 5];
    var widths = [8, 13, 7, master ? 12 : 7];
    var digits = [4, 2, 2, 1];
    for (var i = 0; i < 4; i++) {
        var counter = status.counters[i];
        counter.part = status.parts[NovaStatusPart.Rupees + i];
        if (status.seen && values[i] != counter.last) {
            counter.moves = 1;
            counter.up = values[i] > counter.last;
        }
        counter.last = values[i];
        // A new one moves as soon as it can be seen
        if (counter.part >= 0.5) counter.moves = max(0, counter.moves - status.passed / (i == 3 ? 22 : 12));
        counter.key = i == 3;
        counter.master = i == 3 && master;
        counter.full = values[i] > 0 && values[i] == most[i];
        counter.sprite = sprites[i];
        counter.frame = i > 0 ? 0 : (counter.moves > 0 ? (current_time div 60) mod 6 : 2);
        counter.left = lefts[i];
        counter.picture = widths[i];
        counter.width = widths[i] + 2.5 + max(digits[i], string_length(string(values[i]))) * 6 + gap;
    }
    return status.counters;
}

function NovaStatus_Counter(counter, x, y) {
    var alpha = counter.last > 0 || counter.master || counter.moves > 0 ? 1 : 0.64;
    // A new key falls to its place, everything else hops
    var hop = -2.2 * sin(counter.moves * pi);
    if (counter.key && counter.up) {
        var fall = 1 - counter.moves;
        hop = fall < 0.55 ? -13 * (1 - sqr(fall / 0.55)) : -2.5 * sin((fall - 0.55) / 0.45 * pi);
    }
    NovaUI_Sprite(counter.sprite, counter.frame, x - counter.left + sprite_get_xoffset(counter.sprite), y - 7 + hop + sprite_get_yoffset(counter.sprite), 1, alpha);
    x += counter.picture + 2.5;
    if (counter.master) {
        NovaUI_Sprite(sHUD_Infinite, 0, x + sprite_get_xoffset(sHUD_Infinite), y - 3 + sprite_get_yoffset(sHUD_Infinite), 1, alpha);
        return;
    }
    var number = string(counter.last);
    NovaUI_Text(x, y - 7.5, number, 1, counter.full ? NovaKeyWord : merge_color(NovaCream, c_white, counter.moves), 0, alpha);
    // Full: not by its colour alone
    if (counter.full) NovaUI_Fill(x, y + 7, NovaUI_TextWidth(number) - 1, 1, NovaKeyWord, 0.9);
}

// ---- Hearts

function NovaStatus_Health(capacity) { return clamp(LinkHealth - oHUD.AddHealth, 0, capacity); }

// `given` is [x, capacity, NovaStatus_Share]
function NovaStatus_PaintHearts(status, given) {
    var share = given[2];
    var width = min(given[1], share.columns) * share.step;
    var rows = ceil(given[1] / share.columns);
    status.places[2] = [given[0], 0, width, 12 + rows * share.step];
    NovaUI_Shade(given[0] - 6, -30, width + 50, 40 + 9 * rows * share.grown, 34, 0.38);
    return NovaStatus_Hearts(status, given[0], 12, share.step, given[1], status.passed, share.columns, share.grown);
}

// `status` remembers how each of them stood. The inventory has its own (NovaItems.gml). `grown` is how much larger they are than usual.
// Answers whether something still moves
function NovaStatus_Hearts(status, x, y, step, capacity, passed, columns = 10, grown = 1) {
    var health = NovaStatus_Health(capacity);
    var size = step + 0.9 * grown;
    // The game lets them beat once whenever the warning sounds, every four seconds. In between they do it by themselves, more quietly
    var low = oHUD.HealthLowPulse;
    var few = health > 0 && health < min(4 - global.ChallengeOptions[ChallengeOption.StartingHearts], 2);
    if (few) low = max(low, 0.5 * sqr(max(0, sin(current_time / 300))));
    var moves = few || low > 0;
    while (array_length(status.hearts) < capacity) array_push(status.hearts, {full: 0, shown: 0, flash: 0, gleam: 0});
    NovaUI_BeginHearts(size);
    for (var i = 0; i < capacity; i++) {
        var heart = status.hearts[i];
        var full = NovaUI_Quarters(health - i);
        var heart_x = x + (i mod columns) * step;
        var heart_y = y + (i div columns) * step;
        if (!status.seen) heart.shown = full;
        else if (full < heart.full) {
            heart.flash = 1;
            if (full == 0) array_push(status.pieces, {x: heart_x, y: heart_y, age: 0});
        } else if (full > heart.full && full == 1) heart.gleam = 1;
        heart.full = full;
        heart.shown = heart.shown < full ? min(full, heart.shown + passed * 0.05) : max(full, heart.shown - passed * 0.05);
        heart.flash = max(0, heart.flash - passed / 16);
        heart.gleam = max(0, heart.gleam - passed / 24);
        moves = moves || heart.shown != full || heart.flash > 0 || heart.gleam > 0;
        var more = size * (0.16 * sin(heart.gleam * pi) + (full > 0 ? 0.09 * low : 0));
        NovaUI_DrawHeart(heart_x - more / 2, heart_y - more / 2, size + more, heart.shown, 1, heart.flash * 0.85, max(sin(heart.gleam * pi), full > 0 ? low * 0.9 : 0));
    }
    // Both halves of a broken one fall apart
    for (var i = array_length(status.pieces) - 1; i >= 0; i--) {
        var piece = status.pieces[i];
        piece.age += passed / 26;
        if (piece.age >= 1) {
            array_delete(status.pieces, i, 1);
            continue;
        }
        var fall = (-5 * piece.age + 22 * sqr(piece.age)) * grown;
        for (var side = 0; side < 2; side++) {
            draw_sprite_part_ext(sNovaHeart, 0, side * 24, 0, 24, 48, piece.x + side * size / 2 + (side * 2 - 1) * (0.5 + 5 * piece.age) * grown, piece.y + fall,
                size / 48, size / 48, make_color_rgb(255, 255 * (1 - piece.age), 0), (1 - piece.age) * global.NovaUI.alpha);
        }
    }
    shader_reset();
    return moves || array_length(status.pieces) > 0;
}
