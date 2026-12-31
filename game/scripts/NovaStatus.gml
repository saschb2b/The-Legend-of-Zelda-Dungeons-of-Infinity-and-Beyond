// The status display over the HD-2D picture: magic, the item in hand, counters and hearts, where the strip of the flat picture has them
// (NovaHUD.gml), or in one row right above the picture where a window has room there (NovaLayout.gml). They stand on a soft shade, so that they
// can be read over snow and over black, and they answer when something changes: lost hearts flash and break, rupees count up, a key drops in. What
// they show is oHUD's.
// Only what he has had is there: the bar, the slot and each counter come with the first thing for them, and stay until the adventure ends,
// also when they are empty again. What lies in the slot is counted there and nowhere else.
// Most of the time nothing moves there. So that a weak device doesn't draw forty areas for it in every picture, each half is a surface
// then, the hearts and all the rest, and only drawn itself while something on it moves.
// Who stands behind it can be seen through it.
// The functions belong to oRender, which keeps in `Status` what the last picture showed.

#macro NovaMagicGreen #5CE070
#macro NovaMagicBlink 330     // milliseconds of one blink of the bar
#macro NovaStatusTall 54      // down to the button of the item in hand
#macro NovaStatusAbove 37     // so high is the row above the picture, with a little air on both sides,
#macro NovaStatusMiddle -20.5 // and here is its middle
#macro NovaStatusLeft 14      // where all of it begins
#macro NovaCountersLeft 49    // beside the bar and the slot, from there on
#macro NovaCountersWidth 99   // of all four, without the three gaps between them,
#macro NovaCountersFolded 62  // and in two rows of two, without the one between those
#macro NovaHeartStep 17.4     // from one heart to the next on the smallest handheld, in 160ths of an inch
#macro NovaHeartMost 13       // but never more pixels of the game than this, or they are louder than the hero

enum NovaStatusPart { Bar, Slot, Rupees, Bombs, Arrows, Keys, Count }

// `found`: which parts he has had before
function NovaStatus_New(found = NovaStatus_Before()) {
    var parts = [];
    for (var i = 0; i < NovaStatusPart.Count; i++) parts[i] = (found >> i) & 1;
    return {motion: NovaUI_NewMotion(), time: current_time, seen: false,
        begun: false, any: found > 0, parts: parts, // 0: not there yet, 1: there
        hearts: [], pieces: [], magic: 0, magic_flash: 0, magic_asked: -10000, item: -1, item_new: 1,
        // Rupees, bombs, arrows, keys: the last number, how much it still moves, whether it went up, and how much of it is there while the slot may count
        // the same. NovaStatus_ReadCounters adds the rest
        counters: [{last: 0, moves: 0, up: false, there: 1}, {last: 0, moves: 0, up: false, there: 1}, {last: 0, moves: 0, up: false, there: 1}, {last: 0, moves: 0, up: false, there: 1}],
        // Where the bar with the slot, the counters, the hearts and the word in the lower corner lie, in units: [x, y, width, height]
        places: [[0, 0, 0, 0], [0, 0, 0, 0], [0, 0, 0, 0], [0, 0, 0, 0]],
        moved: {asked: [], taken: [], found: undefined}, // where all of it goes when buttons lie on its row (NovaStatus_ShareMoved)
        passed: 0, halves: [NovaStatus_NewHalf(), NovaStatus_NewHalf()], corner: NovaStatus_NewHalf(),
        figure: -1, worn: []}; // of one of several heroes (NovaPartyStatus.gml)
}

// `clear`: how much one sees through it, 0 to 1. `waits`: so many steps it stays that way after nobody is behind it any more
function NovaStatus_NewHalf() { return {surface: -1, painted: false, shown: [], moves: true, clear: 0, waits: 0, motion: NovaUI_NewMotion()}; }

function NovaStatus_Free() {
    for (var i = 0; i < 2; i++) if (surface_exists(Status.halves[i].surface)) surface_free(Status.halves[i].surface);
    if (surface_exists(Status.figure)) surface_free(Status.figure);
}

// A unit is as large as a pixel of the flat picture on a small screen and three quarters of it on a large one
function NovaStatus_Scale(layout) {
    var fit = min(layout.stage_width / 256, layout.stage_height / 224);
    return max(min(fit, 2), fit * 0.75);
}

