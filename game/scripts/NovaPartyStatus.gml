// What there is to know about heroes who share one picture, in the corner of each: who he is, his hearts and magic, the thing in his hand, what he
// carries, and his sword, clothes and shield. Where the picture has room beside it that is a card as long as what stands on it, and otherwise it stands in the
// corners of the picture.
// Each has a line in his colour with as many stones in it as his place says, so it is not the colour alone that says who is who. Two stand to the left and to the right, and of three and four
// the last ones below them. Then every card is half as high. On a device of his own each of them is on the left, and his friends on the right, one below the other.
// As soon as each of them has a picture of his own, that has the usual display (NovaStatus.gml). What both show is kept by oRender's `Status`.
// Functions of oRender, in the moment of the hero whose card it is.

#macro NovaPartyHearts 5      // in a row,
#macro NovaPartyHeartsSmall 7 // and on a card that is only half as high
#macro NovaPartyCorner 92     // units that all of it takes in a corner
#macro NovaPartyEdge 4        // between a small card and the upper or the lower edge of the picture

// `corner`: where it stands (NovaPartySight_Corner)
function NovaPartyStatus_Draw(layout, who, there, corner) {
    var status = Status, half = status.halves[0], side = corner.side, row = corner.row, rows = corner.rows;
    status.passed = clamp((current_time - status.time) * 0.06, 0, 6);
    status.time = current_time;
    there *= NovaPartyStatus_AtTable(status, who);
    if (there <= 0 || !instance_exists(oHUD)) {
        status.seen = false;
        return;
    }
    NovaStatus_LookForNew(status);
    var scale = NovaStatus_Scale(layout), beside = NovaSides_Fit(layout) == NovaSidesHeight, width = layout.stage_width / scale;
    NovaUI_Begin(layout.stage_left, layout.stage_top, scale);
    NovaPartyStatus_MakeFigure(status);
    var card = {who: who, x: 0, y: 0, small: rows - 1}, height = layout.stage_height / scale;
    if (beside) {
        var bar = layout.beside / scale, free = NovaSides_Inset(layout, bar);
        card.x = side == 0 ? free - bar : width + bar - free - NovaSidesWidth;
        card.y = rows == 1 ? (height - NovaSidesHeight) / 2 : lerp(NovaPartyEdge, height - NovaPartyEdge - NovaPartyStatus_SmallHigh(status, card), row / (rows - 1));
        half.clear = 0; // nobody stands behind it
        half.waits = 0;
    } else {
        card.x = side == 0 ? NovaStatusLeft : width - NovaStatusLeft - NovaPartyCorner;
        card.y = NovaPartyStatus_CornerTop(status, layout, scale, row, rows);
        status.places = [[card.x - 6, card.y - 12, NovaPartyCorner + 12, 56], [0, 0, 0, 0], [0, 0, 0, 0], [0, 0, 0, 0]];
        // The empty part of a friend's card should not dim the hearts when a tower passes by it.
        if (beyond_party_size() > 2) {
            var high = ceil(global.Inventory.ItemData[ItemClass.HeartPiece].Amount / NovaPartyHearts) * 8.6;
            var hearts_box = NovaStatus_InRoom([[card.x + 43, card.y - 8, 43, high + 9]], layout, scale);
            if (NovaUI_Room(hearts_box[0], NovaPartySight_RiderBoxes(layout, scale)) < 0) half.waits = 40;
        }
        NovaStatus_LookBehind(status, layout, scale);
    }
    var box = beside ? [card.x - NovaSidesMargin, card.y - NovaSidesMargin, NovaSidesWidth + 2 * NovaSidesMargin, (rows == 1 ? NovaSidesHeight : height / rows) + 2 * NovaSidesMargin]
        : [card.x - 44, card.y - 76, NovaPartyCorner + 88, 160];
    NovaStatus_DrawHalf(half, layout, NovaPartyStatus_Shown(status, card), box, there * oHUD.MainAlpha, beside ? NovaPartyStatus_PaintCard : NovaPartyStatus_PaintCorner, card);
    // An online outfit can arrive or disappear while the rest of the card is still cached.
    global.NovaUI.alpha = there * oHUD.MainAlpha * NovaStatus_Shown(half);
    if (beside) NovaPartyStatus_Figure(status, card.x + (card.small > 0 ? 13.5 : NovaSidesWidth / 2), card.y + 34, NovaPartyLight_IsOne(oLink.id) ? 0.32 : 1);
    // A shared picture has one clock, with the first card. On separate devices that card belongs to the local player.
    if (side == 0 && row == 0 && NovaTimer_Here()) {
        var hearts = ceil(global.Inventory.ItemData[ItemClass.HeartPiece].Amount / NovaPartyHearts) * 8.6;
        var counters = NovaStatus_Room(NovaPartyStatus_Counts(status, 0, 3)) + NovaStatus_Room(NovaPartyStatus_Counts(status, 1, 2));
        var things = NovaStatus_Room(max(status.parts[NovaStatusPart.Bar], status.parts[NovaStatusPart.Slot])) * 40;
        var top = beside ? 12 : card.y + max(things, hearts + 4 + 14 * counters);
        NovaTimer_Draw(beside ? width - NovaStatusLeft : card.x + NovaPartyCorner - 6, top, NovaTimer_Elapsed(), layout);
    }
    NovaUI_End();
    status.seen = true;
}

