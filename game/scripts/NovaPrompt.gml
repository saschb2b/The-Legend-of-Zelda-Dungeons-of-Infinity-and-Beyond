// What the buttons do right now, over the HD-2D picture. The word for what the hero could do with the thing before him stands at that
// thing, everything else in the lower right corner. NovaContext.gml finds the word and lets it come and go. Functions of oRender.

function NovaPrompt_Draw(layout) {
    var scale = NovaStatus_Scale(layout);
    NovaUI_Begin(layout.world_left, layout.world_top, scale);
    var width = layout.world_width / scale;
    var height = layout.world_height / scale;
    global.NovaUI.alpha = oHUD.MainAlpha;
    // A touch screen has a button with that word
    if (!layout.touch) {
        var left = 9 + NovaUI_Hints([{binding: NovaBinding("hud"), label: "Status"}], width - 14, height - 15, 0.8, width - 28, 9, 0.8 * NovaStatus_Shown(Status.corner));
        Status.places[3] = [left, height - 23, width - 14 - left, 16];
    }
    NovaPrompt_DrawAction(layout, width, height, scale);
    NovaUI_End();
}

// Several of them in the lower right corner. Buttons of a touch screen may lie there. `above` then takes the upper one, for the screens
// of the arcade, while neither hearts nor counters are there
function NovaPrompt_DrawRow(layout, prompts, alpha = 1, above = false) {
    var scale = NovaStatus_Scale(layout);
    NovaUI_Begin(layout.world_left, layout.world_top, scale);
    var left = 14;
    var right = layout.world_width / scale - 14;
    var y = layout.world_height / scale - 15;
    if (layout.touch) {
        if (above && layout.covered_bottom > 0) {
            var status = NovaTouch_Place(NovaTouch.Status);
            left = max(left, (status[0] + status[2] - layout.world_left) / scale + 6);
            right = min(right, (NovaTouch_Place(NovaTouch.R)[0] - layout.world_left) / scale - 4);
            y = 22;
        } else {
            right = min(right, (NovaTouch_RightEnd(layout) - layout.world_left) / scale - 4);
            y -= layout.covered_bottom / scale;
        }
    } else {
        if (above) right = min(right, (NovaArcadeFront_RightEnd(layout) - layout.world_left) / scale - 5);
        NovaUI_Shade(right - 136, y - 7, above ? 130 : 170, 40, 20, 0.45 * alpha);
    }
    global.NovaUI.alpha = alpha;
    for (var i = 0; i < array_length(prompts); i++) prompts[i].label = NovaPrompt_Word(prompts[i].label);
    NovaUI_Hints(prompts, right, y, 0.8, right - left);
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
    var prompt = {binding: NovaBinding("action"), label: price == undefined ? NovaPrompt_Word(parts[0]) : ""};
    var size = 0.8;
    var wide = NovaUI_HintWidth(prompt, prompt.label, size) + 9;
    if (price != undefined) wide += NovaUI_TextWidth(parts[0], size) + NovaPrices_Width(price, size) + 9;
    var x = clamp(PromptPlace[0] * layout.world_x / scale - wide / 2, 6, width - wide - 6);
    var y = clamp(PromptPlace[1] * layout.world_y / scale, 14, height - 14) + 3 * (1 - motion.alpha);
    PromptBox = [x, y - 8, wide, 16];
    global.NovaUI.alpha = oHUD.MainAlpha * motion.alpha;
    NovaUI_Glass(NovaGlass.Tag, x, y - 8, wide, 16);
    x += 5.5;
    if (price != undefined) {
        x = NovaUI_Text(x, y - 7.5 * size, parts[0], size, NovaGold, 0, motion.text_alpha) + 5;
        NovaPrices_DrawPrice(x, y, price, size, motion.text_alpha);
        x += NovaPrices_Width(price, size) + 4;
    }
    NovaUI_Hint(x, y, prompt, size, motion.text_alpha);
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