function NovaStatus_Draw(layout, there, playing) {
    var status = Status;
    var part = NovaUI_Move(status.motion, there, 6);
    status.passed = clamp((current_time - status.time) * 0.06, 0, 6);
    status.time = current_time;
    if (part <= 0 || !instance_exists(oHUD)) {
        status.seen = false;
        return;
    }
    NovaStatus_LookForNew(status);
    var scale = NovaStatus_Scale(layout);
    var width = layout.stage_width / scale;
    var alpha = part * oHUD.MainAlpha;
    NovaUI_Begin(layout.stage_left, layout.stage_top, scale);
    var capacity = global.Inventory.ItemData[ItemClass.HeartPiece].Amount;
    var share = NovaStatus_Share(layout, scale, capacity);
    var hearts_x = NovaStatus_HeartsLeft(share, capacity);
    var tall = ceil(capacity / share.columns) * share.grown;
    var raised = share.raised;
    NovaStatus_LookBehind(status, layout, scale);
    if (share.band) NovaStatus_DrawBand(layout, scale, alpha);
    var soft = NovaThird_On() ? 36 : 0; // how much farther their shade goes for the eye behind Link (NovaStatus_Shade)
    var right_end = max(width, share.edge + NovaStatusLeft);
    if (status.any) NovaStatus_DrawHalf(status.halves[0], layout, NovaStatus_Things(status, share), raised ? [share.first - 54 - soft, share.middle - 62 - soft, share.counters + share.wide + share.gap + 90 - share.first + 2 * soft, 124 + 2 * soft]
        : [share.from - 54 - soft, -64 - soft, share.counters + share.wide + share.gap + 90 - share.from + 2 * soft, (share.folded ? 144 : 130) + 2 * soft], alpha, NovaStatus_PaintThings, share); // as far as its shade goes, with ten keys, too
    NovaStatus_DrawHalf(status.halves[1], layout, [hearts_x, share.step, share.columns, share.shade[0], share.shade[1], capacity, NovaStatus_Health(capacity), oHUD.HealthLowPulse > 0, raised, share.middle, share.band, share.edge, layout.wide_edge, NovaPartyStatus_Whose()],
        raised ? [hearts_x - 34 - share.shade[0] - soft, share.middle - 62 - soft, right_end + 98 + share.shade[0] - hearts_x + 2 * soft, 124 + 2 * soft]
        : [hearts_x - 34 - share.shade[0] - soft, -64 - soft, right_end + 98 + share.shade[0] - hearts_x + 2 * soft, 108 + 9 * tall + 2 * soft], alpha, NovaStatus_PaintHearts, [hearts_x, capacity, share, layout.wide_edge]);
    if (playing && NovaTimer_Here()) {
        var right = hearts_x + min(capacity, share.columns) * share.step - 1;
        var high = ceil(capacity / share.columns) * share.step;
        var top = raised ? share.middle + high / 2 + 2 : 14 + high;
        if (raised && share.band && global.NovaFrameRate > 0 && top > -13) top = 12;
        if (!raised && share.folded && top < 42 && right - share.counters - share.wide < 66) top = 42;
        global.NovaUI.alpha = alpha * NovaStatus_Shown(status.halves[1]);
        status.places[4] = NovaTimer_Draw(right, top, NovaTimer_Elapsed(), layout);
    } else if (array_length(status.places) > 4) array_pop(status.places);
    NovaUI_End();
    status.seen = true;
}

// The row above the picture stands on one shade from edge to edge, which ends softly at the picture. Two of them would lie like clouds over snow, and one that
// begins below the edge of the window like a beam over the sky that is up there behind Link
function NovaStatus_DrawBand(layout, scale, alpha) {
    var ui = global.NovaUI, before = ui.alpha, high = layout.stage_top / scale;
    ui.alpha = alpha;
    NovaUI_Shade(-layout.stage_left / scale, -high - 22, layout.screen_width / scale, high + 6, 22, 0.64, c_black); // black bars stay black
    ui.alpha = before;
}

// `shown` is everything that it depends on, `box` where it lies: [x, y, width, height]. `paint` answers whether something still moves
function NovaStatus_DrawHalf(half, layout, shown, box, alpha, paint, given) {
    alpha *= NovaStatus_Shown(half);
    array_push(shown, layout.stage_left, layout.stage_top, layout.stage_width, layout.stage_height, layout.screen_width, NovaThird_On());
    if (!array_equals(shown, half.shown)) {
        half.shown = shown;
        half.moves = true;
    }
    if (half.moves) {
        global.NovaUI.alpha = alpha;
        half.moves = paint(Status, given);
        half.painted = false;
        return;
    }
    // Its surface has whole pixels of the screen and none beside it
    var scale = global.NovaUI.scale;
    var left = max(0, floor(layout.stage_left + box[0] * scale));
    var top = max(0, floor(layout.stage_top + box[1] * scale));
    if (!half.painted || !surface_exists(half.surface)) {
        var right = min(layout.screen_width, ceil(layout.stage_left + (box[0] + box[2]) * scale));
        var bottom = min(layout.screen_height, ceil(layout.stage_top + (box[1] + box[3]) * scale));
        half.surface = NovaUI_BeginSurface(half.surface, right - left, bottom - top, layout.stage_left - left, layout.stage_top - top, scale);
        paint(Status, given);
        NovaUI_EndSurface();
        half.painted = true;
    }
    NovaUI_DrawSurface(half.surface, (left - layout.stage_left) / scale, (top - layout.stage_top) / scale, alpha);
}

