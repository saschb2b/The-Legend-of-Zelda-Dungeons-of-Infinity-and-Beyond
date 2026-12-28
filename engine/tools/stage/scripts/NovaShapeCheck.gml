// "call NovaShape_Check": the rules that need no eyes for what stands at the picture in a window of this shape (NovaLayout.gml): nothing lies on something else or
// on a button of the touch screen, all of it can be seen, and it covers no more of the picture than on 4:3. On a touch screen all of that with its buttons as small
// and as large as a player can have them, too, and as an upright phone has them. Writes every mistake into the log, as NovaUI_Check does, and where things are:
//   engine/tools/scene.py shape --at 1 --do "215 call NovaShape_Check" --shots 216 --size 1280x1440

function NovaShape_Check() {
    NovaUI_Init();
    global.NovaChecks = {count: 0, wrong: 0, places: "", covered: 0, hidden: 0};
    with (oRender) {
        var sizes = NovaTouch_There() ? [1, 0.8, 1.3, 1.5] : [1];
        NovaTouch_SetUse(NovaTouchUse.Play);
        for (var i = 0; i < array_length(sizes); i++) NovaShape_CheckWith(sizes[i], NovaShape_CheckPlay);
        NovaTouch_SayMessage();
        for (var i = 0; i < array_length(sizes); i++) NovaShape_CheckWith(sizes[i], NovaShape_CheckMessages);
        NovaTouch_SetUse(NovaTouchUse.Page);
        NovaShape_CheckWith(1, NovaShape_CheckPages);
        NovaTouch_Wish(global.NovaTouchWish);
    }
    show_debug_message("[places]" + global.NovaChecks.places);
    show_debug_message("[shape] " + string(global.NovaChecks.count) + " rules, " + string(global.NovaChecks.wrong) + " wrong");
    if (global.NovaChecks.covered > 0) show_debug_message("[shape] hearts have no room beside the buttons in " + string(global.NovaChecks.covered) + " sizes of these");
    if (global.NovaChecks.hidden > 0) show_debug_message("[shape] item or counters lie under a button that nobody has moved, " + string(global.NovaChecks.hidden) + " times");
}

function NovaShape_CheckWith(size, check) {
    NovaTouch_Choose(false, size, 0.5);
    var width = display_get_gui_width(), height = display_get_gui_height(), lost = NovaWindow_Edges(), layout = NovaHUDLayout(width, height);
    // A phone draws its line for the way home over the lower edge of the picture
    var from_x = min(lost[0], layout.stage_left), from_y = min(lost[1], layout.stage_top);
    var till_x = max(width - lost[2], layout.stage_left + layout.stage_width), till_y = max(height - lost[3], layout.stage_top + layout.stage_height);
    var wrong = global.NovaChecks.wrong;
    check({layout: layout, scale: NovaStatus_Scale(layout), picture: [layout.stage_left, layout.stage_top, layout.stage_width, layout.stage_height],
        seen: [from_x, from_y, till_x - from_x, till_y - from_y], buttons: NovaShape_Buttons(layout)});
    if (layout.touch && global.NovaChecks.wrong > wrong) show_debug_message("[check] All of these with buttons of " + string(round(100 * size)) + " %");
}

// Those that are there now. A round one has nothing in its corners. One that the player has moved lies on whatever they have put it on, and all others stay free. Or all of them (`with_moved`),
// or what one sees of all of them while nobody touches them (`at_rest`)
function NovaShape_Buttons(layout, with_moved = false, at_rest = false) {
    var places = [];
    if (NovaTouch_There()) for (var button = NovaTouch.A; button <= NovaTouch.Pad; button++) {
        if (NovaTouch_IsAway(button) || (!with_moved && NovaTouch_IsMoved(button)) || (button == NovaTouch.Status && layout.sides != 0)) continue;
        var place = at_rest ? NovaTouch_Seen(button, NovaTouchUse.Play) : NovaTouch_Place(button);
        if (place == undefined) continue;
        var corner = button <= NovaTouch.Y || button == NovaTouch.Pad ? place[2] * 0.12 : 0;
        array_push(places, [place[0] + corner, place[1] + corner, place[2] - 2 * corner, place[3] - 2 * corner]);
    }
    return places;
}

