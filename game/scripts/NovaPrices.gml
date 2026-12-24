// What the things in a shop cost, over the HD-2D picture: a small tag with a rupee before each of them, and how many it is at its side.
// Link hides the tag of the thing that he stands at, and there the prompt says its name and its price. The flat picture has the numbers
// of the game (oItem/Draw_0).

#macro NovaTagHeight 12

// Of oItem: whether the number at it is ours. What lies on the floor keeps that of the game, which flies and turns dark with it
function NovaPrices_Counts() {
    return NovaHD_On() && ((ShowPrice && Price > 1) || (Spawning && SpawnType == ItemSpawnType.Float) || (instance_exists(oLink) && oLink.ItemHolding == id));
}
function NovaPrices_HasNumber() { return (ShowAmount && Amount > 1) || global.ItemData[Class].Type == ItemType.Inv_Chrg; }

// How many it is that comes out of a chest or that Link holds up
function NovaPrices_DrawFound(layout) {
    var scale = NovaStatus_Scale(layout);
    NovaUI_Begin(layout.world_left, layout.world_top, scale);
    with (oItem) {
        if (ShowPrice || !NovaPrices_HasNumber() || !NovaPrices_Counts()) continue;
        var foot = oLink.ItemHolding == id ? oLink.y : y_base;
        var place = NovaHD_Point(x + AmountOffsetX, foot);
        var left = place[0] * layout.world_x / scale + 3;
        var top = (place[1] - foot + y) * layout.world_y / scale - 11;
        NovaUI_Shade(left + 1, top + 5, NovaUI_TextWidth(string(Amount)) - 2, 4, 8, 0.6 * Alpha);
        NovaUI_Text(left, top, string(Amount), 1, c_white, 0, Alpha);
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
    NovaUI_Begin(layout.world_left, layout.world_top, scale);
    global.NovaUI.alpha = shown;
    with (oItem) {
        if (!ShowPrice || Price <= 1 || RoomIndex != global.CurrentRoomIndex) continue;
        if (!variable_instance_exists(id, "NovaTag")) NovaTag = 1;
        if (NovaPrices_HasNumber()) {
            var side = NovaHD_Point(x + AmountOffsetX, y - 3);
            NovaUI_Text(side[0] * wide + 1, side[1] * high - 6, string(Amount), 0.7);
        }
        var place = NovaHD_Point(x, y + 9);
        var price = NovaPrices_Of(id);
        var width = NovaPrices_Width(price, 0.7) + 6;
        var hidden = oLink.y > y && abs(link[0] - place[0]) < 8 + width / wide / 2 && abs(link[1] - 13 - place[1]) < 17;
        NovaTag = clamp(NovaTag + (hidden ? -passed : passed) / 6, 0, 1);
        if (NovaTag <= 0) continue;
        var left = place[0] * wide - width / 2;
        var top = place[1] * high - NovaTagHeight / 2;
        NovaUI_Glass(NovaGlass.Tag, left, top, width, NovaTagHeight, NovaUI_Ease(NovaTag));
        NovaPrices_DrawPrice(left + 3, top + NovaTagHeight / 2, price, 0.7, NovaUI_Ease(NovaTag));
    }
    NovaUI_End();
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

// The word of the prompt for what Link stands at: name, price and its change between bars, or `word` if there is nothing to pay for
function NovaPrices_Before(word) {
    var x = oLink.x;
    var y = oLink.y;
    with (oItem) {
        if (ShopItem && FromAnyStore(From) && collision_rectangle(x - 4, y - 30, x + 4, y - 16, id, false, false) != noone) {
            var price = NovaPrices_Of(id);
            return Item_Name(Class, Index, Amount) + "|" + price.number + "|" + string(price.change);
        }
    }
    if (instance_position(x, oLink.bbox_top + 6, oPopMachine) != noone && !global.Challenges[Challenges.NoFood]) return "Pop|" + string(PopMachineCost) + "|0";
    if (instance_position(x, oLink.bbox_top + 6, oClawMachine) != noone) return "1 Play|" + string(ClawMachineCost) + "|0";
    return word;
}