// Where all of it stands, in the units of now: `first` is the left end and `top` the upper edge of the slot. The counters begin at `counters` and take
// `wide` of it, with `gap` between two of them, in one row or `folded` in two. Then the hearts: how far apart, how many in a row, where a row ends, how
// much larger than usual. On a phone they are as large for the eye as on the smallest handheld, where 640 x 480 are nine centimetres wide, if there is
// room. Above the picture two rows of them always have it. All of it makes room for buttons. If the player has put so many there that something would
// lie on something else, it finds other places in its row (NovaStatusMoved.gml), and if there are none it only makes room for those that lie where they
// always do (`around_all`). The size is that of sixteen hearts, so it stays when he gets a new one. Only beside buttons that somebody has put there it is for just as many as
// there are. `from` is where the shade of the first half begins, and `shade` how far that of the hearts goes beside them
function NovaStatus_Share(layout, scale, hearts = 16, around_all = true) {
    var width = layout.stage_width / scale, raised = layout.raised;
    var middle = raised ? (layout.full ? min(NovaStatusMiddle, -layout.above / scale + 26) : NovaStatusMiddle) : 18;
    var usual = width < 300 ? 8.6 : 9.8;
    var seen = min(NovaHeartStep * NovaWindow_Density(), NovaHeartMost * layout.stage_height / 224) / scale;
    if (raised) seen = min(seen, layout.above / scale + middle - 2, -middle - 2);
    var free = NovaStatus_FreeRoom(layout, scale, width, raised, around_all);
    // With square pixels STATUS may stand where the last counter ends on a phone. Then all of it begins a little beside the picture, or the counters stand in two
    // rows where L has become so large that it lies there
    var first = free.first, folded = false;
    if (!raised) {
        first = max(free.least, min(first, free.left - NovaCountersLeft - NovaCountersWidth - 12));
        folded = first + NovaCountersLeft + NovaCountersWidth + 11.9 > free.left;
        if (folded) first = max(free.least, min(free.first, free.left - NovaCountersLeft - NovaCountersFolded - 4));
    }
    var counters = first + NovaCountersLeft + (raised ? NovaStatus_ButtonRoom() : 0), gaps = folded ? 1 : 3, wide = folded ? NovaCountersFolded : NovaCountersWidth;
    var gap = clamp((free.left - counters - wide) / gaps, 4, width < 300 ? 6 : 11);
    // The row above the picture is as high as three rows of hearts, so there six have to stand beside each other
    if (raised) gap = clamp((free.edge - 6 * usual - 8 - counters - wide) / gaps, 4, gap);
    wide += gaps * gap;
    var room = free.edge - max(free.right, counters + wide + 8);
    if (raised) usual = min(usual, room / 6);
    if (around_all && NovaTouch_IsMoved()) {
        var always = NovaStatus_Share(layout, scale, hearts, false);
        seen = always.step;
        if (!raised && (room < 5 * usual - 6 || counters + wide > free.left)) return NovaStatus_ShareMoved(layout, scale, usual, seen, hearts) ?? always;
    } else hearts = 16;
    var rows = NovaStatus_HeartRows(room, usual, seen, clamp(floor(room / usual), 5, 10), hearts);
    return {raised: raised, band: raised && !layout.full, middle: middle, first: first, from: raised ? first - NovaStatusLeft : min(0, first - NovaStatusLeft), top: raised ? middle - 13.5 : 12,
        counters: counters, wide: wide, gap: gap, folded: folded,
        step: rows.step, columns: rows.columns, edge: free.edge, left: undefined, shade: [6, 44], grown: rows.step / usual};
}

// Whether the row above the picture has room for all of it, also between the buttons of a tablet and with a key that has a long name
function NovaStatus_FitsAbove(layout) {
    var scale = NovaStatus_Scale(layout);
    if (layout.above < NovaStatusAbove * scale) return false;
    NovaUI_Begin(layout.stage_left, layout.stage_top, scale);
    var needed = NovaCountersLeft + NovaStatus_ButtonRoom() + NovaCountersWidth + 12;
    NovaUI_End();
    var free = NovaStatus_FreeRoom(layout, scale, layout.stage_width / scale, true);
    return free.left - free.first >= needed && free.edge - max(free.right, free.first + needed + 8) >= 6 * 8.6; // sixteen hearts in three rows at most
}

// What the buttons on a touch screen leave: things begin at `first`, or where there is no other way at `least`, a little beside the picture and never on the
// panel there. The counters end at `left`, the hearts stand between `right` and `edge`. Held across, a phone has STATUS over the middle of the
// picture's upper edge, and L and R may reach over its corners. On a tablet all three lie above the picture. The bag has other sizes for them than the
// game, and nothing moves when it opens. STATUS is away while the panels stand there by themselves (NovaSides_Follow). Those that the player has moved count with `with_moved`
function NovaStatus_FreeRoom(layout, scale, width, raised, with_moved = true) {
    var free = {first: NovaStatusLeft + (raised ? 1.5 : 0), least: NovaStatusLeft, left: width, right: 0, edge: width - NovaStatusLeft}; // in line with the panels below the picture
    if (layout.wide_edge && !raised) {
        var inset = NovaStatusLeft - layout.beside / scale;
        if (layout.stacked_y == undefined && layout.sides == NovaSidesHeight) {
            var panel = NovaSides_PlaceBeside(layout);
            inset += (panel.x + NovaSidesWidth) * panel.scale / scale;
        }
        free.first = inset;
        free.least = inset;
        free.edge = width - inset;
    }
    if (!layout.touch) return free;
    free.least = NovaStatus_Least(layout, scale);
    var from_y = raised ? -NovaStatusAbove : 10, to_y = raised ? 0 : NovaStatusTall;
    for (var button = NovaTouch.A; button <= NovaTouch.Pad; button++) {
        if ((button == NovaTouch.Status && layout.sides != 0 && !NovaThird_On()) || (!with_moved && NovaTouch_IsMoved(button))) continue;
        var left = width, right = 0;
        for (var use = NovaTouchUse.Page; use <= NovaTouchUse.Play; use++) {
            var part = NovaStatus_PartUnder(NovaTouch_Place(button, use), layout, scale, from_y, to_y);
            if (part == undefined) continue;
            var from = part[0], to = part[1];
            if (from > width * 0.75) free.edge = min(free.edge, from - 5);
            else if (to > width * 0.4) {
                left = from - 4;
                right = to + 6;
            } else {
                free.least = max(free.least, to + (raised ? 5 : 2));
                free.first = max(free.first, free.least);
            }
        }
        free.left = min(free.left, left);
        free.right = max(free.right, right);
    }
    return free;
}

