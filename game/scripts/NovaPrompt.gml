// What the buttons do right now, over the HD-2D picture. The word for what the hero could do with a thing stands at that (NovaThing.gml). Everything else stands at the lower right, below the picture if a window has room there. NovaContext.gml finds the word. Functions of oRender.

#macro NovaPromptApart 5  // below the picture: from it or from the panels there, and from the edge of the window

function NovaPrompt_Draw(layout) {
    var scale = NovaStatus_Scale(layout);
    Status.places[3] = [0, 0, 0, 0];
    // A touch screen has a button with that word, and nobody asks for the panels while they lie below the picture
    var own = NovaPartySight_Own(); // while two heroes get a picture each, their panels are not there yet
    if (!layout.touch && Known.corner > 0 && !Sides.lies_low && own > 0) {
        NovaUI_BeginWorld(layout.stage_left, layout.stage_top, scale);
        NovaPrompt_DrawStatus(layout, scale, own);
        NovaUI_End();
    }
    NovaUI_BeginWorld(layout.world_left, layout.world_top, scale);
    NovaPrompt_DrawAction(layout, scale);
    NovaUI_End();
}

function NovaPrompt_DrawStatus(layout, scale, own) {
    var hint = {binding: NovaBinding("hud"), label: Say("play.do.status"), pressed: NovaKnown_StatusIsPressed()}, width = layout.stage_width / scale;
    var corner = NovaPrompt_Corner(layout, scale), size = NovaHint_StripSize([hint]), top = corner[1] - size[1] / 2;
    var places = [[corner[0] - size[0], top, size[0], size[1]], [width - corner[0], top, size[0], size[1]]];
    var there = NovaPrompt_FindSide(NovaStatus_InRoom(places, layout, scale), layout.world_x / scale, layout.world_y / scale);
    if (there <= 0) return;
    var place = places[Known.side];
    global.NovaUI.alpha = oHUD.MainAlpha * NovaUI_Ease(Known.corner) * there * own * NovaStatus_Shown(Status.corner);
    NovaHint_DrawStrip([hint], place[0] + place[2], corner[1], layout.wide_edge ? (layout.stage_width + 2 * layout.beside) / scale : width);
    Status.places[3] = place;
}

