// One clock per device, even when the picture splits. Online, each player has a device of their own.
function NovaTimer_Here() {
    return global.NovaRunTimer && (!NovaParty_IsOn() || beyond_party_now() == max(0, beyond_party_only()));
}

// A pause is only subtracted when it ends, so until then read the best-time clock at the start of the pause.
function NovaTimer_Elapsed() {
    if (global.Time_PlayingTotalEnd > 0) return global.Time_PlayingTotalEnd;
    if (global.Time_PausedStart == -1) return max(0, Time_PlayingTotal());
    return max(0, global.Time_PausedStart - global.Time_PlayingStart - global.Time_PausedTotal + global.Time_PlayingTotalSaved);
}

// Keep the finish screen's hundredths exactly. Fill the places it leaves out at the beginning of a run.
function NovaTimer_Text(elapsed) {
    var text = Time_Str(elapsed);
    var missing = 8 - string_length(text);
    return missing > 0 ? string_copy("00:00", 1, missing) + text : text;
}

// Draw after the hearts, outside their cached picture. All digits have the same room and the point stays put even at the turn of an hour.
// A button moved under the hearts leaves the clock just below that button. Return the box so things in the room can make way for it.
function NovaTimer_Draw(right, top, elapsed, layout = undefined) {
    var text = NovaTimer_Text(elapsed), count = string_length(text) - 3;
    var cell = NovaPace_Cell(1), width = (count + 2.25) * cell;
    var size = min(1, 80 / width), left = right - width * size;
    if (layout != undefined && NovaTouch_There()) {
        for (var button = NovaTouch.A; button <= NovaTouch.Pad; button++) {
            var place = NovaTouch_Place(button, NovaTouchUse.Play);
            var part = NovaStatus_PartUnder(place, layout, global.NovaUI.scale, top, top + 13);
            if (part != undefined && part[1] > left && part[0] < right) top = (place[1] + place[3] - layout.stage_top) / global.NovaUI.scale + 2;
        }
    }
    NovaUI_Shade(left, top, width * size, 13 * size, 6, 0.6, c_black);
    NovaPace_DrawDigits(right - 2.25 * cell * size, top + 2 * size, string_copy(text, 1, count), cell * size, size);
    NovaPace_DrawDigits(right, top + 4 * size, string_copy(text, count + 1, 3), cell * size * 0.75, size * 0.75, NovaGold);
    return [left, top, width * size, 13 * size];
}

function NovaTimer_DrawSample(x, y, width, height) {
    NovaOptions_DrawModel("run_timer", x, y, width, height);
    NovaUI_Hearts(x + width - 48, y + 8, 4, 4, 10, 10);
    if (global.NovaRunTimer) NovaTimer_Draw(x + width - 8, y + 20, 743930000);
}
