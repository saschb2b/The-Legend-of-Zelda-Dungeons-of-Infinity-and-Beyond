// What the things in a shop cost, over the HD-2D picture: a rupee and a number before each of them, as large as the words of a prompt, and how many it is at its side.
// Such a tag goes away while the prompt or an offer says the name and the price of its thing. The others move out of Link's way and stay. The flat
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

// Where the picture shows a place on the floor that is so far to the right of a point of the room and so far before it. For the eye behind Link that is its own
// right, and what lies nearer to it
function NovaPrices_Point(x, y, right, before) {
    if (!global.NovaThird) return NovaHD_Point(x + right, y + before);
    var across = dcos(global.NovaThirdTurn), down = dsin(global.NovaThirdTurn);
    return NovaHD_Point(x + right * across - before * down, y + right * down + before * across);
}

// How large the picture shows somebody or something. For the eye behind Link that is the larger the nearer it is
function NovaPrices_Size(thing) { return global.NovaThird ? NovaHD_Follow(thing.x, thing.y)[0] : 1; }

// Whether one of these boxes (NovaPrices_Boxes) is before the thing with its tag there, as that eye sees them: the one with the lower end. The tag would lie at
// the foot of the nearer one, as if that were its price
function NovaPrices_IsBehind(place, boxes) {
    for (var i = 0; i < array_length(boxes); i++) {
        var box = boxes[i], bottom = box[1] + box[3];
        if (bottom > place[1] + NovaTagHeight / 2 + 1 && place[0] > box[0] && place[0] < box[0] + box[2] && place[1] > box[1] && place[1] < bottom) return true;
    }
    return false;
}

// Whether it comes out of a chest that Link has bought and holds over his head
function NovaPrices_IsInHands(thing) {
    var chest = oLink.ItemHolding;
    return oLink.State == LinkState.HoldingItem && instance_exists(chest) && chest.object_index == oItem_Treasure && thing.id != chest.id && abs(thing.x - chest.x) < 4;
}

// How many it is that comes out of a chest or that Link holds up
function NovaPrices_DrawFound(layout) {
    var scale = NovaStatus_Scale(layout);
    NovaUI_BeginWorld(layout.world_left, layout.world_top, scale);
    var letters = NovaHint_LetterSize();
    with (oItem) {
        if (ShowPrice || !NovaPrices_HasNumber() || !NovaPrices_Counts()) continue;
        // For the eye behind Link that chest is over him, too, and what is higher in the picture of the game is so by as much more as it is larger
        var is_held = oLink.ItemHolding == id, foot = is_held || (global.NovaThird && NovaPrices_IsInHands(id)) ? oLink.y : y_base;
        // Out of a chest it comes with its thing, which the view shows later than the game: only when the lid has gone by
        var alpha = is_held ? Alpha : Alpha * clamp((z - 5.5) / 2, 0, 1);
        if (alpha <= 0) continue;
        global.NovaUI.alpha = NovaPrices_Seen(x, foot);
        if (global.NovaUI.alpha <= 0) continue;
        var place = NovaPrices_Point(x, foot, AmountOffsetX, 0);
        var left = place[0] * layout.world_x / scale + 3;
        var middle = (place[1] + (y - foot) * (global.NovaThird ? NovaHD_Follow(x, foot)[0] : 1)) * layout.world_y / scale - 3.5;
        var width = NovaUI_TextWidth(string(Amount), letters);
        NovaUI_BeginSign(id, 0, left, middle - NovaTagHeight / 2, width, NovaTagHeight);
        NovaUI_Breath(left, middle, width, letters, alpha);
        NovaUI_Text(left, middle - 7.5 * letters, string(Amount), letters, NovaCream, 0, alpha);
        NovaUI_EndSign();
    }
    NovaUI_End();
}

