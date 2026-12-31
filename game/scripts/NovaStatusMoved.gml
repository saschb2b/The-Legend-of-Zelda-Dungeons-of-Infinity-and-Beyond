// Hearts, the thing in hand and the counters on a touch screen where the player has put buttons onto their row (NovaStatus.gml, NovaTouchPage.gml).
//
// The hearts are what nobody may lose from sight. So they go along the row to where five of them have room beside each other, and change places with the rest if that
// helps. The rest takes what is left. If it has to lie under a button, then rather under one that somebody has put there. One sees it through that (NovaTouch_LookBehind).
// Where not even the hearts have room, all of it stays where it is without such buttons.

#macro NovaStatusApart 4  // from a button

// What NovaStatus_Share says then, or undefined. `usual` and `seen` are how far apart so many hearts stand. It is only found anew when something has moved
function NovaStatus_ShareMoved(layout, scale, usual, seen, hearts) {
    var width = layout.stage_width / scale, till = width - NovaStatusLeft, least = NovaStatus_Least(layout, scale), kept = Status.moved;
    var asked = array_concat(NovaStatus_Taken(layout, scale), [least, till, usual, global.NovaTouchWish.way]);
    if (!array_equals(asked, kept.asked)) {
        kept.asked = asked;
        kept.found = undefined;
        // If need be they stand beside the ring of the stick, where the thumb may bring it now and then
        for (var at_rest = 0; at_rest < 2 && kept.found == undefined; at_rest++) {
            kept.taken = NovaStatus_Taken(layout, scale, at_rest);
            kept.found = NovaStatus_FindRooms(kept.taken, least, till, 5 * usual);
        }
    }
    var found = kept.found, taken = kept.taken;
    if (found == undefined) return undefined;
    var first = found.first, folded = found.folded, counters = first + NovaCountersLeft, gaps = folded ? 1 : 3, wide = folded ? NovaCountersFolded : NovaCountersWidth;
    // The counters stand as far apart as always if ten hearts in a row don't need that room
    var last = found.first + NovaStatus_Wide(folded), free = found.is_left ? till : found.till - 10 * usual - 8;
    for (var i = 0; i < array_length(taken); i += 3) if (taken[i] >= last) free = min(free, taken[i]);
    var gap = clamp((free - counters - wide) / gaps, 4, width < 300 ? 6 : 11);
    wide += gaps * gap;
    var room = found.is_left ? min(found.till, first - 8) - found.from : found.till - max(found.from, counters + wide + 8);
    var rows = NovaStatus_HeartRows(room, usual, seen, clamp(floor(room / usual), 5, 10), hearts);
    return {raised: false, band: false, middle: 18, first: first, from: max(0, first - NovaStatusLeft), top: 12, counters: counters, wide: wide, gap: gap, folded: folded, step: rows.step, columns: rows.columns,
        edge: found.till, left: found.is_left ? found.from : undefined, shade: found.is_left ? [34, -20] : [6, found.till == till ? 44 : 6], grown: rows.step / usual};
}

// From the bar to the last counter, as near to each other as they can be
function NovaStatus_Wide(folded) { return NovaCountersLeft + (folded ? NovaCountersFolded + 4 : NovaCountersWidth + 12); }

// Which parts of the row belong to buttons: from where to where, and whether somebody has put that one there. A button has more than one place, and nothing moves when a page opens.
// `at_rest`: only what one sees of them while nobody touches them
function NovaStatus_Taken(layout, scale, at_rest = false) {
    var taken = [];
    for (var button = NovaTouch.A; button <= NovaTouch.Pad; button++) {
        if (button == NovaTouch.Status && layout.sides != 0) continue;
        for (var use = NovaTouchUse.Page; use <= NovaTouchUse.Play; use++) {
            var part = NovaStatus_PartUnder(at_rest ? NovaTouch_Seen(button, use) : NovaTouch_Place(button, use), layout, scale, 10, NovaStatusTall);
            if (part != undefined) array_push(taken, part[0] - NovaStatusApart, part[1] + NovaStatusApart, use == NovaTouchUse.Play && NovaTouch_IsMoved(button));
        }
    }
    return taken;
}

// How bad it is to lie in this part of the row: 0 if it is free, 1 under a button that somebody has put there, and 4 under one that lies where it always does
function NovaStatus_Under(taken, from, till) {
    var under = 0;
    for (var i = 0; i < array_length(taken); i += 3) if (taken[i] < till && taken[i + 1] > from) under = max(under, taken[i + 2] ? 1 : 4);
    return under;
}

// The free part of the row for the hearts, `from` and `till`, whether they stand at its left end (`is_left`), and where the rest begins (`first`), all with the least that is
// not as always. `least` is as far to the left as something may begin, and `across` what five hearts need
function NovaStatus_FindRooms(taken, least, till, across) {
    var best = undefined, fewest = infinity, begins = max(NovaStatusLeft, least);
    for (var i = -3; i < array_length(taken); i += 3) {
        // From the beginning or from the end of a button on to the next one
        var from = i < 0 ? begins : taken[i + 1], ends = till;
        if (from < begins) continue;
        for (var k = 0; k < array_length(taken); k += 3) if (taken[k + 1] > from) ends = min(ends, taken[k]);
        if (ends - from < across) continue;
        for (var way = 0; way < 4; way++) {
            var is_left = way >= 2, folded = way mod 2 == 1, wide = NovaStatus_Wide(folded);
            var first = NovaStatus_FindFirst(taken, is_left ? from + across + 8 : least, (is_left ? till : ends - across - 8) - wide, wide, is_left);
            if (first == undefined) continue;
            var bad = 2 * is_left + folded + 4 * NovaStatus_Hidden(taken, first, wide) + (is_left ? from - begins : till - ends) / 1000;
            if (bad >= fewest) continue;
            fewest = bad;
            best = {from: from, till: ends, is_left: is_left, first: first, folded: folded};
        }
    }
    return best;
}

// The same for all that begins there. The bar and the thing in hand count twice as much as the counters
function NovaStatus_Hidden(taken, first, wide) {
    return 2 * NovaStatus_Under(taken, first, first + NovaCountersLeft - 9) + NovaStatus_Under(taken, first + NovaCountersLeft, first + wide);
}

// Where the bar, the thing in hand and the counters begin between `least` and `most`: where the least of them is hidden, and there as near to their corner as they can, the left
// or the right one
function NovaStatus_FindFirst(taken, least, most, wide, is_right) {
    if (least > most) return undefined;
    var places = [least, most, clamp(NovaStatusLeft, least, most)], best = undefined, fewest = infinity;
    for (var i = 0; i < array_length(taken); i += 3) array_push(places, taken[i] - wide, taken[i + 1]);
    for (var i = 0; i < array_length(places); i++) {
        var first = places[i];
        if (first < least || first > most) continue;
        var bad = NovaStatus_Hidden(taken, first, wide) + (is_right ? most - first : abs(first - NovaStatusLeft)) / 1000;
        if (bad >= fewest) continue;
        fewest = bad;
        best = first;
    }
    return best;
}

// The left end of so many hearts. They end where their part of the row does, or begin where it begins
function NovaStatus_HeartsLeft(share, hearts) { return share.left ?? (share.edge - min(hearts, share.columns) * share.step); }