function NovaShape_CheckPlay(shape) {
    var layout = shape.layout;
    NovaShape_CheckIn("the picture", shape.picture, shape);
    NovaShape_CheckStatus(shape);
    NovaShape_CheckSides(shape);
    NovaShape_CheckCorner(shape);
    show_debug_message("[shape] " + string(layout.screen_width) + "x" + string(layout.screen_height) + ": raised " + string(layout.raised) + ", sides " + string(layout.sides)
        + ", free above " + string(layout.above / shape.scale) + ", below " + string(layout.below / shape.scale) + ", beside " + string(layout.beside / shape.scale));
}

function NovaShape_Pixels(box, left, top, scale) { return [left + box[0] * scale, top + box[1] * scale, box[2] * scale, box[3] * scale]; }

// For the line that says where things are, in whole pixels
function NovaShape_Note(what, box) {
    var places = global.NovaChecks.places + " " + what;
    for (var i = 0; i < 4; i++) places += (i == 0 ? " " : ",") + string(round(box[i]));
    global.NovaChecks.places = places + ";";
}

function NovaShape_CheckIn(what, box, shape) {
    var seen = shape.seen;
    NovaUI_CheckThat(what + " can be seen", box[0] >= seen[0] - 1 && box[1] >= seen[1] - 1 && box[0] + box[2] <= seen[0] + seen[2] + 1 && box[1] + box[3] <= seen[1] + seen[3] + 1 ? "all" : string(box), "all");
}
function NovaShape_CheckFree(what, box, others) {
    var room = NovaUI_Room(box, others);
    NovaUI_CheckThat(what, room >= -1 ? "free" : string(room) + " pixels", "free");
}

// With every counter as wide as it gets, and with few and many hearts
function NovaShape_CheckStatus(shape) {
    var layout = shape.layout, scale = shape.scale, left = layout.stage_left, top = layout.stage_top;
    NovaUI_Begin(left, top, scale);
    var share = NovaStatus_Share(layout, scale), first = share.first, counters = share.counters;
    NovaUI_End();
    shape.status = [NovaShape_Pixels([first, share.top, counters - first - 9, share.raised ? 27 : 46], left, top, scale),
        NovaShape_Pixels([counters, (share.raised ? NovaStatusMiddle : 18) - 8, share.wide, share.folded ? 33 : 16], left, top, scale)];
    // Hearts lie on none of all buttons as long as five of them, and so four rows, have room anywhere beside each other, with room for the rest on one side
    var wide = 5 * (layout.stage_width / scale < 300 ? 8.6 : 9.8), buttons = shape.buttons;
    if (share.raised || !NovaTouch_IsMoved() || NovaShape_HasRow(shape, wide)) buttons = NovaShape_Buttons(layout, true);
    else if (NovaShape_HasRow(shape, wide, true)) buttons = NovaShape_Buttons(layout, true, true);
    else global.NovaChecks.covered++;
    for (var hearts = 3; hearts <= 16; hearts++) {
        NovaUI_Begin(left, top, scale);
        share = NovaStatus_Share(layout, scale, hearts);
        NovaUI_End();
        var rows = ceil(hearts / share.columns), across = min(hearts, share.columns) * share.step, high = rows * share.step;
        var box = NovaShape_Pixels([NovaStatus_HeartsLeft(share, hearts), share.raised ? NovaStatusMiddle - high / 2 : 12, across, high], left, top, scale), what = string(hearts) + " hearts";
        NovaShape_CheckIn(what, box, shape);
        NovaShape_CheckFree(what + " and the counters", box, shape.status);
        NovaShape_CheckFree(what + " and the buttons", box, buttons);
        if (share.raised) NovaShape_CheckFree(what + " and the picture", box, [shape.picture]);
        if (hearts == 16) array_push(shape.status, box);
    }
    NovaShape_Note("item", shape.status[0]);
    NovaShape_Note("counters", shape.status[1]);
    NovaShape_Note("hearts", shape.status[2]);
    for (var i = 0; i < 2; i++) {
        var what = i == 0 ? "the item in hand" : "the counters";
        NovaShape_CheckIn(what, shape.status[i], shape);
        // When buttons have been moved, the hearts have the first choice
        if (NovaTouch_IsMoved() && NovaUI_Room(shape.status[i], shape.buttons) < -1) global.NovaChecks.hidden++;
        else NovaShape_CheckFree(what + " and the buttons", shape.status[i], shape.buttons);
        if (share.raised) NovaShape_CheckFree(what + " and the picture", shape.status[i], [shape.picture]);
    }
}