// As far to the left as something may begin: a little beside the picture, but never on the panel there
function NovaStatus_Least(layout, scale) {
    var least = max(-10, NovaStatusLeft - layout.beside / scale);
    if (layout.sides != NovaSidesShort && layout.sides != NovaSidesHeight) return least;
    var panel = NovaSides_PlaceBeside(layout);
    return max(least, ((panel.x + NovaSidesWidth) * panel.scale - layout.beside) / scale);
}

// From where to where a button takes some of the row between these heights, or undefined if it does not
function NovaStatus_PartUnder(place, layout, scale, from_y, to_y) {
    if (place == undefined) return undefined;
    var top = (place[1] - layout.stage_top) / scale, from = (place[0] - layout.stage_left) / scale;
    return top > to_y || top + place[3] / scale < from_y ? undefined : [from, from + place[2] / scale];
}

// How many hearts stand in a row, and how far apart. `usual` is as far as on a large screen, where ten have room. If the eye wants them
// larger, ten stand in a row only where they hardly get smaller for it, and otherwise eight: sixteen are the most, two such rows. Before a
// row has fewer than that, all shrink to the usual size, of which `most` have room. If there are only so many `hearts`, two rows of those are enough
function NovaStatus_HeartRows(width, usual, seen, most = 10, hearts = 16) {
    if (seen <= usual) return {step: usual, columns: most};
    var columns = width >= 9.4 * seen ? 10 : clamp(floor(width / usual), 5, max(5, ceil(hearts / 2), min(8, floor(width / seen + 0.01))));
    return {step: max(usual, min(seen, width / min(hearts, columns))), columns: columns};
}

// The hero or an enemy behind one half, or behind the word in the lower corner (NovaPrompt.gml), makes it clear. It comes back a while after
// he has left, so that nothing flickers while somebody walks along its edge
function NovaStatus_LookBehind(status, layout, scale) {
    var across = layout.world_x / scale;
    var down = layout.world_y / scale;
    var bodies = [];
    with (oLink) array_push(bodies, NovaStatus_Body(across, down));
    with (oEnemy) if (CanHurtLink) array_push(bodies, NovaStatus_Body(across, down)); // not one that waits unseen, and no chicken
    var halves = [status.halves[0], status.halves[1], status.corner], places = NovaStatus_InRoom(status.places, layout, scale);
    for (var i = 0; i < 3; i++) {
        var half = halves[i];
        var hides = false;
        for (var j = 0; j < array_length(bodies); j++) hides = hides || NovaStatus_Hides(places, i, bodies[j]);
        half.waits = hides ? 40 : max(0, half.waits - status.passed);
        half.clear = NovaUI_Move(half.motion, half.waits > 0, 12);
    }
}

function NovaStatus_Shown(half) { return 1 - 0.58 * half.clear; }

// Where an instance stands in the picture, in units: [x, y, width, height]. The box with which it touches others is flat, it is higher
function NovaStatus_Body(across, down) {
    var feet = NovaHD_Point((bbox_left + bbox_right) / 2, bbox_bottom);
    var width = bbox_right - bbox_left + 4;
    var height = max(24, bbox_bottom - bbox_top);
    return [(feet[0] - width / 2) * across, (feet[1] - height) * down, width * across, height * down];
}

// Boxes of the display, counted from where the game's picture begins, as those of all that stands in the room are
function NovaStatus_InRoom(boxes, layout, scale) {
    var right = (layout.stage_left - layout.world_left) / scale, low = (layout.stage_top - layout.world_top) / scale, moved = [];
    for (var i = 0; i < array_length(boxes); i++) array_push(moved, [boxes[i][0] + right, boxes[i][1] + low, boxes[i][2], boxes[i][3]]);
    return moved;
}

// Whether one half hides something of a body: the first has two places. A corner that touches the other doesn't count, and in the first
// units of the picture there is nothing to see
function NovaStatus_Hides(places, half, body) {
    // The timer, if present, fades with the hearts.
    var last = half == 1 && array_length(places) > 4 ? 4 : half + 1;
    for (var i = half == 0 ? 0 : half + 1; i <= last; i++) {
        if (half == 1 && i == 3) continue;
        var place = places[i];
        var across = min(body[0] + body[2], place[0] + place[2]) - max(body[0], place[0]);
        var down = min(body[1] + body[3], place[1] + place[3]) - max(body[1], place[1] == 0 ? 10 : place[1]);
        if (across > 0 && down > 0 && across * down > 60) return true;
    }
    return false;
}

// ---- What is there

function NovaStatus_LookForNew(status) {
    var parts = status.parts;
    var items = global.Inventory.ItemData;
    if (parts[NovaStatusPart.Bar] < 1 || parts[NovaStatusPart.Slot] < 1) {
        var needs = NovaStatus_Needs();
        NovaStatus_Come(status, NovaStatusPart.Bar, needs[0]);
        NovaStatus_Come(status, NovaStatusPart.Slot, needs[1]);
    }
    NovaStatus_Come(status, NovaStatusPart.Rupees, items[ItemClass.Rupee].Amount > 0 || NovaPartyStatus_FriendIsRich());
    NovaStatus_Come(status, NovaStatusPart.Bombs, items[ItemClass.Bombs].Amount[0] > 0);
    NovaStatus_Come(status, NovaStatusPart.Arrows, items[ItemClass.Arrows].Amount[0] > 0);
    NovaStatus_Come(status, NovaStatusPart.Keys, items[ItemClass.Key].Amount > 0 || items[ItemClass.MasterKey].Owns[0]);
    status.begun = NovaHD_On();
}

