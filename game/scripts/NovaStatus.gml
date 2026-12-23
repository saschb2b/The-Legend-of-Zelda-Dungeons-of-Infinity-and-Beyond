// The status display over the HD-2D picture: magic, the item in hand, counters and hearts, where the strip of the flat picture has them
// (NovaHUD.gml). They stand on a soft shade, so that they can be read over snow and over black, and they answer when something changes:
// lost hearts flash and break, rupees count up, a key drops in. What they show is oHUD's.
// The functions belong to oRender, which keeps in `Status` what the last picture showed.

#macro NovaMagicGreen #5CE070

function NovaStatus_New() {
    return {motion: NovaUI_NewMotion(), time: current_time, seen: false,
        hearts: [], pieces: [], magic: 0, magic_flash: 0, item: -1, item_new: 1,
        // Rupees, bombs, arrows, keys: the last number, how much it still moves, whether it went up
        counters: [{last: 0, moves: 0, up: false}, {last: 0, moves: 0, up: false}, {last: 0, moves: 0, up: false}, {last: 0, moves: 0, up: false}]};
}

// A unit is as large as a pixel of the flat picture on a small screen and three quarters of it on a large one
function NovaStatus_Scale(layout) {
    var fit = min(layout.world_x, layout.world_y);
    return max(min(fit, 2), fit * 0.75);
}

function NovaStatus_Draw(layout, there) {
    var status = Status;
    var part = NovaUI_Move(status.motion, there, 6);
    var passed = clamp((current_time - status.time) * 0.06, 0, 6);
    status.time = current_time;
    if (part <= 0 || !instance_exists(oHUD)) {
        status.seen = false;
        return;
    }
    var scale = NovaStatus_Scale(layout);
    var width = layout.world_width / scale;
    NovaUI_Begin(layout.world_left, layout.world_top, scale);
    global.NovaUI.alpha = part * oHUD.MainAlpha;
    var capacity = global.Inventory.ItemData[ItemClass.HeartPiece].Amount;
    var columns = min(capacity, 10);
    var step = width < 300 ? 8.6 : 9.8;
    var hearts_x = width - 14 - columns * step;
    NovaUI_Shade(-20, -30, 205, 62, 34, 0.42);
    NovaUI_Shade(hearts_x - 6, -30, columns * step + 50, 40 + 9 * ceil(capacity / 10), 34, 0.38);
    NovaStatus_Magic(status, 14, 12, passed);
    NovaStatus_Item(status, 27, 12, passed);
    NovaStatus_Counters(status, 63, 18, width < 300 ? 6 : 11, passed);
    NovaStatus_Hearts(status, hearts_x, 12, step, capacity, passed);
    status.seen = true;
    NovaUI_End();
}

// ---- Magic, a slim glass

function NovaStatus_Magic(status, x, y, passed) {
    var height = 38;
    var magic = clamp(oHUD.MagicW / MAGICAMOUNT_MAX, 0, 1);
    if (!status.seen) status.magic = magic;
    if (magic < status.magic - 0.02) status.magic_flash = 1;
    status.magic = abs(magic - status.magic) < 0.005 ? magic : lerp(status.magic, magic, 1 - power(0.8, passed));
    status.magic_flash = max(0, status.magic_flash - passed / 16);
    NovaUI_Glass(NovaGlass.Track, x, y, 7, height);
    var edge = max(1, round(global.NovaUI.pixels * 0.9)) / global.NovaUI.pixels;
    var tall = (height - 2 * edge) * status.magic;
    if (tall <= 0) return;
    var top = y + height - edge - tall;
    NovaUI_Shade(x + 1, top, 5, tall, 4, 0.30 + 0.10 * sin(current_time / 420), NovaMagicGreen);
    NovaUI_Fill(x + edge, top, 7 - 2 * edge, tall, merge_color(NovaMagicGreen, c_white, status.magic_flash * 0.8), 1, 0.8, 0.25);
    NovaUI_Fill(x + edge + 0.8, top + 0.6, 1, max(0, tall - 1.4), c_white, 0.35);
}

// ---- The item in hand and its button

function NovaStatus_Item(status, x, y, passed) {
    var size = 27;
    if (!Inventory_ItemIsEquiped) {
        status.item = -1;
        NovaUI_Glass(NovaGlass.Tag, x, y, size, size, 0.5);
        return;
    }
    var item = Inventory_EquipedItem;
    var object = ObjIndexFromItemClass(item.ItemClass);
    var key = item.ItemClass * 100 + item.ItemIndex;
    if (status.item != key) status.item_new = status.seen ? 0 : 1;
    status.item = key;
    status.item_new = min(1, status.item_new + passed / 9);
    var shown = NovaUI_EaseOut(status.item_new);
    NovaUI_Glass(NovaGlass.Tag, x, y, size, size);
    if (object == -1) return;
    // The game knows how each of them lies in a square of 16 pixels
    var scale = 1.25 * (0.7 + 0.3 * shown);
    var picture = object_get_sprite(object);
    var offset = Inventory_GetPosOffset(picture, item.ItemIndex);
    NovaUI_Sprite(picture, item.ItemIndex, x + size / 2 + (offset[0] - 8) * scale, y + size / 2 - 1 + (offset[1] - 8) * scale, scale, shown);
    var bomb_bag = item.ItemClass == ItemClass.Bombs && global.Inventory.ItemData[ItemClass.BombBag].Owns[0];
    if (item.Amount > 1 || bomb_bag || global.ItemData[item.ItemClass].Type == ItemType.Inv_Chrg) NovaUI_Text(x + size - 2.5, y + 13.5, string(item.Amount), 0.72, c_white, 1);
    var binding = NovaBinding("item");
    NovaUI_Glyph(binding, x + (size - NovaUI_GlyphWidth(binding, 12)) / 2, y + size + 3, 12);
}