// At the pool table nobody asks for hearts, and the picture is the table's alone
function NovaPartyStatus_AtTable(status, who) {
    static away = [0, 0, 0, 0], goes = 18; // steps
    var plays = NovaPlay_PlaysFor();
    away[@ who] = plays >= 0 ? clamp(plays / goes, away[who], 1) : max(away[who] - status.passed / goes, 0); // before that he may have had a picture of his own
    return 1 - away[who];
}

// Everything that it depends on
function NovaPartyStatus_Shown(status, card) {
    var items = global.Inventory.ItemData, capacity = items[ItemClass.HeartPiece].Amount;
    return array_concat(NovaStatus_Things(status, {gap: 4, raised: false, folded: false, first: card.x, from: card.x}), [card.y, capacity, NovaStatus_Health(capacity), oHUD.HealthLowPulse > 0,
        items[ItemClass.Sword].Index, items[ItemClass.Tunic].Index, items[ItemClass.Shield].Index, card.small]);
}

// Half as high, or a third: he stands beside what he has in his hand, with smaller hearts below. On the smallest there are no counters
function NovaPartyStatus_PaintSmall(status, card) {
    var x = card.x, y = card.y, capacity = global.Inventory.ItemData[ItemClass.HeartPiece].Amount, colour = NovaPartyLook_Colour(card.who), counters = NovaStatus_ReadCounters(status, 0);
    var upper = y + 46 + ceil(capacity / NovaPartyHeartsSmall) * 7.2, has = card.small < 2 ? 1 : 0, lower = upper + 14 * has * NovaStatus_Room(NovaPartyStatus_Counts(status, 0, 3));
    NovaUI_Panel(x, y, NovaSidesWidth, NovaPartyStatus_SmallHigh(status, card));
    NovaUI_Shade(x + 8, y + 14, 10, 14, 15, 0.34, colour);
    NovaPartyStatus_Line(x + 5, y + 39.5, 48, card.who);
    var moves = NovaStatus_Hearts(status, x + 4.2, y + 44, 7.2, capacity, status.passed, NovaPartyHeartsSmall);
    moves = NovaPartyStatus_Things(status, x + 22, y + 3, 32) || moves;
    var lefts = [4, 4, 33, 38.5], rows = [upper, lower, lower, upper], alpha = global.NovaUI.alpha;
    for (var i = 0; i < 4 && has; i++) {
        global.NovaUI.alpha = alpha * NovaStatus_Light(counters[i].part);
        if (counters[i].part > 0) NovaStatus_Counter(counters[i], x + lefts[i], rows[i] + 7);
        moves = moves || counters[i].moves > 0 || counters[i].goes;
    }
    global.NovaUI.alpha = alpha;
    return moves;
}

