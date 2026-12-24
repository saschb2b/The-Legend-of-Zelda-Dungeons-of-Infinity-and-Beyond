// What the buttons do right now, over the HD-2D picture. The word for what the hero could do with the thing before him stands at that
// thing, everything else in the lower right corner. NovaContext.gml finds the word and lets it come and go. Functions of oRender.

function NovaPrompt_Draw(layout) {
    var scale = NovaStatus_Scale(layout);
    NovaUI_Begin(layout.world_left, layout.world_top, scale);
    var width = layout.world_width / scale;
    var height = layout.world_height / scale;
    global.NovaUI.alpha = oHUD.MainAlpha;
    NovaUI_Hints([{binding: NovaBinding("hud"), label: "Status"}], width - 14, height - 15, 0.8, width - 28, 9, 0.8);
    NovaPrompt_DrawAction(layout, width, height, scale);
    NovaUI_End();
}

// Several of them in the corner, for the arcade
function NovaPrompt_DrawRow(layout, prompts, alpha = 1) {
    var scale = NovaStatus_Scale(layout);
    NovaUI_Begin(layout.world_left, layout.world_top, scale);
    var width = layout.world_width / scale;
    var height = layout.world_height / scale;
    global.NovaUI.alpha = alpha;
    NovaUI_Shade(width - 150, height - 22, 170, 40, 20, 0.45);
    for (var i = 0; i < array_length(prompts); i++) prompts[i].label = NovaPrompt_Word(prompts[i].label);
    NovaUI_Hints(prompts, width - 14, height - 15, 0.8, width - 28);
    NovaUI_End();
}

// TALK → Talk
function NovaPrompt_Word(label) { return string_char_at(label, 1) + string_lower(string_delete(label, 1, 1)); }

function NovaPrompt_DrawAction(layout, width, height, scale) {
    var motion = NovaContext;
    if (motion.alpha <= 0 || NovaContextBlocked()) {
        PromptPlace = undefined;
        return;
    }
    // In pixels of the game: the middle of the word
    if (motion.label != "" && NovaContextAction() != "") {
        var there = NovaPrompt_Place(motion.label);
        if (PromptPlace == undefined) PromptPlace = there;
        else {
            PromptPlace[0] = lerp(PromptPlace[0], there[0], 0.35);
            PromptPlace[1] = lerp(PromptPlace[1], there[1], 0.35);
        }
    }
    if (PromptPlace == undefined) return;
    // "Carrot|20" has a price
    var parts = string_split(motion.shown_label, "|");
    var price = array_length(parts) > 1 ? {number: parts[1], colour: real(parts[2])} : undefined;
    var prompt = {binding: NovaBinding("action"), label: price == undefined ? NovaPrompt_Word(parts[0]) : ""};
    var size = 0.8;
    var wide = NovaUI_HintWidth(prompt, prompt.label, size) + 9;
    if (price != undefined) wide += NovaUI_TextWidth(parts[0], size) + NovaPrices_Width(price, size) + 9;
    var x = clamp(PromptPlace[0] * layout.world_x / scale - wide / 2, 6, width - wide - 6);
    var y = clamp(PromptPlace[1] * layout.world_y / scale, 14, height - 14) + 3 * (1 - motion.alpha);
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
function NovaPrompt_Place(label) {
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
    // And in some shops somebody sits behind the things
    var keeper = false;
    with (oShopKeeper) keeper = keeper || (abs(x - oLink.x) < 44 && oLink.y - y > 0 && oLink.y - y < 70);
    if (place[1] - above < 38 || named || keeper) {
        place = NovaHD_Point(oLink.x, oLink.y);
        above = -9;
    }
    return [place[0], place[1] - above];
}
