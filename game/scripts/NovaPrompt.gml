// What the buttons do right now, over the HD-2D picture. The word for what the hero could do with the thing before him stands at that
// thing, everything else at the lower right, below the picture if a window has room there. NovaContext.gml finds the word and lets it come and go.
// Functions of oRender.

#macro NovaPromptApart 5  // below the picture: from it or from the panels there, and from the edge of the window

function NovaPrompt_Draw(layout) {
    var scale = NovaStatus_Scale(layout);
    Status.places[3] = [0, 0, 0, 0];
    // A touch screen has a button with that word, and nobody asks for the panels while they lie below the picture
    if (!layout.touch && Known.corner > 0 && !Sides.lies_low) {
        NovaUI_Begin(layout.stage_left, layout.stage_top, scale);
        NovaPrompt_DrawStatus(layout, scale);
        NovaUI_End();
    }
    NovaUI_Begin(layout.world_left, layout.world_top, scale);
    NovaPrompt_DrawAction(layout, layout.world_width / scale, layout.world_height / scale, scale);
    NovaUI_End();
}

function NovaPrompt_DrawStatus(layout, scale) {
    var hint = {binding: NovaBinding("hud"), label: "Status", pressed: NovaKnown_StatusIsPressed()}, width = layout.stage_width / scale;
    var corner = NovaPrompt_Corner(layout, scale), size = NovaHint_StripSize([hint]), top = corner[1] - size[1] / 2;
    var places = [[corner[0] - size[0], top, size[0], size[1]], [width - corner[0], top, size[0], size[1]]];
    var there = NovaPrompt_FindSide(NovaStatus_InRoom(places, layout, scale), layout.world_x / scale, layout.world_y / scale);
    if (there <= 0) return;
    var place = places[Known.side];
    global.NovaUI.alpha = oHUD.MainAlpha * NovaUI_Ease(Known.corner) * there;
    NovaHint_DrawStrip([hint], place[0] + place[2], corner[1], width, NovaStatus_Shown(Status.corner));
    Status.places[3] = place;
}

// The first of two places, the other one if there is a way out behind that, or none. It stays on its side of the room as long as it can. Answers how
// much of it is there, and Known.side which one it is. `across` and `down` are a pixel of the game
function NovaPrompt_FindSide(places, across, down) {
    var known = Known, is_new = known.in_room != global.CurrentRoomIndex;
    if (is_new || --known.look_behind <= 0) {
        known.look_behind = 10;
        var ways = NovaWays_Here(across, down);
        for (var i = 0; i < 2; i++) known.free[i] = !NovaWays_LieBehind(ways, places[i]);
    }
    if (is_new) {
        known.in_room = global.CurrentRoomIndex;
        known.side = 0;
        known.side_motion.part = known.free[0];
    }
    var there = NovaUI_Move(known.side_motion, known.free[known.side], 8);
    if (there <= 0 && known.free[1 - known.side]) known.side = 1 - known.side;
    return there;
}

// Where a strip ends at the lower right: below the picture, or in its corner where that has no room. There it stands beside the buttons of a touch screen
function NovaPrompt_Corner(layout, scale) {
    var corner = NovaHint_Corner(layout.stage_width / scale, layout.stage_height / scale), high = NovaHintHeight * NovaHint_Pixels() / scale;
    if (layout.touch) return [min(corner[0], (NovaTouch_RightEnd(layout) - layout.stage_left) / scale - 4), corner[1] - layout.covered_bottom / scale];
    var free = oRender.Sides.lies_low ? (layout.low.y - layout.stage_top) / scale + NovaSidesLow * layout.low.fits : layout.stage_height / scale;
    var room = (layout.stage_height + layout.below) / scale - free;
    return room < high + 2 * NovaPromptApart ? corner : [corner[0], free + NovaPromptApart + high / 2];
}

// Several of them there. `above`: at the screens of the arcade, which reach further down. On a phone that takes the upper edge, where neither
// hearts nor counters are then
function NovaPrompt_DrawRow(layout, prompts, alpha = 1, above = false) {
    var scale = NovaStatus_Scale(layout);
    NovaUI_Begin(layout.stage_left, layout.stage_top, scale);
    var corner = NovaPrompt_Corner(layout, scale);
    var left = 14, right = corner[0], y = corner[1];
    var front = (NovaArcadeFront_RightEnd(layout) - layout.stage_left) / scale - 5;
    if (above && layout.covered_bottom > 0) {
        var shoulder = NovaTouch_Place(NovaTouch.R);
        right = shoulder == undefined ? front : min(front, (shoulder[0] - layout.stage_left) / scale - 4);
        y = 22;
    } else if (above) {
        right = min(right, front);
        if (!layout.touch) y = (layout.stage_height - (NovaHintHeight / 2 + 2.5) * NovaHint_Pixels()) / scale; // below the lights on the panel
    }
    global.NovaUI.alpha = alpha;
    for (var i = 0; i < array_length(prompts); i++) prompts[i].label = NovaPrompt_Word(prompts[i].label);
    NovaHint_DrawStrip(prompts, right, y, right - left);
    NovaUI_End();
}

// TALK → Talk
function NovaPrompt_Word(label) { return string_char_at(label, 1) + string_lower(string_delete(label, 1, 1)); }

