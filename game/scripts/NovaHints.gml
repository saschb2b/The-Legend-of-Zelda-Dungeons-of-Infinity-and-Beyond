// What the buttons do, in one look everywhere: a word and its button on a strip of dark glass, at things and people, in the lower right corner
// of the picture and of every page. All of it has whole pixels of the screen, so that every stroke of a letter is as wide as the next one, and
// all pictures of buttons have one size.
//
// A hint is one word and one button, and a strip has three of them at most. Its picture alone says how to press it. What the cross does can be
// seen from what it moves, and what else has to be explained belongs into the help of a page.
//
// A hint is {binding, label}, and if it needs them
//   reserve     the longest label it can have there, so that the others stay where they are when it changes
//   price       what the thing costs whose name the label is (NovaPrices_Of)
//   pressed     whether a stick is down now that shows by moving how it is pressed (NovaUI_DrawGlyph)
//
//   NovaHint_DrawStrip(…)      several hints on one strip, with the middle of its right end at a place of the page
//   NovaHint_DrawAlone(…)      one of them without a strip, on something that has a ground of its own
//   NovaHint_Size()            of the picture of a button, for NovaUI_Glyph

#macro NovaHintHeight 18
#macro NovaHintEdge 6    // from the end of the strip to the first word
#macro NovaHintApart 7   // from a button to the next word
#macro NovaHintRight 375 // where the strip of a page ends, below the edge of its panels,
#macro NovaHintMiddle 241

// How many of them a unit of a page has (NovaUI_BeginOver)
function NovaHint_Unit() {
    var part = NovaTouch_Part();
    return min(part[2] / 400, part[3] / 300);
}

// And one of a letter: the letters are as large as those of the pages, but whole
function NovaHint_Pixels() { return max(1, round(NovaHint_Unit() * 0.95)); }

// Beside letters of so many pixels, in the units of now. On the smallest displays, where they have one, it is higher than they are, because
// the letter in it is much smaller
function NovaHint_Size(pixels = NovaHint_Pixels()) { return max(16 * pixels, 21 * min(1, pixels)) / global.NovaUI.pixels; }

// The same place over the game: [x, y] in its units, of which its picture has so many
function NovaHint_Corner(width, height) { return [width * NovaHintRight / 400, height * (NovaHintMiddle + 38) / 300]; }

// Whether the controller in use has that button at all. Small ones have no sticks, and neither have many handhelds
function NovaHint_CanPress(binding) { return NovaGlyph(binding) < 0 || NovaPad_Has(binding.__value); }

// ---- One of them, in units of a pixel of its letters (NovaUI_BeginPixels)

function NovaHint_Width(hint, label = undefined) {
    label = label ?? hint.label;
    var width = NovaUI_GlyphWidth(hint.binding, NovaHint_Size(global.NovaUI.pixels)) + (label == "" ? 0 : NovaUI_TextWidth(label) + 2);
    if (hint[$ "price"] != undefined) width += NovaPrices_Width(hint.price, 1) + 5;
    return width;
}

// y is the middle
function NovaHint_Draw(x, y, hint, colour = NovaCream, alpha = 1) {
    var price = hint[$ "price"];
    if (hint.label != "") x = NovaUI_Text(x, y - 7.5, hint.label, 1, price == undefined ? colour : NovaGold, 0, alpha) + 2;
    if (price != undefined) {
        NovaPrices_DrawPrice(x + 3, y, price, 1, alpha);
        x += NovaPrices_Width(price, 1) + 5;
    }
    NovaUI_Glyph(hint.binding, x, y, NovaHint_Size(global.NovaUI.pixels), alpha, hint[$ "pressed"]);
}

function NovaHint_StripWidth(hints) {
    var width = NovaHintEdge + 4 + (array_length(hints) - 1) * NovaHintApart;
    for (var i = 0; i < array_length(hints); i++) width += NovaHint_Width(hints[i], hints[i][$ "reserve"] ?? hints[i].label);
    return width;
}