// What he has when the adventure begins is there at once. The flat picture shows none of it, but what he finds there counts too
function NovaStatus_Come(status, index, needed) {
    var part = status.parts[index];
    if (part == 1 || (part == 0 && !needed)) return;
    status.parts[index] = status.begun ? min(1, part + status.passed / 14) : 1;
    status.any = true;
}

// First the others make room for a new part, then it appears
function NovaStatus_Room(part) { return NovaUI_Ease(part * 1.5); }
function NovaStatus_Light(part) { return NovaUI_Ease(part * 1.5 - 0.5); }

// For the bar: magic, or a thing that uses it up. For the slot: whatever can lie in it
function NovaStatus_Needs() {
    var bar = global.Inventory.ItemData[ItemClass.Magic].Amount > 0;
    var slot = false;
    var bags = global.Inventory.Bags;
    for (var i = 0; i < array_length(bags); i++) {
        var slots = bags[i].Slots;
        for (var j = 0; j < array_length(slots); j++) {
            var item_class = slots[j].ItemClass;
            if (item_class == -1) continue;
            if (global.ItemData[item_class].CanEquip) slot = true;
            switch (item_class) {
                case ItemClass.Ring:
                case ItemClass.Powder:
                case ItemClass.Medallion:
                case ItemClass.Cape: bar = true; break;
            }
        }
    }
    return [bar, slot];
}

// What he has had so far, as one number
function NovaStatus_Found() {
    var found = 0;
    for (var i = 0; i < NovaStatusPart.Count; i++) if (oRender.Status.parts[i] > 0) found += 1 << i;
    return found;
}

// Beside the save, for the adventure that goes on later. One without this note may have had everything
function NovaStatus_Keep() {
    ini_open("nova-menu.ini");
    ini_write_real("Found", NovaPlayed_Key(global.UserIndex), NovaStatus_Found());
    ini_close();
}

// What he has had before, if an adventure goes on: from the beginning of a floor, or from a tent
function NovaStatus_Before() {
    if (NovaStairs_Goes()) return global.NovaStairs.goes[$ "found"] ?? NovaStatus_Kept();
    return global.Continue ? NovaStatus_Kept() : 0;
}

function NovaStatus_Kept() {
    ini_open("nova-menu.ini");
    var found = ini_read_real("Found", NovaPlayed_Key(global.UserIndex), (1 << NovaStatusPart.Count) - 1);
    ini_close();
    return found;
}

// ---- Magic, the item in hand, counters

function NovaStatus_Things(status, share) {
    var items = global.Inventory.ItemData;
    var shown = array_concat([share.gap, share.raised, share.folded, share.first, share.from, oHUD.MagicW, items[ItemClass.Rupee].Amount, items[ItemClass.Bombs].Amount[0], items[ItemClass.Arrows].Amount[0], items[ItemClass.Key].Amount,
        Inventory_MaxAmount(ItemClass.Bombs), Inventory_MaxAmount(ItemClass.Arrows), items[ItemClass.MasterKey].Owns[0], NovaStatus_MagicBlinks(status)], status.parts);
    if (share.raised) array_push(shown, share.band, share.middle);
    if (Inventory_ItemIsEquiped) {
        var item = Inventory_EquipedItem;
        array_push(shown, item.ItemClass, item.ItemIndex, item.Amount, NovaUI_GlyphKey(NovaBinding("item")), Known.item_button);
    }
    return shown;
}

// Behind hearts and counters it is a little darker, so that they can be read on anything. The eye behind Link often has a bright sky there, on
// which that would be a stain, so for it the shade is fainter and has no edge
function NovaStatus_Shade(x, y, width, height, alpha) {
    if (NovaThird_On()) NovaUI_Shade(x, y, width, height - 10, 70, 0.5 * alpha);
    else NovaUI_Shade(x, y, width, height, 34, alpha);
}

