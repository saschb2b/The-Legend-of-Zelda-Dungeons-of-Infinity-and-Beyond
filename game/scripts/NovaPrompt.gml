// What the buttons do right now, over the HD-2D picture. The word for what the hero could do with the thing before him stands at that
// thing, everything else in the lower right corner. NovaContext.gml finds the word and lets it come and go. Functions of oRender.

function NovaPrompt_Draw(layout) {
    var scale = NovaStatus_Scale(layout);
    NovaUI_Begin(layout.world_left, layout.world_top, scale);
    var width = layout.world_width / scale;
    var height = layout.world_height / scale;
    Status.places[3] = [0, 0, 0, 0];
    // A touch screen has a button with that word
    if (!layout.touch && Known.corner > 0) {
        global.NovaUI.alpha = oHUD.MainAlpha * NovaUI_Ease(Known.corner);
        var corner = NovaHint_Corner(width, height);
        var hint = {binding: NovaBinding("hud"), label: "Status", pressed: NovaKnown_StatusIsPressed()};
        var wide = NovaHint_DrawStrip([hint], corner[0], corner[1], width, NovaStatus_Shown(Status.corner));
        var high = NovaHintHeight * NovaHint_Pixels() / scale;
        Status.places[3] = [corner[0] - wide, corner[1] - high / 2, wide, high];
    }
    NovaPrompt_DrawAction(layout, width, height, scale);
    NovaUI_End();
}

// Where a strip ends in the lower right corner, beside the buttons of a touch screen that lie there
function NovaPrompt_Corner(layout, scale) {
    var corner = NovaHint_Corner(layout.world_width / scale, layout.world_height / scale);
    if (!layout.touch) return corner;
    return [min(corner[0], (NovaTouch_RightEnd(layout) - layout.world_left) / scale - 4), corner[1] - layout.covered_bottom / scale];
}

// Several of them there. `above`: at the screens of the arcade, which reach further down. On a phone that takes the upper edge, where neither
// hearts nor counters are then
function NovaPrompt_DrawRow(layout, prompts, alpha = 1, above = false) {
    var scale = NovaStatus_Scale(layout);
    NovaUI_Begin(layout.world_left, layout.world_top, scale);
    var corner = NovaPrompt_Corner(layout, scale);
    var left = 14, right = corner[0], y = corner[1];
    var front = (NovaArcadeFront_RightEnd(layout) - layout.world_left) / scale - 5;
    if (above && layout.covered_bottom > 0) {
        right = min(front, (NovaTouch_Place(NovaTouch.R)[0] - layout.world_left) / scale - 4);
        y = 22;
    } else if (above) {
        right = min(right, front);
        if (!layout.touch) y = (layout.world_height - (NovaHintHeight / 2 + 2.5) * NovaHint_Pixels()) / scale; // below the lights on the panel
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
    // "Carrot|20" has a price
    var parts = string_split(motion.shown_label, "|");
    var price = array_length(parts) > 1 ? {number: parts[1], change: real(parts[2])} : undefined;
    var hint = {binding: NovaBinding("action"), label: price == undefined ? NovaPrompt_Word(parts[0]) : parts[0], price: price};
    var size = NovaHint_StripSize([hint]), wide = size[0], high = size[1];
    var x = clamp(PromptPlace[0] * layout.world_x / scale - wide / 2, 6, width - wide - 6);
    var y = clamp(PromptPlace[1] * layout.world_y / scale, 14, height - 14) + 3 * (1 - motion.alpha);
    PromptBox = [x, y - high / 2, wide, high];
    global.NovaUI.alpha = oHUD.MainAlpha * motion.alpha * NovaUI_Ease(Known.word);
    NovaHint_DrawStrip([hint], x + wide, y, width, motion.text_alpha);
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
    // The hearts of a phone reach further down
    var hearts = Status.places[2];
    var by_hearts = (place[0] + 45) * layout.world_x > hearts[0] * scale && (place[1] - above - 8) * layout.world_y < hearts[3] * scale;
    if (place[1] - above < 38 || by_hearts || named || keeper || PromptBelow) {
        place = NovaHD_Point(oLink.x, oLink.y);
        above = -9;
    }
    return [place[0], place[1] - above];
}