// Whether so many units beside each other are free somewhere in the row of hearts and counters, with a little air beside each button. A button has more than one place, and
// nothing moves when a page or a message comes
function NovaShape_HasRow(shape, wide, at_rest = false) {
    var layout = shape.layout, scale = shape.scale, till = layout.stage_width / scale - NovaStatusLeft, rest = NovaStatus_Wide(true) + 8, taken = [];
    for (var button = NovaTouch.A; button <= NovaTouch.Pad; button++) {
        if (button == NovaTouch.Status && layout.sides != 0) continue;
        for (var use = NovaTouchUse.Page; use <= NovaTouchUse.Play; use++) {
            var place = at_rest ? NovaTouch_Seen(button, use) : NovaTouch_Place(button, use);
            if (place != undefined) array_push(taken, place);
        }
    }
    for (var x = NovaStatusLeft; x + wide <= till; x++) {
        if (x - rest < NovaStatusLeft && x + wide + rest > till) continue;
        var box = NovaShape_Pixels([x, 10, wide, NovaStatusTall - 10], layout.stage_left, layout.stage_top, scale);
        if (NovaUI_Room([box[0] - 4 * scale, box[1], box[2] + 8 * scale, box[3]], taken) >= 0) return true;
    }
    return false;
}

// Those that stand there by themselves, and those that somebody asks for
function NovaShape_CheckSides(shape) {
    var layout = shape.layout, forms = [layout.sides, layout.docked ? 0 : NovaSidesHeight];
    shape.low = [];
    for (var i = 0; i < 2; i++) {
        if (forms[i] == 0) continue;
        var sides = NovaSides_New();
        sides.height = forms[i];
        var low = forms[i] == NovaSidesLow, place = low ? NovaSidesLow_Place(layout) : NovaSides_FindPlace(sides, layout, 1), wide = low ? [NovaSidesLowThings, NovaSidesLowWay] : [NovaSidesWidth, NovaSidesWidth];
        var boxes = [NovaShape_Pixels([place.x, place.y, wide[0], forms[i]], place.from, 0, place.scale), NovaShape_Pixels([place.right, place.y, wide[1], forms[i]], place.from, 0, place.scale)];
        for (var j = 0; j < 2; j++) {
            var what = (j == 0 ? "the left" : "the right") + " panel of " + string(forms[i]);
            NovaShape_Note(j == 0 ? "left" : "right", boxes[j]);
            NovaShape_CheckIn(what, boxes[j], shape);
            NovaShape_CheckFree(what + " and the other one", boxes[j], [boxes[1 - j]]);
            NovaShape_CheckFree(what + " and hearts and counters", boxes[j], shape.status);
            NovaShape_CheckFree(what + " and the buttons", boxes[j], shape.buttons);
            if (i == 0) NovaShape_CheckFree(what + " and the picture", boxes[j], [shape.picture]);
        }
        if (low) shape.low = boxes;
    }
}

function NovaShape_CheckCorner(shape) {
    var layout = shape.layout, before = Sides.lies_low;
    for (var i = 0; i < 2; i++) {
        Sides.lies_low = i == 1;
        if (i == 1 && layout.low == undefined) break;
        NovaUI_BeginWorld(layout.stage_left, layout.stage_top, shape.scale);
        var corner = NovaPrompt_Corner(layout, shape.scale), size = NovaHint_StripSize([{binding: NovaBinding("hud"), label: "Status"}]);
        NovaUI_End();
        var box = NovaShape_Pixels([corner[0] - size[0], corner[1] - size[1] / 2, size[0], size[1]], layout.stage_left, layout.stage_top, shape.scale), what = "a hint" + (i == 1 ? " beside the low panels" : "");
        NovaShape_CheckIn(what, box, shape);
        NovaShape_CheckFree(what + " and the buttons", box, shape.buttons);
        if (i == 1) NovaShape_CheckFree(what + ", and those", box, shape.low);
        else NovaShape_Note("hint", box);
    }
    Sides.lies_low = before;
}