// ---- On a strip

// In pixels of the screen, where one of a letter has so many of them
function NovaHint_StripPixels(hints, pixels) {
    NovaUI_BeginPixels(0, 0, pixels);
    var width = NovaHint_StripWidth(hints);
    NovaUI_End();
    return width * pixels;
}

// How many one of a letter has where the strip gets so much room. Only between the buttons of a phone it can be too little, and its display is
// so dense that nobody sees a part of a pixel
function NovaHint_Fit(hints, room) {
    var pixels = NovaHint_Pixels();
    return pixels * min(1, room / NovaHint_StripPixels(hints, pixels));
}

// [width, height] in the units of now, where there is room enough
function NovaHint_StripSize(hints) {
    var pixels = NovaHint_Pixels(), unit = global.NovaUI.pixels;
    return [NovaHint_StripPixels(hints, pixels) / unit, NovaHintHeight * pixels / unit];
}

// (x, y) and `available`, the room to the left of it, are in the units of now. Answers how much of it the strip takes. The words can come and
// go on it by themselves. On a page a tap on one of them does the same as its button. `apart`: another one stands so far below it
function NovaHint_DrawStrip(hints, x, y, available = 10000, words = 1, on_page = false, apart = 10000) {
    if (array_length(hints) == 0) return 0;
    var unit = global.NovaUI.pixels;
    var pixels = NovaHint_Fit(hints, available * unit);
    NovaUI_BeginPixels(x, y, pixels);
    var width = NovaHint_StripWidth(hints);
    NovaUI_Glass(NovaGlass.Tag, -width, -NovaHintHeight / 2, width, NovaHintHeight);
    var left = NovaHintEdge - width;
    var edges = NovaHint_Edges(hints, width), reach = NovaHint_Reach(apart * unit / pixels);
    for (var i = 0; i < array_length(hints); i++) {
        var most = NovaHint_Width(hints[i], hints[i][$ "reserve"] ?? hints[i].label);
        var press = on_page ? NovaTap_Hint(hints[i], edges[i], reach[0], edges[i + 1] - edges[i], reach[1]) : NovaPress.None;
        if (press == NovaPress.Down) NovaUI_Fill(left - 3, 2 - NovaHintHeight / 2, most + 6, NovaHintHeight - 4, NovaGold, 0.35, 2);
        NovaHint_Draw(left + most - NovaHint_Width(hints[i]), 0, hints[i], NovaCream, words);
        left += most + NovaHintApart;
    }
    NovaUI_End();
    return width * pixels / unit;
}

// For a finger: where the first of them begins on a strip that is so wide and ends at 0, and where each of them ends
function NovaHint_Edges(hints, width) {
    var edges = [NovaHintEdge - width - NovaHintApart / 2];
    for (var i = 0; i < array_length(hints); i++) array_push(edges, edges[i] + NovaHint_Width(hints[i], hints[i][$ "reserve"] ?? hints[i].label) + NovaHintApart);
    return NovaPress_Widen(edges, NovaPress_Wide(NovaMenu_Finger()));
}

// [top, height] of that. There is more of it below the strip, because the answers of a message end right above it
function NovaHint_Reach(apart) { return [-NovaHintHeight / 2 - 3, min(max(30, NovaMenu_Finger()), apart)]; }

// ---- On something else

// Its right end is at (x, y). So nothing of it moves when the picture of the button is a wider one
function NovaHint_DrawAlone(hint, x, y, colour = NovaCream, alpha = 1) {
    NovaUI_BeginPixels(x, y, NovaHint_Pixels());
    NovaHint_Draw(-NovaHint_Width(hint), 0, hint, colour, alpha);
    NovaUI_End();
}

// In the units of now
function NovaHint_AloneWidth(hint) {
    NovaUI_BeginPixels(0, 0, NovaHint_Pixels());
    var width = NovaHint_Width(hint) * global.NovaUI.pixels;
    NovaUI_End();
    return width / global.NovaUI.pixels;
}
