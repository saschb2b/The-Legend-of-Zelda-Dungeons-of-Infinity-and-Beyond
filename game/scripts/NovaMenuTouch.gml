// Menu pages between the buttons of a touch screen, which lie over the picture of a phone (NovaTouch.gml). A page becomes a little
// smaller and moves aside until none of them lies on what it says. Heading and hints then take what is free of the rows above and
// below. On an upright phone and wherever there are no such buttons a page stays as it is.

#macro NovaMenuBoxes [[30, 14, 370, 214]]

global.NovaMenuFit = {key: "", scale: 1, shift: 0, drop: 0};

// What a page reads. "Pause" and "Bag" are on the glass where they open or close just that, and not where they would do something else
function NovaMenu_Verbs() {
    var verbs = [NovaVerb_Confirm, NovaVerb_Back, "item", "nova_bag_previous", "nova_bag_next"];
    if (instance_exists(oMenu_Game)) array_push(verbs, "menu_access");
    if (instance_exists(oInventory)) array_push(verbs, "inventory");
    return verbs;
}

// How a page of 400x300 units fits, whose `boxes` have to be free: [[left, top, right, bottom], …]. A fifth value, true, is for one whose upper edge
// stays where it is, whatever the page does. `scale` counts from the middle of its upper edge, `shift` goes to the right, `drop` down. `lower` says
// whether room is left for PAUSE and BAG. Asks global.NovaUI where the page is
function NovaMenu_FindFit(boxes, lower = true) {
    if (!NovaTouch_There()) return {key: "", scale: 1, shift: 0, drop: 0};
    var ui = global.NovaUI;
    var key = string([boxes, lower, NovaTouch_Place(NovaTouch.Pad), NovaTouch_Place(NovaTouch.Y), NovaTouch_Place(NovaTouch.Start), ui.x, ui.pixels]);
    if (global.NovaMenuFit.key == key) return global.NovaMenuFit;
    // Where other pages get smaller, all do, so that there is room above BAG for the hints and below STATUS for tabs
    var usual = NovaMenu_ShiftRoom(NovaMenuBoxes, 1, 0, lower);
    var small = lower && usual[0] > usual[1];
    var status = NovaTouch_Place(NovaTouch.Status);
    var first = (status[1] + status[3] - ui.y) / ui.pixels + 38;
    var last = NovaMenu_LowerEnd() + 38;
    var scale = 1;
    var drop = 0;
    var room = NovaMenu_ShiftRoom(boxes, scale, drop, lower);
    var fits = !small && room[0] <= room[1];
    while (!fits && scale > 0.79) {
        scale -= 0.02;
        if (small) drop = max(0, first - 42 * scale);
        room = NovaMenu_ShiftRoom(boxes, scale, drop, lower);
        fits = room[0] <= room[1] && (!small || 300 * scale + drop <= last);
    }
    global.NovaMenuFit = {key: key, scale: scale, shift: room[0] > room[1] ? (room[0] + room[1]) / 2 : clamp(0, room[0], room[1]), drop: drop};
    return global.NovaMenuFit;
}

// How far at least and at most a page has to move, so that the buttons at its left and at its right leave the boxes free
function NovaMenu_ShiftRoom(boxes, scale, drop, lower) {
    var ui = global.NovaUI;
    var room = [-200, 200];
    for (var button = NovaTouch.A; button <= NovaTouch.Pad; button++) {
        if (button == NovaTouch.Status || (!lower && (button == NovaTouch.Select || button == NovaTouch.Start))) continue;
        var place = NovaTouch_Place(button);
        if (place == undefined) continue; // in the game, which goes on behind the page that moves them
        var half = place[2] / 2 / ui.pixels;
        var tall = place[3] / 2 / ui.pixels;
        var x = (place[0] - ui.x) / ui.pixels + half;
        var y = (place[1] - ui.y) / ui.pixels + tall;
        for (var i = 0; i < array_length(boxes); i++) {
            var left = 200 + (boxes[i][0] - 200) * scale;
            var top = (boxes[i][1] + 38) * scale - 38 + drop;
            var right = 200 + (boxes[i][2] - 200) * scale;
            var bottom = (boxes[i][3] + 38) * scale - 38 + drop;
            if (array_length(boxes[i]) > 4) {
                top = boxes[i][1];
                bottom = top + (boxes[i][3] - boxes[i][1]) * scale;
            }
            var away = max(0, top - y, y - bottom);
            if (away >= tall) continue;
            // A round one is narrower above and below its middle
            var reach = half > tall * 1.2 ? half : half * sqrt(1 - sqr(away / tall));
            if (x < (left + right) / 2) room[0] = max(room[0], x + reach - left);
            else room[1] = min(room[1], x - reach - right);
        }
    }
    return room;
}