// The first of two places, the other one if there is a way out behind that, or none. It stays on its side of the room as long as it can. Answers how
// much of it is there, and Known.side which one it is. `across` and `down` are a pixel of the game
function NovaPrompt_FindSide(places, across, down) {
    var known = Known, is_new = known.in_room != global.CurrentRoomIndex;
    if (is_new || --known.look_behind <= 0) {
        known.look_behind = 10;
        // For an eye that turns the ways out go through the whole picture, and the word would jump from one corner to the other.
        var ways = NovaThird_On() ? [] : NovaWays_Here(across, down);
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
    if (layout.wide_edge) {
        var side = layout.beside / scale;
        corner[0] = layout.stage_width / scale + side - (layout.stacked_y != undefined || layout.sides != NovaSidesHeight ? NovaStatusLeft : NovaSidesWidth + 24);
    }
    if (layout.full && !oRender.Sides.lies_low && layout.below > 0) {
        var edge_y = (layout.stage_height + layout.below) / scale - NovaPromptApart - high / 2;
        return [corner[0], max(corner[1], edge_y)];
    }
    var free = oRender.Sides.lies_low ? (layout.low.y - layout.stage_top) / scale + NovaSidesLow * layout.low.fits : layout.stage_height / scale;
    var room = (layout.stage_height + layout.below) / scale - free;
    return room < high + 2 * NovaPromptApart ? corner : [corner[0], free + NovaPromptApart + high / 2];
}

// Several of them there. `above`: at the screens of the arcade, which reach further down. On a phone that takes the upper edge, where neither
// hearts nor counters are then. `on_page`: beside the letters of a page
function NovaPrompt_DrawRow(layout, prompts, alpha = 1, above = false, on_page = false) {
    var scale = NovaStatus_Scale(layout);
    if (on_page) NovaUI_Begin(layout.stage_left, layout.stage_top, scale);
    else NovaUI_BeginWorld(layout.stage_left, layout.stage_top, scale);
    if (on_page && global.NovaExplorer && instance_exists(oLinkDeath)) global.NovaUI.lettering = global.NovaMenuText;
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
    NovaHint_DrawStrip(prompts, right, y, right - left);
    NovaUI_End();
}

// The word for what Interact() answers. "TALK" is a name of its own there: NovaKnown counts by it, and keeps that beside the saves
function NovaPrompt_Word(does) {
    switch (does) {
        case "SAVE": return Say("play.do.save");
        case "THROW": return Say("play.do.throw");
        case "OPEN": return Say("play.do.open");
        case "INSPECT": return Say("play.do.inspect");
        case "FUSE": return Say("play.do.fuse");
        case "CHARGE": return Say("play.do.charge");
        case "READ": return Say("play.do.read");
        case "USE": return Say("play.do.use");
        case "LIFT": return Say("play.do.lift");
        case "LIGHT": return Say("play.do.light");
        case "SEARCH": return Say("play.do.search");
        case "TALK": return Say("play.do.talk");
        case "PLAY": return Say("play.do.play");
        case "RAISE": return Say("play.do.help_up");
    }
    return does;
}

// What a finger may touch there is larger than what one sees. `others`: who shares it with him (NovaPartyWords_With). It keeps away from `boxes`, the words of those before him
function NovaPrompt_DrawAction(layout, scale, others = [], boxes = []) {
    var motion = NovaContext, sign = motion.sign;
    PromptBox = undefined;
    if (motion.alpha <= 0 || sign.stand == undefined || NovaContextBlocked()) return;
    var hint = NovaPrompt_Hint(motion.shown_label);
    // Keep an inline price if the tag above the item lies outside the picture.
    if (global.NovaThird && Prices.over != noone && Prices.over == sign.thing) hint.price = undefined;
    if (array_length(others) > 0) {
        hint.also = NovaPartyWords_Buttons(others);
        boxes = array_concat(boxes, NovaPartyWords_Bodies(others, layout.world_x / scale, layout.world_y / scale));
    }
    var places = NovaThing_Places(sign.stand, NovaHint_StripSize([hint]), layout, scale);
    var there = NovaThing_FollowSpot(sign.spot, places, layout, scale, sign.thing, boxes), alpha = oHUD.MainAlpha * NovaPartyWords_Shown(others) * there;
    if (alpha <= 0) return;
    var box = places[sign.spot.place], x = box[0], y = box[1], wide = box[2], high = box[3];
    PromptBox = box;
    var more = max(0, NovaHintHeight * NovaHint_Unit() * 0.95 / global.NovaUI.pixels - high) / 2;
    NovaTouch_Sign(hint.binding, layout.world_left + (x - more) * scale, layout.world_top + (y - more) * scale, (wide + 2 * more) * scale, (high + 2 * more) * scale);
    // What somebody says in passing goes before it
    if (Passing.person != noone && NovaUI_Apart(box, Passing.box) < 3) alpha *= 1 - Passing.motion.part;
    global.NovaUI.alpha = alpha;
    NovaUI_BeginSign(sign.thing, 2, x, y, wide, high);
    NovaHint_DrawStrip([hint], x + wide, y + high / 2, wide);
    NovaUI_EndSign();
}

// "Carrot|20|0" has a price
function NovaPrompt_Hint(label) {
    if (label == "RAISE") return {binding: NovaBinding("action"), label: NovaPrompt_Word(label), heart: NovaPartyLight_Gift()};
    var parts = string_split(label, "|");
    var price = array_length(parts) > 1 ? {number: parts[1], change: real(parts[2])} : undefined;
    return {binding: NovaBinding("action"), label: price == undefined ? NovaPrompt_Word(parts[0]) : parts[0], price: price};
}