function NovaPartyStatus_PaintCard(status, card) {
    if (card.small > 0) return NovaPartyStatus_PaintSmall(status, card);
    var x = card.x, y = card.y, parts = status.parts, capacity = global.Inventory.ItemData[ItemClass.HeartPiece].Amount, colour = NovaPartyLook_Colour(card.who);
    // Below the hearts: the bar and the slot, then two rows of counters, as soon as there is something in them
    var counters = NovaStatus_ReadCounters(status, 0), things = y + 48 + ceil(capacity / NovaPartyHearts) * 9.8;
    var upper = things + 46 * NovaStatus_Room(max(parts[NovaStatusPart.Bar], parts[NovaStatusPart.Slot]));
    var lower = upper + 15 * NovaStatus_Room(max(counters[0].part, counters[3].part)), last = lower + 15 * NovaStatus_Room(max(counters[1].part, counters[2].part));
    NovaUI_Panel(x, y, NovaSidesWidth, last + 24.5 - y);
    NovaUI_Shade(x + 22, y + 14, 14, 14, 17, 0.34, colour);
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

// The same without glass, on a soft shade: the bar and the slot, and beside them hearts and rupees. A half of the window is higher than the picture of the game in it, and then that stands
// above and below it, and not on the room
function NovaPartyStatus_CornerTop(status, layout, scale, row, rows) {
    var height = layout.stage_height / scale, above = layout.above / scale, below = layout.below / scale, hearts = ceil(global.Inventory.ItemData[ItemClass.HeartPiece].Amount / NovaPartyHearts) * 8.6;
    if (rows > 2) return 12 + 46 * row;
    if (row == 0) return above >= hearts + 28 ? max(8 - above, min(-38, -24 - hearts)) : 12;
    var things = NovaStatus_Room(max(status.parts[NovaStatusPart.Bar], status.parts[NovaStatusPart.Slot])) * 38;
    var high = max(things, hearts + 3 + 14 * NovaStatus_Room(NovaPartyStatus_Counts(status, 0, 3)) + 14 * NovaStatus_Room(NovaPartyStatus_Counts(status, 1, 2)));
    return below >= high + 8 ? min(height + 8, height + below - 8 - high) : height - 10 - high; // whatever stands there stands at the lower edge
}

// So high such a card is with what stands on it now
function NovaPartyStatus_SmallHigh(status, card) {
    var high = 49 + ceil(global.Inventory.ItemData[ItemClass.HeartPiece].Amount / NovaPartyHeartsSmall) * 7.2;
    return card.small < 2 ? high + 14 * NovaStatus_Room(NovaPartyStatus_Counts(status, 0, 3)) + 14 * NovaStatus_Room(NovaPartyStatus_Counts(status, 1, 2)) : high;
}

// How far one of these two counters is there
function NovaPartyStatus_Counts(status, one, other_one) {
    var parts = status.parts, counters = status.counters;
    return max(min(parts[NovaStatusPart.Rupees + one], counters[one].there), min(parts[NovaStatusPart.Rupees + other_one], counters[other_one].there));
}

function NovaPartyStatus_PaintCorner(status, card) {
    var x = card.x, y = card.y, capacity = global.Inventory.ItemData[ItemClass.HeartPiece].Amount, high = ceil(capacity / NovaPartyHearts) * 8.6;
    NovaUI_Shade(x - 6, y - 42, NovaPartyCorner + 12, 40 + max(high + 16, 34) + (y > 12 ? 30 : 0), 34, 0.4);
    NovaPartyStatus_Line(x + 43, y - 4, 43, card.who);
    var counters = NovaStatus_ReadCounters(status, 0), moves = NovaPartyStatus_Things(status, x, y, 38); // the slot counts bombs like one of them
    moves = NovaStatus_Hearts(status, x + 43, y + 1, 8.6, capacity, status.passed, NovaPartyHearts) || moves;
    var alpha = global.NovaUI.alpha, below = 14 * NovaStatus_Room(max(counters[0].part, counters[3].part)), lefts = [43, 43, 71, 78], rows = [0, below, below, 0];
    for (var i = 0; i < 4 && card.small < 2; i++) {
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

// Put his stones over the hearts when there are several pictures to choose from, or two of the very same room.
function NovaPartyStatus_Whose() { return NovaParty_IsOn() && !beyond_party_apart() && (global.NovaAlwaysSplit || beyond_party_size() > 2) ? beyond_party_now() : -1; }

// A line in his colour with a stone in it, or with as many as his place says
function NovaPartyStatus_Line(x, y, width, who) {
    for (var i = 0; i <= who; i++) NovaUI_Line(x + i * width / (who + 1), y, width / (who + 1), 1, NovaPartyLook_Colour(who));
}

// The stones alone, around x: one, two beside each other, three as a triangle and four as a square, like the points of a die
function NovaPartyStatus_Stones(x, y, who, alpha) {
    static places = [[[0, 0]], [[-0.5, 0], [0.5, 0]], [[0, -0.88], [-0.5, 0], [0.5, 0]], [[-0.5, -1], [0.5, -1], [-0.5, 0], [0.5, 0]]];
    var colour = NovaPartyLook_Colour(who), mine = places[who];
    for (var i = 0; i < array_length(mine); i++) {
        var left = x + mine[i][0] * 7.5, top = y + mine[i][1] * 7.5;
        NovaUI_Shade(left - 1, top - 1, 2, 2, 7, 0.55 * alpha, c_black);
        NovaUI_Arrow(left, top - 1.6, 6.4, 2, alpha, colour);
        NovaUI_Arrow(left, top + 1.6, 6.4, 1, alpha, colour);
    }
}

// The hero himself in what he wears, on a surface of his own: all figures are painted anew for each other dress (NovaFigures.gml)
function NovaPartyStatus_MakeFigure(status) {
    var character = NovaGuest_Character(), tunic = max(global.Inventory.ItemData[ItemClass.Tunic].Index, 0), scale = global.NovaUI.pixels, worn = [character, tunic, scale, global.NovaPartyDress];
    if (surface_exists(status.figure) && array_equals(worn, status.worn)) return;
    NovaFigures_Dress(character, tunic);
    status.figure = NovaUI_BeginSurface(status.figure, ceil(30 * scale), ceil(36 * scale), 15 * scale, 33 * scale, scale);
    NovaFigure_Draw(character, NovaPose.Down, 0, 0, 1);
    NovaUI_EndSurface();
    status.worn = worn;
}

// (x, y) is the ground between his feet. What is painted now may be a surface itself
function NovaPartyStatus_Figure(status, x, y, there) {
    // The usual portrait includes the guest's choice and colours. Only a shared outfit needs the device's own pose.
    var who = beyond_party_now();
    if (beyond_party_apart() && global.NovaGuestLooks[who] < 0) {
        var stand = global.LinkSpr_Stand_Down, pose = NovaOutfit_Pose(who, stand);
        if (pose != stand) {
            var palette = NovaOutfit_Palette(noone), tunic = NovaPartyLook_Column();
            // The standing sprite's origin is three pixels above its feet.
            var px = NovaUI_SnapX(x), py = NovaUI_SnapY(y - 3);
            if (palette == noone || tunic == 0) NovaUI_Sprite(pose, 0, px, py, 1, there);
            else {
                var filter = gpu_get_texfilter();
                gpu_set_texfilter(false);
                PixelRender(false, false, true, palette, tunic, false, []);
                draw_sprite_ext(pose, 0, px, py, 1, 1, 0, c_white, there * global.NovaUI.alpha);
                shader_reset();
                gpu_set_texfilter(filter);
            }
            return;
        }
    }
    if (!surface_exists(status.figure)) return;
    there *= global.NovaUI.alpha;
    var size = 1 / global.NovaUI.pixels, light = 255 * there;
    gpu_set_blendmode_ext(bm_one, bm_inv_src_alpha);
    draw_surface_ext(status.figure, NovaUI_SnapX(x - 15), NovaUI_SnapY(y - 33), size, size, 0, make_color_rgb(light, light, light), there);
    gpu_set_blendmode_ext_sepalpha(bm_src_alpha, bm_inv_src_alpha, bm_one, bm_inv_src_alpha);
}

// ---- Rupees

// Each of them has his own. As soon as one has some all see how many they have, so nobody has to ask whose they are
function NovaPartyStatus_FriendIsRich() {
    var before = beyond_party_now(), rich = false;
    for (var i = 0; i >= 0; i = beyond_party_next(i)) if (i != before) {
        beyond_party_turn(i);
        rich = rich || global.Inventory.ItemData[ItemClass.Rupee].Amount > 0;
    }
    beyond_party_turn(before);
    return rich;
}

// ---- The friends on the maps

// Where each of them is, as NovaMap_Link says it of the hero of this moment, and who
function NovaPartyStatus_FriendsOnMap() {
    var others = NovaParty_Others(), places = [];
    for (var i = 0; i < array_length(others); i++) {
        var friend = others[i], who = NovaParty_PlaceOf(friend);
        array_push(places, friend.House_Inside ? {who: who, x: friend.House_OldX / 8, y: friend.House_OldY / 8} : {who: who, x: friend.x / 8, y: friend.y / 8});
    }
    return places;
}

// On the small one a dot in his colour
function NovaPartyStatus_DotOnMap(x, y, who) {
    NovaUI_Fill(x - 2.1, y - 2.1, 4.2, 4.2, NovaSepia, 1, 2.1);
    NovaUI_Fill(x - 1.4, y - 1.4, 2.8, 2.8, NovaPartyLook_Colour(who), 1, 1.4);
}

// On the large one his head with his stones over it. The middle of the head is 11.5 pixels above y
function NovaPartyStatus_HeadOnMap(x, y, size, who) {
    NovaUI_Sprite(NovaPartyLook_Head(who), 0, x, y, size, 0.8, c_white, 0.9);
    NovaPartyStatus_Stones(x, y - 18.5 * size - 4.5, who, 1);
}
