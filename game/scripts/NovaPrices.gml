// What the things in a shop cost, over the HD-2D picture: a small tag with a rupee before each of them, and how many it is at its side.
// A tag goes away while the prompt or an offer says the name and the price of its thing. The others move out of Link's way and stay. The flat
// picture has the numbers of the game (oItem/Draw_0).

#macro NovaTagHeight 12

// Of oItem: whether the number at it is ours. What lies on the floor keeps that of the game, which flies and turns dark with it
function NovaPrices_Counts() {
    return NovaHD_On() && ((ShowPrice && Price > 1) || (Spawning && SpawnType == ItemSpawnType.Float) || (instance_exists(oLink) && oLink.ItemHolding == id));
}
// A window that is no 4:3 shows more of a large room beside the picture of the game. What lies there says nothing, and on its way over the edge its words fade
function NovaPrices_Seen(x, y) {
    var place = NovaHD_Point(x, y);
    return clamp(1 + min(place[0], 256 - place[0], place[1], 224 - place[1]) / 8, 0, 1);
}
function NovaPrices_HasNumber() { return (ShowAmount && Amount > 1) || global.ItemData[Class].Type == ItemType.Inv_Chrg; }

// How many it is that comes out of a chest or that Link holds up
function NovaPrices_DrawFound(layout) {
    var scale = NovaStatus_Scale(layout);
    NovaUI_Begin(layout.world_left, layout.world_top, scale);
    with (oItem) {
        if (ShowPrice || !NovaPrices_HasNumber() || !NovaPrices_Counts()) continue;
        var foot = oLink.ItemHolding == id ? oLink.y : y_base;
        global.NovaUI.alpha = NovaPrices_Seen(x, foot);
        if (global.NovaUI.alpha <= 0) continue;
        var place = NovaHD_Point(x + AmountOffsetX, foot);
        var left = place[0] * layout.world_x / scale + 3;
        var top = (place[1] - foot + y) * layout.world_y / scale - 11;
        var width = NovaUI_TextWidth(string(Amount));
        NovaUI_BeginSign(id, 0, left, top, width, 14);
        NovaUI_Shade(left + 1, top + 5, width - 2, 4, 8, 0.6 * Alpha);
        NovaUI_Text(left, top, string(Amount), 1, c_white, 0, Alpha);
        NovaUI_EndSign();
    }
    NovaUI_End();
}

// Of oRender
function NovaPrices_Draw(layout, there) {
    NovaPrices_DrawFound(layout);
    var shown = NovaUI_Move(Prices.motion, there, 6);
    var passed = clamp((current_time - Prices.time) * 0.06, 0, 6);
    Prices.time = current_time;
    if (shown <= 0) return;
    var scale = NovaStatus_Scale(layout);
    var wide = layout.world_x / scale;
    var high = layout.world_y / scale;
    var link = NovaHD_Point(oLink.x, oLink.y);
    // "Carrot|20|0" is a price. While something is offered there is no prompt, and he stands where he stood
    if (string_pos("|", NovaContext.label) > 0) Prices.named = NovaPrices_At();
    else if (!NovaContextBlocked()) Prices.named = noone;
    var named = Prices.named;
    NovaUI_Begin(layout.world_left, layout.world_top, scale);
    with (oItem) {
        if (!ShowPrice || Price <= 1 || RoomIndex != global.CurrentRoomIndex) continue;
        if (!variable_instance_exists(id, "NovaTag")) {
            NovaTag = 1;
            NovaTagAside = [0, 0];
        }
        global.NovaUI.alpha = shown * NovaPrices_Seen(x, y);
        if (global.NovaUI.alpha <= 0) continue;
        if (NovaPrices_HasNumber()) {
            var side = NovaHD_Point(x + AmountOffsetX, y - 3);
            var from = side[0] * wide + 1, row = side[1] * high - 6;
            NovaUI_BeginSign(id, 0, from, row, NovaUI_TextWidth(string(Amount), 0.7), 10);
            NovaUI_Text(from, row, string(Amount), 0.7);
            NovaUI_EndSign();
        }
        var place = NovaHD_Point(x, y + 9);
        var price = NovaPrices_Of(id);
        var width = NovaPrices_Width(price, 0.7) + 6;
        var aside = oLink.y > y ? NovaPrices_Aside(place[0] - link[0], place[1] - link[1] + 13, width / wide) : [0, 0];
        for (var i = 0; i < 2; i++) NovaTagAside[i] = lerp(aside[i], NovaTagAside[i], power(0.85, passed));
        NovaTag = clamp(NovaTag + (id == named ? -passed : passed) / 6, 0, 1);
        if (NovaTag <= 0) continue;
        var left = (place[0] + NovaTagAside[0]) * wide - width / 2;
        var top = (place[1] + NovaTagAside[1]) * high - NovaTagHeight / 2;
        NovaUI_BeginSign(id, 1, left, top, width, NovaTagHeight);
        NovaUI_Glass(NovaGlass.Tag, left, top, width, NovaTagHeight, NovaUI_Ease(NovaTag));
        NovaPrices_DrawPrice(left + 3, top + NovaTagHeight / 2, price, 0.7, NovaUI_Ease(NovaTag));
        NovaUI_EndSign();
    }
    NovaUI_End();
}

