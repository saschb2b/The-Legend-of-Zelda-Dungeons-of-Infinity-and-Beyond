// Where everything of the main menu's first page is, in units of a page, for a window of any shape. In 4:3 and in wider ones it has its places within
// the page, like all other pages. In a higher one everything goes to where it belongs there: the name up, and it gets a little larger, what the buttons do
// and the version down, and the rows stand in the middle between them. The lower half of a phone that is held upright belongs to the buttons on the
// glass, so what is free above them counts there.

#macro NovaHome_Widest 66.7 // so far beside a page the version still stands, as in 16:9

// From where to where the window is free for it, [top, bottom]. No camera and no bar of the system lies there
function NovaHome_Free() {
    var seen = global.NovaScreen, covered = NovaWindow_Edges(), top = seen.top + covered[1] / seen.scale, bottom = seen.bottom - covered[3] / seen.scale;
    if (NovaTouch_There()) {
        var buttons = seen.top + NovaTouch_PageCorner()[1] / seen.scale; // also while the options show the game's buttons over it
        if (buttons < 262) return [-38, 262]; // they lie over the page
        bottom = min(bottom, buttons - 4);
    }
    return [min(top, -38), max(bottom, 262)];
}

function NovaHome_Layout() {
    var free = NovaHome_Free(), high = free[1] - free[0], more = high - 300, width = 168 + 0.29 * min(more, 280), above = 7 + 0.1 * min(more, 500);
    // With a save, network play and Quit there is a seventh row. Take its space from the gap below the logo.
    var count = max(6, array_length(NovaMenu_HomeRows()));
    var step = 26 + 0.03 * min(more, 300), rows = count * step, fingers = 4.77 * NovaTouch_Finger() / global.NovaScreen.scale;
    // On the glass of a phone each row is as high as a finger, and the name leaves them their room
    if (fingers > rows) {
        if (more > 0) above = 4;
        width = clamp((high - above - fingers - 12) / 0.428, 120, width);
    }
    // Below the last letters of the name, and in the middle of the strip with the buttons
    var top = free[0] + above, end_y = top + 0.428 * width, hints_y = free[1] - 21 - 0.04 * more;
    var rows_y = lerp(238 - rows, (end_y + hints_y - rows) / 2 - 4.5, min(more / 100, 1));
    // The hero stands above the card, and where there is room one sees some of the path behind him as well. Buttons on the glass push the page up, but not the
    // place behind it. Where the card would cover him it goes above him, and where the strip with the hints would, that goes below him or above him, too.
    // Then the place goes `up` until the light in the gate stands above the card, as far as he has room below it
    var card_h = 53 + NovaHome_CardMore();
    var card_y = 169 - 0.3 * NovaHome_CardMore() + 0.08 * min(more, 100), middle = (global.NovaScreen.top + global.NovaScreen.bottom) / 2, head = middle + 36, feet = middle + 55;
    if (card_y < feet && card_y + card_h > head) card_y = head - card_h - 4;
    if (hints_y + 10 > head && hints_y - 10 < feet) {
        hints_y = feet + 21 <= free[1] ? feet + 11 : head - 11;
        if (hints_y < head) card_y = min(card_y, hints_y - card_h - 12);
    }
    var up = card_y > head ? 0 : max(0, min(middle - 68 - card_y, head - 4 - max(card_y + card_h, hints_y < head ? hints_y + 10 : 0)));
    // The letters of the name begin above the light around a row
    return {name_x: 39.3 - 0.0315 * width, name_y: top, name_w: width, name_end: end_y, rows_x: 40, rows_y: rows_y, rows_w: 148, rows_h: rows, step: step, card_x: 197, card_y: card_y, card_w: 178, card_h: card_h, hints_y: hints_y, up: up};
}

// One extra line says where Continue leads. Two rows of hearts then need a taller card.
function NovaHome_CardNote(summary) {
    if (NovaTrail_Has(global.UserIndex)) return summary.preset == NovaExplorerPreset ? NovaChallenges_Label(summary.preset) : Say("menus.explorer.suspended");
    if (NovaStairs_IsFloor(global.UserIndex)) return Say("menus.home.floor_start");
    return summary.preset == NovaExplorerPreset ? NovaChallenges_Label(summary.preset) : "";
}