function NovaStatus_PaintThings(status, share) {
    var parts = status.parts, raised = share.raised, top = share.top;
    var counters = NovaStatus_ReadCounters(status, share.gap);
    var item_x = share.first + 13 * NovaStatus_Room(parts[NovaStatusPart.Bar]);
    var counters_x = item_x + (36 + (raised ? NovaStatus_ButtonWidth() : 0)) * NovaStatus_Room(parts[NovaStatusPart.Slot]);
    var ways = NovaStatus_CounterWays(counters, share.folded), end_x = counters_x + ways[4];
    var any = max(parts[NovaStatusPart.Bar], parts[NovaStatusPart.Slot]);
    for (var i = 0; i < 4; i++) any = max(any, counters[i].part);
    if (raised) {
        status.places[0] = [share.from, share.middle - 18.5, end_x - share.gap - share.from, 33];
        status.places[1] = status.places[0];
        if (!share.band && any > 0) NovaStatus_Shade(share.first - 20, share.middle - 28, end_x + 10 - share.first, 56, 0.42 * NovaUI_Ease(any));
    } else {
        var from = share.from;
        status.places[0] = [from, 0, counters_x - 9 - from, 60];
        status.places[1] = [from, 0, end_x - share.gap - from, share.folded ? 45 : 28];
        NovaStatus_Shade(from - 20, -30, end_x + 10 - from, share.folded ? 76 : 62, 0.42 * NovaUI_Ease(any));
    }
    var alpha = global.NovaUI.alpha;
    global.NovaUI.alpha = alpha * NovaStatus_Light(parts[NovaStatusPart.Bar]);
    var moves = parts[NovaStatusPart.Bar] > 0 && NovaStatus_Magic(status, share.first, top, raised ? 27 : 38);
    global.NovaUI.alpha = alpha * NovaStatus_Light(parts[NovaStatusPart.Slot]);
    moves = (parts[NovaStatusPart.Slot] > 0 && NovaStatus_Item(status, item_x, top, raised)) || moves;
    for (var i = 0; i < 4; i++) {
        global.NovaUI.alpha = alpha * NovaStatus_Light(counters[i].part);
        if (counters[i].part > 0) NovaStatus_Counter(counters[i], counters_x + ways[i], share.middle + (share.folded && i > 1 ? 17 : 0));
        moves = moves || counters[i].moves > 0 || counters[i].goes;
    }
    global.NovaUI.alpha = alpha;
    return moves;
}

// How far from the first each of them stands, and at last how much room all of them take
function NovaStatus_CounterWays(counters, folded) {
    var rooms = [];
    for (var i = 0; i < 4; i++) rooms[i] = counters[i].width * NovaStatus_Room(counters[i].part);
    if (!folded) return [0, rooms[0], rooms[0] + rooms[1], rooms[0] + rooms[1] + rooms[2], rooms[0] + rooms[1] + rooms[2] + rooms[3]];
    var second = max(rooms[0], rooms[2]);
    return [0, second, 0, second, second + max(rooms[1], rooms[3])];
}

// Somebody wants to use what needs more magic than there is: beside the tone for "no" the bar blinks twice, in both views, and once more for whoever
// tries again meanwhile
function NovaStatus_AskMagic() {
    with (oRender) {
        if (!NovaStatus_MagicBlinks(Status)) Status.magic_asked = current_time;
        else if (current_time - Status.magic_asked >= NovaMagicBlink) Status.magic_asked += NovaMagicBlink;
    }
}
function NovaStatus_MagicBlinks(status) { return current_time - status.magic_asked < 2 * NovaMagicBlink; }

// How bright it is now, 0 to 1
function NovaStatus_MagicBlink(status) {
    return NovaStatus_MagicBlinks(status) ? 0.5 - 0.5 * cos(2 * pi * (current_time - status.magic_asked) / NovaMagicBlink) : 0;
}

// A slim glass with a bright frame, so that one sees it when it is empty
function NovaStatus_Magic(status, x, y, height) {
    var passed = status.passed;
    var magic = clamp(oHUD.MagicW / MAGICAMOUNT_MAX, 0, 1);
    if (!status.seen) status.magic = magic;
    if (magic < status.magic - 0.02) status.magic_flash = 1;
    status.magic = abs(magic - status.magic) < 0.005 ? magic : lerp(status.magic, magic, 1 - power(0.8, passed));
    status.magic_flash = max(0, status.magic_flash - passed / 16);
    NovaUI_Glass(NovaGlass.Meter, x - 1, y - 1, 9, height + 2);
    var edge = max(1, round(global.NovaUI.pixels * 0.9)) / global.NovaUI.pixels;
    var tall = (height - 2 * edge) * status.magic;
    var blinks = NovaStatus_MagicBlinks(status);
    if (blinks) {
        var blink = NovaStatus_MagicBlink(status);
        NovaUI_Shade(x, y, 7, height, 9, 0.6 * blink, NovaMagicGreen);
        NovaUI_Fill(x + edge, y + edge, 7 - 2 * edge, height - 2 * edge, NovaMagicGreen, 0.5 * blink, 0.8);
    }
    var moves = status.magic != magic || status.magic_flash > 0 || blinks;
    if (tall <= 0) return moves;
    var top = y + height - edge - tall;
    NovaUI_Shade(x + 1, top, 5, tall, 4, 0.35, NovaMagicGreen);
    NovaUI_Fill(x + edge, top, 7 - 2 * edge, tall, merge_color(NovaMagicGreen, c_white, status.magic_flash * 0.8), 1, 0.8, 0.25);
    NovaUI_Fill(x + edge + 0.8, top + 0.6, 1, max(0, tall - 1.4), c_white, 0.35);
    return moves;
}

// So much further to the right the counters stand above the picture while the button of the item is there. A key with a long name takes more
function NovaStatus_ButtonRoom() { return NovaUI_GlyphWidth(NovaBinding("item"), NovaHint_Size()) + 4; }
function NovaStatus_ButtonWidth() { return Inventory_ItemIsEquiped ? NovaStatus_ButtonRoom() * NovaUI_Ease(Known.item_button) : 0; }