function NovaPrompt_DrawAction(layout, width, height, scale) {
    var motion = NovaContext;
    PromptBox = undefined;
    if (motion.alpha <= 0 || NovaContextBlocked()) {
        PromptPlace = undefined;
        PromptBelow = false;
        return;
    }
    // Words of somebody who speaks stand where this one would. It stays below then until he leaves
    if (Passing.person != noone) PromptBelow = true;
    if (Known.word <= 0) {
        PromptPlace = undefined;
        return;
    }
    // In pixels of the game: the middle of the word
    if (motion.label != "" && NovaContextAction() != "") {
        var there = NovaPrompt_Place(motion.label, layout, scale);
        if (PromptPlace == undefined) PromptPlace = there;
        else {
            PromptPlace[0] = lerp(PromptPlace[0], there[0], 0.35);
            PromptPlace[1] = lerp(PromptPlace[1], there[1], 0.35);
        }
    }
    if (PromptPlace == undefined) return;
    var hint = NovaPrompt_Hint(motion.shown_label);
    var size = NovaHint_StripSize([hint]), wide = size[0], high = size[1];
    var x = clamp(PromptPlace[0] * layout.world_x / scale - wide / 2, 6, width - wide - 6);
    var y = clamp(PromptPlace[1] * layout.world_y / scale, 14, height - 14) + 3 * (1 - motion.alpha);
    PromptBox = [x, y - high / 2, wide, high];
    NovaTouch_Sign(hint.binding, layout.world_left + x * scale, layout.world_top + (y - high / 2) * scale, wide * scale, high * scale);
    global.NovaUI.alpha = oHUD.MainAlpha * motion.alpha * NovaUI_Ease(Known.word);
    NovaUI_BeginSign(id, 0, x, y - high / 2, wide, high);
    NovaHint_DrawStrip([hint], x + wide, y, width, motion.text_alpha);
    NovaUI_EndSign();
}

// "Carrot|20|0" has a price
function NovaPrompt_Hint(label) {
    var parts = string_split(label, "|");
    var price = array_length(parts) > 1 ? {number: parts[1], change: real(parts[2])} : undefined;
    return {binding: NovaBinding("action"), label: price == undefined ? NovaPrompt_Word(parts[0]) : parts[0], price: price};
}

// Above the thing before him, or below it when he looks down, so that neither of them is hidden
function NovaPrompt_Place(label, layout, scale) {
    var x = oLink.x;
    var y = oLink.y;
    var above = 34;
    switch (oLink.Facing) {
        case UP: y -= 16; break;
        case DOWN: y += 16; above = -9; break;
        case LEFT: x -= 15; break;
        case RIGHT: x += 15; break;
    }
    if (label == "THROW" || label == "USE" || instance_exists(oInventoryFull)) {
        x = oLink.x;
        y = oLink.y;
        above = -9;
    }
    var place = NovaHD_Point(x, y);
    // Nor hearts and counters, nor the name of the place while that stands there
    var named = oHUD.ShowLevelName && oHUD.ShowLevelName_Alpha > -0.9 && PlaceAbove && abs(place[1] - above - 67) < 24;
    // And somebody sits behind the things in some shops, or behind the bars of a cell
    var keeper = false;
    var sitting = [oShopKeeper, oPrisoner];
    for (var i = 0; i < array_length(sitting); i++) {
        with (sitting[i]) keeper = keeper || (abs(x - oLink.x) < 44 && oLink.y - y > 0 && oLink.y - y < 70);
    }
    // The hearts of a phone reach further down, and those above the picture not at all
    var hearts = NovaStatus_InRoom(Status.places, layout, scale)[2];
    var by_hearts = (place[0] + 45) * layout.world_x > hearts[0] * scale && (place[1] - above - 8) * layout.world_y < (hearts[1] + hearts[3]) * scale;
    var highest = (layout.stage_top - layout.world_top + (layout.raised ? 10 : 38) * layout.stage_height / 224) / layout.world_y;
    if (place[1] - above < highest || by_hearts || named || keeper || PromptBelow) {
        place = NovaHD_Point(oLink.x, oLink.y);
        above = -9;
    }
    return NovaPrompt_BesideWares([place[0], place[1] - above], label, layout, scale);
}

// Where things for sale would lie behind it, it stands close above the one before him, or else close below it at his side
function NovaPrompt_BesideWares(place, label, layout, scale) {
    var item = NovaPrices_At();
    if (item == noone) return place;
    var across = layout.world_x / scale, down = layout.world_y / scale;
    var size = NovaHint_StripSize([NovaPrompt_Hint(label)]), wide = size[0], high = size[1];
    var taken = NovaPrices_Boxes(across, down);
    if (NovaUI_Room([place[0] * across - wide / 2, place[1] * down - high / 2, wide, high], taken) >= 0) return place;
    var ware = NovaPrices_Box(item, across, down), hero = undefined, status = NovaStatus_InRoom(Status.places, layout, scale);
    with (oLink) hero = NovaStatus_Body(across, down);
    array_push(taken, hero, status[0], status[1], status[2]);
    var above = ware[1] - high - 1, middle = ware[0] + ware[2] / 2 - wide / 2;
    var free = NovaPrompt_FindRoom(middle, wide / 2, [above, above - 3, above - 6, above - 9], size, taken, 256 * across)
        ?? NovaPrompt_FindRoom(middle, wide, [ware[1] + ware[3] + 0.5], size, taken, 256 * across);
    return free == undefined ? place : [(free[0] + wide / 2) / across, (free[1] + high / 2) / down];
}

// Where a sign has room on one of these rows, as near to x as it can and not further away than `most`. Or undefined
function NovaPrompt_FindRoom(x, most, rows, size, taken, width) {
    for (var aside = 0; aside < most; aside += 4) for (var row = 0; row < array_length(rows); row++) for (var side = -1; side <= 1; side += 2) {
        var left = x + side * aside;
        if (left >= 6 && left + size[0] <= width - 6 && NovaUI_Room([left, rows[row], size[0], size[1]], taken) >= -1) return [left, rows[row]];
    }
    return undefined;
}