function NovaHome_CardMore() {
    var summary = NovaSave_Summary(global.UserIndex);
    return summary.hearts > 10 && NovaHome_CardNote(summary) != "" ? 6.5 : 0;
}

// The rows and the card, for NovaMenu_Fit. The card stays below the hero when the page gets smaller between the buttons, because he stays, too
function NovaHome_Boxes() {
    var layout = NovaHome_Layout();
    return [[layout.rows_x, layout.rows_y, layout.rows_x + layout.rows_w, layout.rows_y + layout.rows_h], [layout.card_x, layout.card_y, layout.card_x + layout.card_w, layout.card_y + layout.card_h, true]];
}

// L and R do nothing here. In a window that is not wider than it is high they lie where he stands, so they leave him his place
function NovaHome_MakeRoom() {
    if (!NovaTouch_There() || window_get_width() > window_get_height()) return;
    NovaTouch_SetAside(NovaTouch.L);
    NovaTouch_SetAside(NovaTouch.R);
}

// ---- After the Fit

function NovaHome_CardTop(fit) { return (NovaHome_Layout().card_y + 38 - fit.drop) / fit.scale - 38; }

// So many rows: {top, high, step}. On the glass of a phone each of them is as high as a finger. Then all that is free between the name and the lower end is
// theirs, and they stand in the middle of it. Beside the D-pad, which is round, they get down to where it begins, and beside the four round ones if the player has
// swapped the sides
function NovaHome_Rows(count, fit) {
    var layout = NovaHome_Layout(), ui = global.NovaUI, step = layout.step;
    if (NovaMenu_Finger() <= step) return {top: layout.rows_y - 1.5, high: count * step, step: step};
    var first = layout.name_end + 5, end_y = NovaHome_Free()[1], last = end_y - 4;
    static rounds = [NovaTouch.Pad, NovaTouch.A, NovaTouch.B, NovaTouch.X, NovaTouch.Y];
    for (var i = 0; i < array_length(rounds); i++) {
        var place = NovaTouch_Place(rounds[i], NovaTouchUse.Page), half = place[2] / 2 / ui.pixels, middle = (place[0] - ui.x) / ui.pixels + half;
        var beside = rounds[i] == NovaTouch.Pad ? abs(middle - layout.rows_x) : max(0, layout.rows_x - middle, middle - layout.rows_x - layout.rows_w);
        if (beside < half) last = min(last, (place[1] - ui.y) / ui.pixels + half - sqrt(sqr(half) - sqr(beside)));
    }
    // PAUSE and BAG lie on the lower edge of a long phone, but they are away as long as nothing here needs them
    if (array_length(NovaTouch_Need(NovaMenu_Verbs())) > 0) last = NovaMenu_Bottom(last);
    step = NovaList_RowHeight(count, last - first);
    var high = min(count * step, last - first), middle = (first + (end_y + 38 - fit.drop) / fit.scale - 38) / 2;
    return {top: clamp(middle - high / 2, first, last - high), high: high, step: step};
}

// The strip with the hints, for NovaHint_DrawStrip: {right, y, width}. It is below the card and beside the rows. Where PAUSE and BAG leave the pages no room
// for it, it is above, as on all of them
function NovaHome_Strip(hints, fit) {
    var layout = NovaHome_Layout(), usual = NovaMenu_Layout(), y = usual.hints_y + layout.hints_y - NovaHintMiddle;
    if (!NovaTouch_There() || usual.crowded) return {right: usual.hints_right, y: y, width: usual.hints_w};
    var half = NovaHint_StripSize(hints)[1] / 2, card_y = NovaHome_CardTop(fit), buttons = NovaTouch_Need(NovaMenu_Verbs());
    if (y + half > card_y - 3 && y - half < card_y + layout.card_h + 3) y = card_y + layout.card_h + 3 + half;
    array_push(buttons, NovaTouch.A, NovaTouch.B, NovaTouch.X, NovaTouch.Y, NovaTouch.L, NovaTouch.R, NovaTouch.Pad);
    var pieces = NovaMenu_FreePieces(y - half, y + half, buttons);
    for (var i = 0; i < array_length(pieces); i++) pieces[i] = [max(pieces[i][0], layout.rows_x + layout.rows_w + 4), min(pieces[i][1], NovaHintRight)];
    var room = NovaMenu_Widest(pieces);
    return {right: room[1], y: y, width: room[1] - room[0]};
}