// What follows until the End of the page is drawn that way. Most pages have to be free between their heading and their hints
function NovaMenu_Fit(boxes = NovaMenuBoxes, lower = true) {
    // No page reads STATUS. But while somebody chooses a new button for an action, it may be that one, and all are there for who moves them
    if (!global.NovaRemapping && !NovaTouchPage_IsOpen()) NovaTouch_Need(NovaMenu_Verbs());
    var fit = NovaMenu_FindFit(boxes, lower);
    if (fit.scale != 1 || fit.shift != 0) NovaUI_Shrink(200 * (1 - fit.scale) + fit.shift, -38 * (1 - fit.scale) + fit.drop, fit.scale);
}

// How high something on a page has to be that a finger is to meet, in units of the page: 7 mm of a phone. 0 while nobody plays on the glass. Asks
// global.NovaUI, so it comes after the Fit
function NovaMenu_Finger() { return NovaTouch_Finger() / global.NovaUI.pixels; }

// Where the picture ends below the middle of a page, or where PAUSE and BAG begin if they lie there
function NovaMenu_LowerEnd() { return (NovaTouch_Free([NovaTouch.Select, NovaTouch.Start], window_get_height())[1] - global.NovaUI.y) / global.NovaUI.pixels; }

// How far down a page may reach there. The hints stand below that, or above the page where PAUSE and BAG lie on the lower edge
function NovaMenu_Bottom(lowest = 228) {
    var more = global.NovaUI.more;
    return NovaTouch_There() ? min(lowest + more, NovaMenu_LowerEnd() - 1) : 218 + more;
}

// Heading and hints of a page (NovaMenu_Layout). Where the game needs L and R, PAUSE and BAG lie on the lower edge of a long phone and STATUS on the middle of the
// upper one, so the hints go to the right of that: to the same place of the window on every page, whatever its size
function NovaMenu_MakeRoom(layout) {
    var above = NovaMenu_FreePieces(-22, 0);
    var first = 0;
    while (first < array_length(above) - 1 && above[first][1] < layout.heading_x + 80) first++;
    layout.heading_x = max(layout.heading_x, above[first][0]);
    layout.heading_w = min(layout.heading_w, above[first][1] - layout.heading_x);
    layout.centred = array_length(above) == 1;
    var room = NovaMenu_Widest(NovaMenu_FreePieces(layout.hints_y - 11, layout.hints_y + 11));
    layout.crowded = room[1] - room[0] < 260;
    if (layout.crowded) {
        room = first + 1 < array_length(above) ? NovaMenu_Widest(above, first + 1) : [layout.heading_x + layout.heading_w / 2, above[first][1]];
        var ui = global.NovaUI, part = NovaTouch_Part(), unit = min(part[2] / 400, part[3] / 300);
        layout.hints_right = (part[0] + part[2] / 2 + 248 * unit - ui.x) / ui.pixels;
        layout.hints_y = (part[1] + part[3] / 2 - 129 * unit - ui.y) / ui.pixels;
    }
    layout.hints_right = min(layout.hints_right, room[1]);
    layout.hints_w = min(layout.hints_w, layout.hints_right - room[0]);
}

// The pieces of a row of the page that no button lies on, or none of these, from left to right: [[left, right], …]
function NovaMenu_FreePieces(top, bottom, buttons = undefined) {
    var ui = global.NovaUI;
    var row = [-ui.x / ui.pixels, (window_get_width() - ui.x) / ui.pixels], pieces = [row];
    for (var button = NovaTouch.A; button <= NovaTouch.Pad; button++) {
        if (button <= NovaTouch.R && NovaTouch_IsAway(button)) continue; // during a message
        var place = NovaTouch_Place(button);
        if (place == undefined || (buttons != undefined && !array_contains(buttons, button))) continue;
        var y = (place[1] - ui.y) / ui.pixels;
        if (y >= bottom || y + place[3] / ui.pixels <= top) continue;
        var from = (place[0] - ui.x) / ui.pixels - 5;
        var to = from + place[2] / ui.pixels + 10;
        var free = [];
        for (var i = 0; i < array_length(pieces); i++) {
            if (from > pieces[i][0]) array_push(free, [pieces[i][0], min(from, pieces[i][1])]);
            if (to < pieces[i][1]) array_push(free, [max(to, pieces[i][0]), pieces[i][1]]);
        }
        pieces = free;
    }
    // In a window of a few pixels, as while somebody pulls it, the buttons may cover all of the row
    return array_length(pieces) > 0 ? pieces : [row];
}

function NovaMenu_Widest(pieces, first = 0) {
    var widest = pieces[first];
    for (var i = first + 1; i < array_length(pieces); i++) if (pieces[i][1] - pieces[i][0] > widest[1] - widest[0]) widest = pieces[i];
    return widest;
}