// Of oRender
function NovaPrices_Draw(layout, there) {
    if (global.NovaInvitation.quiet) Prices.tags = [];
    NovaPrices_DrawFound(layout);
    var shown = NovaUI_Move(Prices.motion, there, 6);
    var passed = clamp((current_time - Prices.time) * 0.06, 0, 6);
    Prices.time = current_time;
    if (shown <= 0) return;
    var scale = NovaStatus_Scale(layout);
    var wide = layout.world_x / scale;
    var high = layout.world_y / scale;
    var link = NovaHD_Point(oLink.x, oLink.y);
    var size = NovaPrices_Size(oLink.id);
    var wares = global.NovaThird ? NovaPrices_Boxes(1, 1) : [];
    // "Carrot|20|0" is a price. While something is offered there is no prompt, and he stands where he stood
    if (string_pos("|", NovaContext.label) > 0) Prices.named = NovaPrices_At();
    else if (!NovaContextBlocked()) Prices.named = noone;
    var named = Prices.named, tags = [];
    NovaUI_BeginWorld(layout.world_left, layout.world_top, scale);
    var letters = NovaHint_LetterSize();
    with (oItem) {
        if (!ShowPrice || Price <= 1 || RoomIndex != global.CurrentRoomIndex) continue;
        if (!variable_instance_exists(id, "NovaTag")) {
            NovaTag = 1;
            NovaTagAside = [0, 0];
            NovaTagSeen = 1;
        }
        var place = NovaPrices_Point(x, y, 0, 9);
        // Behind Link a wall can stand before a thing, or another one that is for sale, and then it has no tag
        NovaTagSeen = clamp(NovaTagSeen + (NovaHD_Hides(x, y) || NovaPrices_IsBehind(place, wares) ? -passed : passed) / 8, 0, 1);
        global.NovaUI.alpha = shown * NovaTagSeen * NovaPrices_Seen(x, y);
        if (global.NovaUI.alpha <= 0) continue;
        if (NovaPrices_HasNumber()) {
            var side = NovaPrices_Point(x, y, AmountOffsetX, -3);
            var from = side[0] * wide + 1, row = side[1] * high - 0.75 - 7.5 * letters;
            NovaUI_BeginSign(id, 0, from, row, NovaUI_TextWidth(string(Amount), letters), 15 * letters);
            NovaUI_Text(from, row, string(Amount), letters);
            NovaUI_EndSign();
        }
        var price = NovaPrices_Of(id);
        var width = NovaPrices_Width(price, letters) + 6;
        var is_before = global.NovaThird ? link[1] > NovaHD_Point(x, y)[1] : oLink.y > y;
        var aside = is_before ? NovaPrices_Aside(place[0] - link[0], place[1] - link[1] + 13 * size, width / wide, size) : [0, 0];
        for (var i = 0; i < 2; i++) NovaTagAside[i] = lerp(aside[i], NovaTagAside[i], power(0.85, passed));
        NovaTag = clamp(NovaTag + (id == named ? -passed : passed) / 6, 0, 1);
        if (NovaTag <= 0) continue;
        array_push(tags, {item: id, place: place, across: place[0] - link[0], left: (place[0] + NovaTagAside[0]) * wide - width / 2,
            width: width, price: price, alpha: global.NovaUI.alpha});
    }
    if (!global.NovaThird && array_length(tags) > 1) NovaPrices_Space(tags);
    for (var i = 0; i < array_length(tags); i++) with (tags[i].item) {
        var tag = tags[i], left = tag.left, place = tag.place, width = tag.width, price = tag.price;
        global.NovaUI.alpha = tag.alpha;
        var top = (place[1] + NovaTagAside[1]) * high - NovaTagHeight / 2;
        if (global.NovaInvitation.quiet) array_push(other.Prices.tags, [left, top, width, NovaTagHeight]);
        NovaUI_BeginSign(id, 1, left, top, width, NovaTagHeight);
        NovaUI_Breath(left + 3, top + NovaTagHeight / 2, width - 6, letters, NovaUI_Ease(NovaTag));
        NovaPrices_DrawPrice(left + 3, top + NovaTagHeight / 2, price, letters, NovaUI_Ease(NovaTag));
        NovaUI_EndSign();
    }
    NovaUI_End();
}

// From the nearest tag outwards, move the next one along the counter just enough to make room.
function NovaPrices_Space(tags) {
    array_sort(tags, function(a, b) { return abs(a.across) - abs(b.across); });
    for (var i = 1; i < array_length(tags); i++) {
        var tag = tags[i];
        for (var j = 0; j < i; j++) {
            var near = tags[j];
            if (tag.place[1] != near.place[1]) continue;
            if (tag.across < 0) tag.left = min(tag.left, near.left - tag.width);
            else tag.left = max(tag.left, near.left + near.width);
        }
    }
}

// How far a tag moves aside around Link's figure, in pixels of the game. Above his middle it moves along the counter so that
// it cannot go up onto the ware. `across` and `down` lead from the middle of his figure to the tag, and `size` is how large he is
function NovaPrices_Aside(across, down, width, size = 1) {
    var wide = 9 * size + width / 2;
    var high = 17 * size;
    var inside = sqrt(sqr(across / wide) + sqr(down / high));
    if (inside < 1 && down <= 0) return [(across < 0 ? -wide : wide) * sqrt(1 - sqr(down / high)) - across, 0];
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
    var picture = item.sprite_index, foot = NovaHD_Point(item.x, item.y), size = NovaPrices_Size(item);
    var left = min(-9, sprite_get_bbox_left(picture) - sprite_get_xoffset(picture)) * size;
    var right = max(9, sprite_get_bbox_right(picture) + 1 - sprite_get_xoffset(picture)) * size;
    var top = (sprite_get_bbox_top(picture) - sprite_get_yoffset(picture)) * size, bottom = NovaPrices_Point(item.x, item.y, 0, 9)[1] + NovaTagHeight / 2 / down;
    if (!NovaHD_On()) { // oItem draws the number itself, four pixels below the item
        var half = sprite_get_width(sHUD_Numbers) * string_length(string(item.Price_Modified)) / 2;
        left = min(left, -half);
        right = max(right, half);
        bottom = max(bottom, foot[1] + 4 + sprite_get_height(sHUD_Numbers));
    }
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
    if (instance_position(x, oLink.bbox_top + 6, oPopMachine) != noone && !global.Challenges[Challenges.NoFood]) return Say("play.machine.pop") + "|" + string(PopMachineCost) + "|0";
    if (instance_position(x, oLink.bbox_top + 6, oClawMachine) != noone) return Say("play.machine.play") + "|" + string(ClawMachineCost) + "|0";
    var fair = noone;
    with (oLink) fair = NovaFair_Before();
    if (fair != noone) return (fair.object_index == oNovaFairCucco ? Say("play.machine.ride") : Say("play.machine.play")) + "|" + string(NovaFairPrice) + "|0";
    return word;
}
