// What there is to know about two heroes who share one picture, on the side of each: who he is, his hearts and magic, the thing in his hand, what he
// carries, and his sword, clothes and shield. Where the picture has room beside it that is a card as long as what stands on it, and otherwise it stands in the
// upper corners.
// The first one is on the left with one stone in his colour, the second one on the right with two. So it is not the colour alone that says who is who. On a device
// of his own each of them is on the left, and his friend on the right (`side`).
// As soon as each of them has a picture of his own, that has the usual display (NovaStatus.gml). What both show is kept by oRender's `Status`.
// Functions of oRender, in the moment of the hero whose card it is.

#macro NovaPartyHearts 5      // in a row
#macro NovaPartyCorner 92     // units that all of it takes in a corner

function NovaPartyStatus_Draw(layout, who, there, side = who) {
    var status = Status, half = status.halves[0];
    status.passed = clamp((current_time - status.time) * 0.06, 0, 6);
    status.time = current_time;
    if (there <= 0 || !instance_exists(oHUD)) {
        status.seen = false;
        return;
    }
    NovaStatus_LookForNew(status);
    var scale = NovaStatus_Scale(layout), beside = NovaSides_Fit(layout) == NovaSidesHeight, width = layout.stage_width / scale;
    NovaUI_Begin(layout.stage_left, layout.stage_top, scale);
    NovaPartyStatus_MakeFigure(status);
    var card = {who: who, x: 0, y: 0};
    if (beside) {
        var bar = layout.beside / scale, free = max(bar - NovaSidesWidth - 12, (bar - NovaSidesWidth) / 2);
        card.x = side == 0 ? free - bar : width + bar - free - NovaSidesWidth;
        card.y = (layout.stage_height / scale - NovaSidesHeight) / 2;
        half.clear = 0; // nobody stands behind it
        half.waits = 0;
    } else {
        card.x = side == 0 ? NovaStatusLeft : width - NovaStatusLeft - NovaPartyCorner;
        card.y = 12;
        status.places = [[card.x - 6, 0, NovaPartyCorner + 12, 56], [0, 0, 0, 0], [0, 0, 0, 0], [0, 0, 0, 0]];
        NovaStatus_LookBehind(status, layout, scale);
    }
    var box = beside ? [card.x - NovaSidesMargin, card.y - NovaSidesMargin, NovaSidesWidth + 2 * NovaSidesMargin, NovaSidesHeight + 2 * NovaSidesMargin]
        : [card.x - 44, -64, NovaPartyCorner + 88, 160];
    NovaStatus_DrawHalf(half, layout, NovaPartyStatus_Shown(status, card), box, there * oHUD.MainAlpha, beside ? NovaPartyStatus_PaintCard : NovaPartyStatus_PaintCorner, card);
    NovaUI_End();
    status.seen = true;
}

// Everything that it depends on
function NovaPartyStatus_Shown(status, card) {
    var items = global.Inventory.ItemData, capacity = items[ItemClass.HeartPiece].Amount;
    return array_concat(NovaStatus_Things(status, {gap: 4, raised: false, folded: false, first: card.x, from: card.x}), [card.y, capacity, NovaStatus_Health(capacity), oHUD.HealthLowPulse > 0,
        items[ItemClass.Sword].Index, items[ItemClass.Tunic].Index, items[ItemClass.Shield].Index, global.LinkCharacterIndex, global.NovaPartyDress, oLink.NovaDoes]);
}