// Every kind of message, above and below, with the strip of a question. None covers more of the picture than it would where nothing is free around it
function NovaShape_CheckMessages(shape) {
    var layout = shape.layout, bottom = layout.stage_top + layout.stage_height, unit = NovaMessage_Scale(layout), height = layout.stage_height / unit;
    var message = NovaMessage_New();
    message.finger = NovaTouch_Finger() / unit;
    message.longest = NovaMessage_Width(layout) / unit - NovaMessageEdges;
    NovaMessage_LookAround(message, layout, [], unit);
    var under = message.under, over = message.over;
    for (var kind = 0; kind < 12; kind++) {
        var asks = kind mod 2 == 1, rows = 1 + (kind div 2) mod 3, finds = kind >= 6, wide = (finds && asks ? min(215, message.longest) : NovaMessageLine) + 34 + (finds ? NovaFindSide : 0);
        var tall = max(NovaMessage_Tall(message, rows, asks), finds ? NovaFindTall : 0), what = "a message of kind " + string(kind);
        message.tallest = tall;
        for (var above = 0; above < 2; above++) {
            message.under = 0;
            message.over = 0;
            message.strip = asks ? NovaAnswer_Room(layout) / unit + 2.5 : 0;
            var usual = NovaMessage_Top(message, above, tall, height);
            message.under = under;
            message.over = over;
            message.strip = asks ? NovaAnswer_Room(layout, under > 0) / unit + 2.5 : 0;
            var top = NovaMessage_Top(message, above, tall, height), box = NovaShape_Pixels([-wide / 2, top - NovaMessageName, wide, tall + NovaMessageName], layout.stage_left + layout.stage_width / 2, layout.stage_top, unit);
            var where = what + (above ? " above" : " below");
            NovaShape_CheckIn(where, box, shape);
            NovaShape_CheckFree(where + " and the buttons", box, shape.buttons);
            NovaUI_CheckThat(where + " covers no more than usual", above ? top <= usual : top >= usual, true);
            if (kind == 5) NovaShape_Note(above ? "upper" : "lower", box);
            if (!asks || above) continue;
            NovaUI_BeginOver();
            var place = NovaAnswer_Place(layout, message, unit), size = NovaHint_StripSize([{binding: NovaBinding("action"), label: "Select"}, {binding: NovaBinding(NovaVerb_Back), label: "Back"}]), ui = global.NovaUI;
            var strip = [ui.x + (place[0] - min(size[0], place[2])) * ui.pixels, ui.y + (place[1] - size[1] / 2) * ui.pixels, min(size[0], place[2]) * ui.pixels, size[1] * ui.pixels];
            NovaUI_End();
            if (kind == 5) NovaShape_Note("strip", strip);
            NovaShape_CheckIn(where + ": its strip", strip, shape);
            NovaShape_CheckFree(where + ": its strip and the box", strip, [box]);
            NovaShape_CheckFree(where + ": its strip and the buttons", strip, shape.buttons);
        }
    }
}

// The pages that are open in play are higher in a high window (NovaMenuHigh.gml): the lists, the map, the bag and chess. All of such a page can be seen, no button
// lies on it, and on 4:3 and wider pictures none is
function NovaShape_CheckPages(shape) {
    var layout = shape.layout, most = [NovaMenuList, NovaMapHigher, NovaItemsHigher, NovaChessHigher], least = [24, 24, 140, 70];
    for (var i = 0; i < 4; i++) {
        NovaUI_BeginOver();
        NovaMenu_Fit();
        var more = NovaMenu_Grow(most[i], least[i]), ui = global.NovaUI, box = [ui.x, ui.y - 38 * ui.pixels, 400 * ui.pixels, (300 + more) * ui.pixels], what = "a page that is higher by " + string(more);
        NovaUI_End();
        if (more == 0) continue;
        NovaUI_CheckThat(what + " on a high window", layout.screen_width * 3 < layout.screen_height * 4, true);
        NovaShape_CheckIn(what, box, shape);
        NovaShape_CheckFree(what + " and the buttons", box, shape.buttons);
        show_debug_message("[page] " + string(layout.screen_width) + "x" + string(layout.screen_height) + ": page " + string(i) + " is higher by " + string(more));
    }
}