// The item in hand and its button, below it or beside it
function NovaStatus_Item(status, x, y, beside) {
    var size = 27;
    if (!Inventory_ItemIsEquiped) {
        status.item = -1;
        NovaUI_Glass(NovaGlass.Tag, x, y, size, size, 0.5);
        return false;
    }
    var item = Inventory_EquipedItem;
    var object = ObjIndexFromItemClass(item.ItemClass);
    var key = item.ItemClass * 100 + item.ItemIndex;
    if (status.item != key) status.item_new = status.seen ? 0 : 1;
    status.item = key;
    status.item_new = min(1, status.item_new + status.passed / 9);
    var shown = NovaUI_EaseOut(status.item_new);
    NovaUI_Glass(NovaGlass.Tag, x, y, size, size);
    if (object == -1) return false;
    // The game knows how each of them lies in a square of 16 pixels
    var scale = 1.25 * (0.7 + 0.3 * shown);
    var picture = object_get_sprite(object);
    var offset = Inventory_GetPosOffset(picture, item.ItemIndex);
    var counted = NovaStatus_Counted(), hop = counted < 0 ? 0 : NovaStatus_Hop(status.counters[counted]);
    NovaUI_Sprite(picture, item.ItemIndex, x + size / 2 + (offset[0] - 8) * scale, y + size / 2 - 1 + hop + (offset[1] - 8) * scale, scale, shown);
    // On a phone the number grows with the hearts, up to the size of the counters
    var number = clamp(NovaWindow_Density() / global.NovaUI.scale, 0.72, 1), number_x = x + size - 2.5, number_y = y + 23 - 13.2 * number;
    if (counted >= 0) NovaStatus_Number(status.counters[counted], number_x, number_y, number, c_white, 1);
    else if (item.Amount > 1 || global.ItemData[item.ItemClass].Type == ItemType.Inv_Chrg) NovaUI_Text(number_x, number_y, string(item.Amount), number, c_white, 1);
    var binding = NovaBinding("item"), button = NovaHint_Size();
    if (beside) NovaUI_Glyph(binding, x + size + 3, y + size / 2, button, NovaUI_Ease(Known.item_button));
    else NovaUI_Glyph(binding, x + (size - NovaUI_GlyphWidth(binding, button)) / 2, y + size + 3, button, NovaUI_Ease(Known.item_button));
    return status.item_new < 1;
}

// Which of the counters the slot takes over, -1 for none. Of all that can lie there only bombs have one
function NovaStatus_Counted() { return Inventory_ItemIsEquiped && Inventory_EquipedItem.ItemClass == ItemClass.Bombs ? NovaStatusPart.Bombs - NovaStatusPart.Rupees : -1; }

// Rupees, bombs, arrows, keys: how each of them stands now, and how much room it takes
function NovaStatus_ReadCounters(status, gap) {
    var items = global.Inventory.ItemData;
    var master = items[ItemClass.MasterKey].Owns[0];
    var values = [items[ItemClass.Rupee].Amount, items[ItemClass.Bombs].Amount[0], items[ItemClass.Arrows].Amount[0], items[ItemClass.Key].Amount];
    var most = [-1, Inventory_MaxAmount(ItemClass.Bombs), Inventory_MaxAmount(ItemClass.Arrows), -1];
    // From where on a picture has colour, and how wide that is
    var sprites = [sItem_Rupee, sItem_Bombs, sItem_Arrows, master ? sItem_Key_Master : sItem_Key];
    var lefts = [0, 2, 5, master ? 2 : 5];
    var widths = [8, 13, 7, master ? 12 : 7];
    var digits = [4, 2, 2, 1];
    var counted = NovaStatus_Counted();
    for (var i = 0; i < 4; i++) {
        var counter = status.counters[i], come = status.parts[NovaStatusPart.Rupees + i], stays = i != counted;
        // One that has not come yet does not begin to when its first thing goes straight into the slot
        counter.there = status.seen && come == 1 ? clamp(counter.there + (stays ? 1 : -1) * status.passed / 14, 0, 1) : (stays ? 1 : 0);
        counter.goes = counter.there != (stays ? 1 : 0);
        counter.part = min(come, counter.there);
        if (status.seen && values[i] != counter.last) {
            counter.moves = 1;
            counter.up = values[i] > counter.last;
        }
        counter.last = values[i];
        // A new one moves as soon as it can be seen
        if (counter.part >= 0.5 || !stays) counter.moves = max(0, counter.moves - status.passed / (i == 3 ? 22 : 12));
        counter.key = i == 3;
        counter.master = i == 3 && master;
        counter.full = values[i] > 0 && values[i] == most[i];
        counter.sprite = sprites[i];
        counter.frame = i > 0 ? 0 : (counter.moves > 0 ? (current_time div 60) mod 6 : 2);
        counter.left = lefts[i];
        counter.picture = widths[i];
        counter.width = widths[i] + 2.5 + max(digits[i], string_length(string(values[i]))) * 6 + gap;
    }
    return status.counters;
}

function NovaStatus_Counter(counter, x, y) {
    var alpha = counter.last > 0 || counter.master || counter.moves > 0 ? 1 : 0.64;
    // A new key falls to its place, everything else hops
    var hop = NovaStatus_Hop(counter);
    if (counter.key && counter.up) {
        var fall = 1 - counter.moves;
        hop = fall < 0.55 ? -13 * (1 - sqr(fall / 0.55)) : -2.5 * sin((fall - 0.55) / 0.45 * pi);
    }
    NovaUI_Sprite(counter.sprite, counter.frame, x - counter.left + sprite_get_xoffset(counter.sprite), y - 7 + hop + sprite_get_yoffset(counter.sprite), 1, alpha);
    x += counter.picture + 2.5;
    if (counter.master) {
        NovaUI_Sprite(sHUD_Infinite, 0, x + sprite_get_xoffset(sHUD_Infinite), y - 3 + sprite_get_yoffset(sHUD_Infinite), 1, alpha);
        return;
    }
    NovaStatus_Number(counter, x, y - 7.5, 1, merge_color(NovaCream, c_white, counter.moves), 0, alpha);
}