function NovaPartyStatus_PaintCard(status, card) {
    var x = card.x, y = card.y, parts = status.parts, capacity = global.Inventory.ItemData[ItemClass.HeartPiece].Amount, colour = NovaPartyLook_Colour(card.who);
    // Below the hearts: the bar and the slot, then two rows of counters, as soon as there is something in them
    var counters = NovaStatus_ReadCounters(status, 0), things = y + 48 + ceil(capacity / NovaPartyHearts) * 9.8;
    var upper = things + 46 * NovaStatus_Room(max(parts[NovaStatusPart.Bar], parts[NovaStatusPart.Slot]));
    var lower = upper + 15 * NovaStatus_Room(max(counters[0].part, counters[3].part)), last = lower + 15 * NovaStatus_Room(max(counters[1].part, counters[2].part));
    NovaUI_Panel(x, y, NovaSidesWidth, last + 24.5 - y);
    NovaUI_Shade(x + 22, y + 14, 14, 14, 17, 0.34, colour);
    NovaPartyStatus_Figure(status, x + NovaSidesWidth / 2, y + 34, NovaPartyLight_IsOne(oLink.id) ? 0.32 : 1);
    NovaPartyStatus_Line(x + 5, y + 39.5, 48, card.who);
    var moves = NovaStatus_Hearts(status, x + 4.8, y + 45, 9.8, capacity, status.passed, NovaPartyHearts);
    moves = NovaPartyStatus_Things(status, x + 9, things + 2, 38) || moves;
    var lefts = [4, 4, 33, 38.5], rows = [upper, lower, lower, upper], alpha = global.NovaUI.alpha;
    for (var i = 0; i < 4; i++) {
        global.NovaUI.alpha = alpha * NovaStatus_Light(counters[i].part);
        if (counters[i].part > 0) NovaStatus_Counter(counters[i], x + lefts[i], rows[i] + 8);
        moves = moves || counters[i].moves > 0 || counters[i].goes;
    }
    global.NovaUI.alpha = alpha;
    NovaUI_Line(x + 5, last, 48, 0.55, NovaGold);
    NovaPartyStatus_Worn(x + 3, last + 3.5);
    return moves;
}

// The same without glass, on a soft shade: the bar and the slot, and beside them hearts and rupees
function NovaPartyStatus_PaintCorner(status, card) {
    var x = card.x, y = card.y, capacity = global.Inventory.ItemData[ItemClass.HeartPiece].Amount, high = ceil(capacity / NovaPartyHearts) * 8.6;
    NovaUI_Shade(x - 6, -30, NovaPartyCorner + 12, 40 + max(high + 16, 34), 34, 0.4);
    NovaPartyStatus_Line(x + 43, y - 4, 43, card.who);
    var counters = NovaStatus_ReadCounters(status, 0), moves = NovaPartyStatus_Things(status, x, y, 38); // the slot counts bombs like one of them
    moves = NovaStatus_Hearts(status, x + 43, y + 1, 8.6, capacity, status.passed, NovaPartyHearts) || moves;
    var alpha = global.NovaUI.alpha, lefts = [43, 43, 71, 78], rows = [0, 14, 14, 0];
    for (var i = 0; i < 4; i++) {
        global.NovaUI.alpha = alpha * NovaStatus_Light(counters[i].part);
        if (counters[i].part > 0) NovaStatus_Counter(counters[i], x + lefts[i], y + high + 10 + rows[i]);
        moves = moves || counters[i].moves > 0 || counters[i].goes;
    }
    global.NovaUI.alpha = alpha;
    return moves;
}

// The bar and the slot beside it, which moves to the middle as long as there is no bar
function NovaPartyStatus_Things(status, x, y, high) {
    var parts = status.parts, alpha = global.NovaUI.alpha, room = NovaStatus_Room(parts[NovaStatusPart.Bar]);
    global.NovaUI.alpha = alpha * NovaStatus_Light(parts[NovaStatusPart.Bar]);
    var moves = parts[NovaStatusPart.Bar] > 0 && NovaStatus_Magic(status, x, y, high);
    global.NovaUI.alpha = alpha * NovaStatus_Light(parts[NovaStatusPart.Slot]);
    moves = (parts[NovaStatusPart.Slot] > 0 && NovaStatus_Item(status, x + lerp(6.5, 13, room), y, false)) || moves;
    global.NovaUI.alpha = alpha;
    return moves;
}

// Sword, clothes and shield, as the panels show them
function NovaPartyStatus_Worn(x, y) {
    var items = global.Inventory.ItemData;
    var worn = [[sHUD_Sword, items[ItemClass.Sword].Index + 1], [sHUD_Tunic, max(items[ItemClass.Tunic].Index, 0)], [sHUD_Shield, items[ItemClass.Shield].Index + 1]];
    for (var i = 0; i < 3; i++) {
        var sprite = worn[i][0], owned = i == 1 || worn[i][1] > 0;
        NovaUI_Glass(NovaGlass.Slot, x + i * 17.5, y, 17, 17, owned ? 1 : 0.55);
        NovaUI_Sprite(sprite, worn[i][1], x + i * 17.5 + (17 - sprite_get_width(sprite)) / 2 + sprite_get_xoffset(sprite), y + (17 - sprite_get_height(sprite)) / 2 + sprite_get_yoffset(sprite),
            1, owned ? 1 : 0.38, c_white, owned ? 0.5 : 0, owned ? 1 : 0);
    }
}

