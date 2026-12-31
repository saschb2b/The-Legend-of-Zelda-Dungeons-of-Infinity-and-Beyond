// What the buttons do, in one look everywhere: a button, and behind it a word. They stand in no box, there is only a breath of shade behind them. In the room, at things and people and in
// the lower right corner of the picture, they are small and have smooth letters (NovaUI_BeginWorld). On a page they have the letters of that, in whole pixels of the screen,
// so that every stroke is as wide as the next one. All pictures of buttons of a strip have one size.
//
// A hint is one word and one button, and a strip has three of them at most. Its picture alone says how to press it. What the cross does can be
// seen from what it moves, and what else has to be explained belongs into the help of a page.
//
// A hint is {binding, label}, and if it needs them
//   reserve     the longest label it can have there, so that the others stay where they are when it changes
//   notice      the unread version beside Updates
//   price       what the thing costs whose name the label is (NovaPrices_Of)
//   pressed     whether a stick is down now that shows by moving how it is pressed (NovaUI_DrawGlyph)
//   also        the buttons of others for whom it is there as well, as [whose, binding] (NovaPartyWords_Buttons)
//   who         the friend whom it is about: his stones stand behind the word
//
//   NovaHint_DrawStrip(…)      several hints on one strip, with the middle of its right end at a place of the page
//   NovaHint_DrawAlone(…)      one of them without a strip, on something that has a ground of its own
//   NovaHint_Size()            of the picture of a button, for NovaUI_Glyph

#macro NovaHintHeight 18
#macro NovaHintEdge 6    // from the end of the strip to the first button
#macro NovaHintBeside 3  // from a button to its word
#macro NovaHintApart 7   // from a word to the next button
#macro NovaHintAlso 1.5  // from a button to that of somebody else for the same
#macro NovaHintStones 20 // of a friend, behind a word
#macro NovaHintRight 375 // where the strip of a page ends, below the edge of its panels,
#macro NovaHintMiddle 241
#macro NovaHintSmall 0.6 // in the room one of a letter has so much of a unit of a page: capitals are 2.2 % as high as a window of 4:3
#macro NovaHintLeast 14  // pixels of the screen that a capital has at least

// How many of them a unit of a page has (NovaUI_BeginOver)
function NovaHint_Unit() {
    var part = NovaTouch_Part();
    return min(part[2] / 400, part[3] / 300);
}

// And one of a letter: on a page the letters are as large as its own, but whole. In the room they are whole from two on. A phone is too dense for anybody to see that, and what is as small
// as on a television could not be read there
function NovaHint_Pixels() {
    if (global.NovaUI.lettering != NovaLettering.World) return max(1, round(NovaHint_Unit() * 0.95));
    var density = NovaWindow_Density(), pixels = max(NovaHint_Unit() * NovaHintSmall, NovaHintLeast / 11, density * 0.8);
    return pixels < 1.75 || density >= 2 ? pixels : round(pixels);
}

// The size for NovaUI_Text with which other words are as large as those of a hint there
function NovaHint_LetterSize() { return NovaHint_Pixels() / global.NovaUI.pixels; }

// Beside letters of so many pixels, in the units of now. On the smallest displays, where they have one, it is higher than they are, because
// the letter in it is much smaller
function NovaHint_Size(pixels = NovaHint_Pixels()) { return max(16 * pixels, 21 * min(1, pixels)) / global.NovaUI.pixels; }

// The same place over the game: [x, y] in its units, of which its picture has so many
function NovaHint_Corner(width, height) { return [width * NovaHintRight / 400, height * (NovaHintMiddle + 38) / 300]; }

// Whether the controller in use has that button at all. Small ones have no sticks, and neither have many handhelds
function NovaHint_CanPress(binding) { return NovaGlyph(binding) < 0 || NovaPad_Has(binding.__value); }

// ---- One of them, in units of a pixel of its letters (NovaUI_BeginPixels)

// The cost or other mark after the words. In Hebrew it stands to their left.
function NovaHint_MarkWidth(hint) {
    var width = 0, price = hint[$ "price"];
    if (hint[$ "notice"] != undefined) width += 11 + NovaUI_TextWidth(hint.notice);
    if ((hint[$ "heart"] ?? 0) > 0) width += 17;
    if (hint[$ "who"] != undefined) width += NovaHintStones;
    return price == undefined ? width : width + 5 + NovaPrices_Width(price, 1);
}

function NovaHint_Width(hint, label = undefined) {
    label = label ?? hint.label;
    var width = NovaUI_GlyphWidth(hint.binding, NovaHint_Size(global.NovaUI.pixels));
    if (label != "") width += NovaHintBeside + NovaUI_TextWidth(label);
    var also = hint[$ "also"] ?? [];
    for (var i = 0; i < array_length(also); i++) {
        var before = beyond_party_turn(also[i][0]);
        width += NovaHintAlso + NovaUI_GlyphWidth(also[i][1], NovaHint_Size(global.NovaUI.pixels));
        beyond_party_turn(before);
    }
    return width + NovaHint_MarkWidth(hint);
}