// How far a tag moves aside so that it does not lie on Link's figure, in pixels of the game. It goes around him as around an egg, to the
// side on which its thing is, and over his head while he passes. `across` and `down` lead from the middle of his figure to the tag
function NovaPrices_Aside(across, down, width) {
    var wide = 9 + width / 2;
    var high = 17;
    var inside = sqrt(sqr(across / wide) + sqr(down / high));
    if (inside < 0.05) return [0, -high];
    return inside < 1 ? [across / inside - across, down / inside - down] : [0, 0];
}

// A price is {number, change}. A curse makes it dearer (1) and a coupon cheaper (-1), as the game has it in red and in green. An arrow
// says it as well. The game goes by the coupon alone and has some dearer ones in green, so the two prices are compared here
function NovaPrices_Of(item) { return {number: string(item.Price_Modified), change: sign(item.Price_Modified - item.Price)}; }
function NovaPrices_Width(price, size) { return NovaUI_TextWidth(price.number, size) + 10 * size + (price.change == 0 ? 0 : 8 * size); }

// From x on, y is the middle
function NovaPrices_DrawPrice(x, y, price, size, alpha = 1) {
    var colour = price.change > 0 ? #FF7A66 : (price.change < 0 ? #86E07E : NovaCream);
    var rupee = 0.9 * size;
    NovaUI_Sprite(sItem_Rupee, 2, x + 4 * rupee, y + 7 * rupee, rupee, alpha);
    x = NovaUI_Text(x + 10 * size, y - 7.5 * size, price.number, size, colour, 0, alpha);
    if (price.change != 0) NovaUI_Arrow(x + 4 * size, y, 6 * size, price.change > 0 ? 2 : 1, alpha, colour);
}

// Where the things for sale lie in the picture, each with its tag: [x, y, width, height]. `across` and `down` are a pixel of the game there
function NovaPrices_Boxes(across, down) {
    var boxes = [];
    with (oItem) if (ShowPrice && Price > 1 && RoomIndex == global.CurrentRoomIndex) array_push(boxes, NovaPrices_Box(id, across, down));
    return boxes;
}
function NovaPrices_Box(item, across, down) {
    var picture = item.sprite_index, foot = NovaHD_Point(item.x, item.y);
    var left = min(-9, sprite_get_bbox_left(picture) - sprite_get_xoffset(picture)), right = max(9, sprite_get_bbox_right(picture) + 1 - sprite_get_xoffset(picture));
    var top = sprite_get_bbox_top(picture) - sprite_get_yoffset(picture), bottom = NovaHD_Point(item.x, item.y + 9)[1] + NovaTagHeight / 2 / down;
    return [(foot[0] + left) * across, (foot[1] + top) * down, (right - left) * across, (bottom - foot[1] - top) * down];
}

// The thing in a shop that Link stands at, or noone
function NovaPrices_At() {
    var x = oLink.x;
    var y = oLink.y;
    with (oItem) {
        if (ShopItem && FromAnyStore(From) && collision_rectangle(x - 4, y - 30, x + 4, y - 16, id, false, false) != noone) return id;
    }
    return noone;
}

// The word of the prompt for what Link stands at: name, price and its change between bars, or `word` if there is nothing to pay for
function NovaPrices_Before(word) {
    var item = NovaPrices_At();
    if (item != noone) {
        var price = NovaPrices_Of(item);
        return Item_Name(item.Class, item.Index, item.Amount) + "|" + price.number + "|" + string(price.change);
    }
    var x = oLink.x;
    if (instance_position(x, oLink.bbox_top + 6, oPopMachine) != noone && !global.Challenges[Challenges.NoFood]) return "Pop|" + string(PopMachineCost) + "|0";
    if (instance_position(x, oLink.bbox_top + 6, oClawMachine) != noone) return "Play|" + string(ClawMachineCost) + "|0";
    return word;
}