function NovaStatus_Hop(counter) { return -2.2 * sin(counter.moves * pi); }

// Full: not by its colour alone
function NovaStatus_Number(counter, x, y, size, colour, align, alpha = 1) {
    var number = string(counter.last), width = (NovaUI_TextWidth(number) - 1) * size;
    NovaUI_Text(x, y, number, size, counter.full ? NovaKeyWord : colour, align, alpha);
    if (counter.full) NovaUI_Line(x - width * align - 3, y + 15 * size, width + 6, 0.9, NovaKeyWord);
}

// ---- Hearts

function NovaStatus_Health(capacity) { return clamp(LinkHealth - oHUD.AddHealth, 0, capacity); }

// `given` is [x, capacity, NovaStatus_Share, wide_edge]. Empty hearts need a little more shade over the lit scenery at the edges.
function NovaStatus_PaintHearts(status, given) {
    var share = given[2];
    var width = min(given[1], share.columns) * share.step;
    var rows = ceil(given[1] / share.columns), high = rows * share.step, top = share.raised ? share.middle - high / 2 : 12;
    if (share.raised) {
        status.places[2] = [given[0], share.middle - 18.5, width, 35];
        if (!share.band) NovaStatus_Shade(given[0] - share.shade[0], top - 22, share.shade[0] + width + share.shade[1], high + 44, 0.54);
    } else {
        status.places[2] = [given[0], 0, width, 12 + high];
        NovaStatus_Shade(given[0] - share.shade[0], -30, share.shade[0] + width + share.shade[1], 40 + 9 * rows * share.grown, given[3] ? 0.54 : 0.38);
    }
    if (NovaPartyStatus_Whose() >= 0) NovaPartyStatus_Line(given[0] + width - max(width, 43), top - 4.5, max(width, 43), NovaPartyStatus_Whose());
    return NovaStatus_Hearts(status, given[0], top, share.step, given[1], status.passed, share.columns, share.grown);
}

// `status` remembers how each of them stood. The inventory has its own (NovaItems.gml). `grown` is how much larger they are than usual.
// Answers whether something still moves
function NovaStatus_Hearts(status, x, y, step, capacity, passed, columns = 10, grown = 1) {
    var health = NovaStatus_Health(capacity);
    var size = step + 0.9 * grown;
    // The game lets them beat once whenever the warning sounds, every four seconds. In between they do it by themselves, more quietly
    var low = oHUD.HealthLowPulse;
    var few = health > 0 && health < min(4 - global.ChallengeOptions[ChallengeOption.StartingHearts], 2);
    if (few) low = max(low, 0.5 * sqr(max(0, sin(current_time / 300))));
    var moves = few || low > 0;
    while (array_length(status.hearts) < capacity) array_push(status.hearts, {full: 0, shown: 0, flash: 0, gleam: 0});
    NovaUI_BeginHearts(size);
    for (var i = 0; i < capacity; i++) {
        var heart = status.hearts[i];
        var full = NovaUI_Quarters(health - i);
        var heart_x = x + (i mod columns) * step;
        var heart_y = y + (i div columns) * step;
        if (!status.seen) heart.shown = full;
        else if (full < heart.full) {
            heart.flash = 1;
            if (full == 0) array_push(status.pieces, {x: heart_x, y: heart_y, age: 0});
        } else if (full > heart.full && full == 1) heart.gleam = 1;
        heart.full = full;
        heart.shown = heart.shown < full ? min(full, heart.shown + passed * 0.05) : max(full, heart.shown - passed * 0.05);
        heart.flash = max(0, heart.flash - passed / 16);
        heart.gleam = max(0, heart.gleam - passed / 24);
        moves = moves || heart.shown != full || heart.flash > 0 || heart.gleam > 0;
        var more = size * (0.16 * sin(heart.gleam * pi) + (full > 0 ? 0.09 * low : 0));
        NovaUI_DrawHeart(heart_x - more / 2, heart_y - more / 2, size + more, heart.shown, 1, heart.flash * 0.85, max(sin(heart.gleam * pi), full > 0 ? low * 0.9 : 0));
    }
    // Both halves of a broken one fall apart
    for (var i = array_length(status.pieces) - 1; i >= 0; i--) {
        var piece = status.pieces[i];
        piece.age += passed / 26;
        if (piece.age >= 1) {
            array_delete(status.pieces, i, 1);
            continue;
        }
        var fall = (-5 * piece.age + 22 * sqr(piece.age)) * grown;
        for (var side = 0; side < 2; side++) {
            draw_sprite_part_ext(sNovaHeart, 0, side * 24, 0, 24, 48, piece.x + side * size / 2 + (side * 2 - 1) * (0.5 + 5 * piece.age) * grown, piece.y + fall,
                size / 48, size / 48, make_color_rgb(255, 255 * (1 - piece.age), 0), (1 - piece.age) * global.NovaUI.alpha);
        }
    }
    shader_reset();
    return moves || array_length(status.pieces) > 0;
}