// ---- Rupees, bombs, arrows, keys

function NovaStatus_Counters(status, x, y, gap, passed) {
    var items = global.Inventory.ItemData;
    var values = [items[ItemClass.Rupee].Amount, items[ItemClass.Bombs].Amount[0], items[ItemClass.Arrows].Amount[0], items[ItemClass.Key].Amount];
    var full = [false, values[1] > 0 && values[1] == Inventory_MaxAmount(ItemClass.Bombs), values[2] > 0 && values[2] == Inventory_MaxAmount(ItemClass.Arrows), false];
    var sprites = [sItem_Rupee, sItem_Bombs, sItem_Arrows, sItem_Key];
    // From where on a picture has colour, and how wide that is
    var lefts = [0, 2, 5, 5];
    var widths = [8, 13, 7, 7];
    var rooms = [4, 2, 2, 1]; // digits
    for (var i = 0; i < 4; i++) {
        var counter = status.counters[i];
        if (status.seen && values[i] != counter.last) {
            counter.moves = 1;
            counter.up = values[i] > counter.last;
        }
        counter.last = values[i];
        counter.moves = max(0, counter.moves - passed / (i == 3 ? 22 : 12));
        var master = i == 3 && items[ItemClass.MasterKey].Owns[0];
        var alpha = values[i] > 0 || master || counter.moves > 0 ? 1 : 0.64;

        // A new key falls to its place, everything else hops
        var hop = -2.2 * sin(counter.moves * pi);
        if (i == 3 && counter.up) {
            var fall = 1 - counter.moves;
            hop = fall < 0.55 ? -13 * (1 - sqr(fall / 0.55)) : -2.5 * sin((fall - 0.55) / 0.45 * pi);
        }
        var frame = i == 0 ? (counter.moves > 0 ? (current_time div 60) mod 6 : 2) : (master ? 0 : 0);
        var sprite = master ? sItem_Key_Master : sprites[i];
        var left = master ? 2 : lefts[i];
        NovaUI_Sprite(sprite, frame, x - left + sprite_get_xoffset(sprite), y - 7 + hop + sprite_get_yoffset(sprite), 1, alpha);
        x += (master ? 12 : widths[i]) + 2.5;
        if (master) NovaUI_Sprite(sHUD_Infinite, 0, x + sprite_get_xoffset(sHUD_Infinite), y - 3 + sprite_get_yoffset(sHUD_Infinite), 1, alpha);
        else {
            var colour = full[i] ? NovaKeyWord : merge_color(NovaCream, c_white, counter.moves);
            NovaUI_Text(x, y - 7.5, string(values[i]), 1, colour, 0, alpha);
            // Full: not by its colour alone
            if (full[i]) NovaUI_Fill(x, y + 7, NovaUI_TextWidth(string(values[i])) - 1, 1, NovaKeyWord, 0.9);
        }
        x += max(rooms[i], string_length(string(values[i]))) * 6 + gap;
    }
}

// ---- Hearts

function NovaStatus_Hearts(status, x, y, step, capacity, passed) {
    var health = clamp(LinkHealth - oHUD.AddHealth, 0, capacity);
    var size = step + 0.9;
    var low = oHUD.HealthLowPulse;
    while (array_length(status.hearts) < capacity) array_push(status.hearts, {full: 0, shown: 0, flash: 0, gleam: 0});
    for (var i = 0; i < capacity; i++) {
        var heart = status.hearts[i];
        var full = NovaUI_Quarters(health - i);
        var heart_x = x + (i mod 10) * step;
        var heart_y = y + (i div 10) * step;
        if (!status.seen) heart.shown = full;
        else if (full < heart.full) {
            heart.flash = 1;
            if (full == 0) array_push(status.pieces, {x: heart_x, y: heart_y, age: 0});
        } else if (full > heart.full && full == 1) heart.gleam = 1;
        heart.full = full;
        heart.shown = heart.shown < full ? min(full, heart.shown + passed * 0.05) : max(full, heart.shown - passed * 0.05);
        heart.flash = max(0, heart.flash - passed / 16);
        heart.gleam = max(0, heart.gleam - passed / 24);
        var swell = 1 + 0.16 * sin(heart.gleam * pi) + (full > 0 ? 0.09 * low : 0);
        NovaUI_Heart(heart_x - size * (swell - 1) / 2, heart_y - size * (swell - 1) / 2, size * swell, heart.shown, 1, heart.flash * 0.85,
            max(sin(heart.gleam * pi), full > 0 ? low * 0.9 : 0));
    }
    // Both halves of a broken one fall apart
    for (var i = array_length(status.pieces) - 1; i >= 0; i--) {
        var piece = status.pieces[i];
        piece.age += passed / 26;
        if (piece.age >= 1) {
            array_delete(status.pieces, i, 1);
            continue;
        }
        var fall = -5 * piece.age + 22 * sqr(piece.age);
        for (var side = 0; side < 2; side++) {
            shader_set(shd_NovaHeart);
            shader_set_uniform_f(global.NovaUI.heart_edge, size * global.NovaUI.pixels * 10 / 48);
            draw_sprite_part_ext(sNovaHeart, 0, side * 24, 0, 24, 48, piece.x + side * size / 2 + (side * 2 - 1) * (0.5 + 5 * piece.age), piece.y + fall,
                size / 48, size / 48, make_color_rgb(255, 255 * (1 - piece.age), 0), (1 - piece.age) * global.NovaUI.alpha);
            shader_reset();
        }
    }
}