// ---- Who it is

// A line in his colour with a stone in it, or with two
function NovaPartyStatus_Line(x, y, width, who) {
    for (var i = 0; i <= who; i++) NovaUI_Line(x + i * width / (who + 1), y, width / (who + 1), 1, NovaPartyLook_Colour(who));
}

// The stones alone, around x
function NovaPartyStatus_Stones(x, y, who, alpha) {
    var colour = NovaPartyLook_Colour(who);
    for (var i = 0; i <= who; i++) {
        var left = x + (i - who / 2) * 7.5;
        NovaUI_Shade(left - 1, y - 1, 2, 2, 7, 0.55 * alpha, c_black);
        NovaUI_Arrow(left, y - 1.6, 6.4, 2, alpha, colour);
        NovaUI_Arrow(left, y + 1.6, 6.4, 1, alpha, colour);
    }
}

// The hero himself in what he wears, on a surface of his own: all figures are painted anew for each other dress (NovaFigures.gml)
function NovaPartyStatus_MakeFigure(status) {
    var character = global.LinkCharacterIndex, tunic = max(global.Inventory.ItemData[ItemClass.Tunic].Index, 0), scale = global.NovaUI.pixels, worn = [character, tunic, scale, global.NovaPartyDress];
    if (surface_exists(status.figure) && array_equals(worn, status.worn)) return;
    NovaFigures_Dress(character, tunic);
    status.figure = NovaUI_BeginSurface(status.figure, ceil(30 * scale), ceil(36 * scale), 15 * scale, 33 * scale, scale);
    NovaFigure_Draw(character, NovaPose.Down, 0, 0, 1);
    NovaUI_EndSurface();
    status.worn = worn;
}

// (x, y) is the ground between his feet. What is painted now may be a surface itself
function NovaPartyStatus_Figure(status, x, y, there) {
    if (!surface_exists(status.figure)) return;
    there *= global.NovaUI.alpha;
    var size = 1 / global.NovaUI.pixels, light = 255 * there;
    gpu_set_blendmode_ext(bm_one, bm_inv_src_alpha);
    draw_surface_ext(status.figure, NovaUI_SnapX(x - 15), NovaUI_SnapY(y - 33), size, size, 0, make_color_rgb(light, light, light), there);
    gpu_set_blendmode_ext_sepalpha(bm_src_alpha, bm_inv_src_alpha, bm_one, bm_inv_src_alpha);
}

// ---- Rupees

// Each of them has his own. As soon as one has some both see how many they have, so nobody has to ask whose they are
function NovaPartyStatus_FriendIsRich() {
    if (!NovaParty_IsOn()) return false;
    var before = beyond_party_turn(1 - beyond_party_now()), rupees = global.Inventory.ItemData[ItemClass.Rupee].Amount;
    beyond_party_turn(before);
    return rupees > 0;
}

// ---- The friend on the maps

// Where he is, as NovaMap_Link says it of the hero of this moment
function NovaPartyStatus_FriendOnMap() {
    var friend = NovaParty_Other();
    return friend.House_Inside ? {x: friend.House_OldX / 8, y: friend.House_OldY / 8} : {x: friend.x / 8, y: friend.y / 8};
}

// On the small one a dot in his colour
function NovaPartyStatus_DotOnMap(x, y) {
    NovaUI_Fill(x - 2.1, y - 2.1, 4.2, 4.2, NovaSepia, 1, 2.1);
    NovaUI_Fill(x - 1.4, y - 1.4, 2.8, 2.8, NovaPartyLook_Colour(1 - beyond_party_now()), 1, 1.4);
}

// On the large one his head with his stones over it
function NovaPartyStatus_HeadOnMap(x, y, size) {
    NovaUI_Sprite(NovaPartyLook_Head(1 - beyond_party_now()), 0, x, y, size, 0.8, c_white, 0.9);
    NovaPartyStatus_Stones(x, y - 11 * size, 1 - beyond_party_now(), 1);
}