// The button first, as one looks for it, then what it does. y is the middle. `words`: these come and go beside a button that stays
function NovaHint_Draw(x, y, hint, colour = NovaCream, alpha = 1, words = 1) {
    var size = NovaHint_Size(global.NovaUI.pixels), price = hint[$ "price"];
    var left = x, rtl = beyond_right_to_left(hint.label);
    if (rtl) x += NovaHint_MarkWidth(hint) + NovaUI_TextWidth(hint.label) + NovaHintBeside;
    var edge = x;
    if (global.NovaUI.ink == undefined) NovaHint_ShadeButton(x, y, size, NovaUI_GlyphWidth(hint.binding, size), alpha);
    x += NovaUI_Glyph(hint.binding, x, y, size, alpha, hint[$ "pressed"]);
    var also = hint[$ "also"] ?? [];
    for (var i = 0; i < array_length(also); i++) {
        var before = beyond_party_turn(also[i][0]);
        x += NovaHintAlso;
        if (global.NovaUI.ink == undefined) NovaHint_ShadeButton(x, y, size, NovaUI_GlyphWidth(also[i][1], size), alpha);
        x += NovaUI_Glyph(also[i][1], x, y, size, alpha);
        beyond_party_turn(before);
    }
    if (rtl) {
        NovaUI_Text(edge - NovaHintBeside, y - 7.5, hint.label, 1, price == undefined ? colour : NovaGold, 1, alpha * words);
        x = left;
    } else if (hint.label != "") x = NovaUI_Text(x + NovaHintBeside, y - 7.5, hint.label, 1, price == undefined ? colour : NovaGold, 0, alpha * words);
    else x += NovaHintBeside;
    if (hint[$ "notice"] != undefined) {
        NovaUI_Fill(x + 3 + (rtl ? NovaUI_TextWidth(hint.notice) : 0), y - 2, 4, 4, NovaGold, alpha * words, 1.5);
        NovaUI_Text(rtl ? x : x + 11, y - 7.5, hint.notice, 1, NovaGold, 0, alpha * words);
    }
    if ((hint[$ "heart"] ?? 0) > 0) NovaUI_Heart(rtl ? x : x + 4, y - 6.5, 13, hint.heart, alpha * words);
    if (price != undefined) NovaPrices_DrawPrice(rtl ? x : x + 5, y, price, 1, alpha * words);
    if (hint[$ "who"] != undefined) NovaPartyStatus_Stones(x + NovaHintStones / 2 + (rtl ? -2 : 2), y + (hint.who > 1 ? 3.5 : 0), hint.who, alpha * words);
}

// The letter is a hole in the picture of a button, and light ground would shine through it
function NovaHint_ShadeButton(x, y, size, width, alpha) {
    NovaUI_Shade(x + size / 2 - 0.5, y - 0.5, width - size + 1, 1, size * 0.78, 0.5 * alpha);
    NovaUI_Shade(x + size * 0.3, y - size * 0.2, width - size * 0.6, size * 0.4, size * 0.22, 0.85 * alpha);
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
function NovaHint_Fit(hints, room, least = 0) {
    var pixels = max(least, NovaHint_Pixels());
    return pixels * min(1, room / NovaHint_StripPixels(hints, pixels));
}

// [width, height] in the units of now, where there is room enough
function NovaHint_StripSize(hints) {
    var pixels = NovaHint_Pixels(), unit = global.NovaUI.pixels;
    return [NovaHint_StripPixels(hints, pixels) / unit, NovaHintHeight * pixels / unit];
}

// (x, y) and `available`, the room to the left of it, are in the units of now. Answers how much of it the strip takes. The words can come and
// go on it by themselves. On a page a tap on one of them does the same as its button. `apart`: another one stands so far below it
function NovaHint_DrawStrip(hints, x, y, available = 10000, words = 1, on_page = false, apart = 10000, least = 0) {
    if (array_length(hints) == 0 || NovaClose_Covers()) return 0; // that question has a strip of its own in this place
    var unit = global.NovaUI.pixels;
    var pixels = NovaHint_Fit(hints, available * unit, least);
    NovaUI_BeginPixels(x, y, pixels);
    var width = NovaHint_StripWidth(hints);
    var left = NovaHintEdge - width;
    NovaUI_Breath(left, 0, width - NovaHintEdge - 4);
    var edges = NovaHint_Edges(hints, width), reach = NovaHint_Reach(apart * unit / pixels);
    for (var i = 0; i < array_length(hints); i++) {
        var most = NovaHint_Width(hints[i], hints[i][$ "reserve"] ?? hints[i].label);
        var press = on_page ? NovaTap_Hint(hints[i], edges[i], reach[0], edges[i + 1] - edges[i], reach[1]) : NovaPress.None;
        if (press == NovaPress.Down) NovaUI_Fill(left - 3, 2 - NovaHintHeight / 2, most + 6, NovaHintHeight - 4, NovaGold, 0.35, 2);
        NovaHint_Draw(left, 0, hints[i], NovaCream, 1, words);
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

// Its right end is at (x, y). So nothing of it moves when the picture of the button is a wider one. Its letters get smaller where the word of another language
// has too little `room`
function NovaHint_DrawAlone(hint, x, y, colour = NovaCream, alpha = 1, room = 10000) {
    NovaUI_BeginPixels(x, y, NovaHint_Pixels() * min(1, room / NovaHint_AloneWidth(hint)));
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

// The invitation names the button of the other controller, even while the first one plays with the keys.
function NovaHint_Join(slot) {
    var binding = slot == NovaPartyKeys ? input_binding_key(vk_enter) : {__type: "gamepad button", __value: gp_start, nova_join: slot};
    return {binding: binding, label: Say("together.hint.join")};
}
