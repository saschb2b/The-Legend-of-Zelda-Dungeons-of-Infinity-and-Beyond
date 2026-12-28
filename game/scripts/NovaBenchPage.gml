// What the benchmark has found (NovaBench.gml): how many pictures a second there were over all and in the slowest hundredth, how long the device needs for
// one, a line for every place, what that means, and what it was measured on. The numbers and the sentence come from the program
// (library/benchmark.h). These are functions of oMenu.
//
// A button sets what would be better, another one begins the journey again. The same is in log.txt, for devices that cannot copy it.

#macro NovaBenchPage_Wide 104  // a button

global.NovaBenchTold = {notice: "", notice_time: 0, set: -1};  // what a button has just done

// Its buttons. What is better goes first
function NovaBenchPage_Buttons(result) {
    var better = result.better, told = global.NovaBenchTold;
    var again = Say("options.benchmark.again");
    if (better < 0 || told.set == better) return [again];
    return [better == 0 ? Say("options.benchmark.use_flat") : Say("options.benchmark.use", {quality: NovaOption_Info("hd2d_quality").names[better]}), again];
}

function NovaBenchPage_Step(close) {
    var result = beyond_bench_result();
    if (close || result == undefined) return false;
    var count = array_length(NovaBenchPage_Buttons(result)), way = NovaWay(true), turn = way.x + way.y;
    Focus = min(Focus, count - 1);
    if (turn != 0 && count > 1) {
        Focus = (Focus + turn + count) mod count;
        audio_play_sound(Sound_Text, 1, false);
    }
    if (NovaPage_Pressed("item") && result.copies) {
        var copied = beyond_bench_copy();
        NovaRemap_Notice(global.NovaBenchTold, copied ? Say("options.device.notice.copied") : Say("options.device.notice.failed"));
        audio_play_sound(copied ? Sound_TextDone : Sound_Error, 1, false);
    }
    if (!NovaConfirmPressed()) return true;
    audio_play_sound(Sound_TextDone, 1, false);
    input_clear_momentary(true);
    if (Focus == count - 1) {
        global.NovaBenchTold = {notice: "", notice_time: 0, set: -1};
        NovaBench_Begin();
        return true;
    }
    if (result.better == 0) NovaOption_Set("hd2d", 0);
    else NovaOption_Set("hd2d_quality", result.better);
    global.NovaBenchTold = {notice: "", notice_time: 0, set: result.better};
    Focus = 0;
    return true;
}

// 59.9 is as good as 60
function NovaBenchPage_Speed(speed) { return speed < 9.95 ? NovaWords_Decimal(speed) : string(round(speed)); }
function NovaBenchPage_Time(milliseconds) { return milliseconds < 9.95 ? NovaWords_Decimal(milliseconds) + " ms" : (milliseconds < 999.5 ? string(round(milliseconds)) + " ms" : NovaWords_Decimal(milliseconds / 1000) + " s"); }

// So high are its buttons. On the glass of a phone a finger needs more
function NovaBenchPage_High() { return max(18, NovaMenu_Finger() - 7); }

// The lower panel is as high as the lines about the device need it, and the upper ones have the rest
function NovaBenchPage_Draw() {
    var result = beyond_bench_result();
    NovaMenu_Heading([Say("menus.options"), Say("options.benchmark")]);
    if (result == undefined) return;
    var top = 4, bottom = 219, lines = NovaDevice_Wrap(result.device, 322), low = 38 + NovaBenchPage_High() + NovaDevice_Height(lines), high = bottom - top - 6 - low;
    NovaBenchPage_DrawWhole(result, 25, top, 108, high);
    NovaBenchPage_DrawPlaces(result.places, 139, top, 236, high);
    NovaBenchPage_DrawVerdict(result, lines, 25, bottom - low, 350, low);
    var hints = [NovaHint_Select()];
    if (result.copies) array_insert(hints, 0, NovaHint_Item(Say("options.hint.copy")));
    NovaMenu_Hints(hints);
}

function NovaBenchPage_DrawWhole(result, x, y, width, height) {
    var middle = x + width / 2, part = height / 130;
    NovaUI_Panel(x, y, width, height);
    NovaUI_Heading(middle, y + 10 * part, NovaBenchPage_Speed(result.rate), 40, 0.5);
    NovaUI_Text(middle, y + 47 * part, Say("options.benchmark.pictures_a_second"), 0.85, NovaCream, 0.5);
    NovaUI_Line(x + 14, y + 69 * part, width - 28, 0.8, NovaGold);
    NovaBenchPage_DrawPair(x, y + 77 * part, NovaBenchPage_Speed(result.slowest), Say("options.benchmark.slowest"));
    if (result.drawing > 0) NovaBenchPage_DrawPair(x, y + 103 * part, NovaBenchPage_Time(result.drawing), Say("options.benchmark.to_draw"));
}

function NovaBenchPage_DrawPair(x, y, number, words) {
    var lines = NovaUI_Lines(words, 53, 0.8), is_high = array_length(lines) > 1;
    NovaUI_Text(x + 46, y + (is_high ? 3 : 0), number, 1, NovaGold, 1);
    NovaUI_Text(x + 51, y + (is_high ? -1 : 1), lines[0], 0.8, NovaQuiet);
    if (is_high) NovaUI_Text(x + 51, y + 8.5, lines[1], 0.8, NovaQuiet);
}

function NovaBenchPage_DrawPlaces(places, x, y, width, height) {
    var count = array_length(places), step = (height - 20) / count, right = x + width - 9, bar = x + 105, long = 62;
    NovaUI_Panel(x, y, width, height);
    NovaUI_Text(bar + long + 24, y + 3, Say("options.benchmark.a_second"), 0.8, NovaQuiet, 1);
    NovaUI_Text(right, y + 3, Say("options.benchmark.longest"), 0.8, NovaQuiet, 1);
    for (var i = 0; i < count; i++) {
        var place = places[i], line = y + 15 + i * step;
        NovaUI_Text(x + 10, line, place.name, NovaUI_Fitting(place.name, 91, 0.88), NovaCream);
        NovaUI_Bar(bar, line + 5, long, 5, place.rate / 60, NovaBenchPage_Colour(place.rate));
        NovaUI_Text(bar + long + 24, line, NovaBenchPage_Speed(place.rate), 0.88, NovaWhite, 1);
        NovaUI_Text(right, line, NovaBenchPage_Time(place.longest), 0.88, NovaQuiet, 1);
    }
}

// Gold is right, and the less there is the more it glows
function NovaBenchPage_Colour(speed) { return merge_color(NovaKeyWord, NovaGold, clamp((speed - 30) / 27, 0, 1)); }

function NovaBenchPage_DrawVerdict(result, lines, x, y, width, height) {
    var told = global.NovaBenchTold, text = result.verdict;
    if (told.set >= 0 && told.set == result.better) text = told.set == 0 ? Say("options.benchmark.flat_is_set") : Say("options.benchmark.is_set", {quality: NovaOption_Info("hd2d_quality").names[told.set]});
    if (NovaRemap_HasNotice(told)) text = told.notice;
    NovaUI_Panel(x, y, width, height);
    NovaUI_Text(x + 14, y + 2.5, text, NovaUI_Fitting(text, width - 28, 1.05), NovaWhite);
    var buttons = NovaBenchPage_Buttons(result), count = array_length(buttons), left = x + 14, top = y + 22, step = NovaBenchPage_Wide + 10, high = NovaBenchPage_High();
    for (var i = 0; i < count; i++) {
        var press = NovaTap_Button(i, left + i * step - 5, top - 4, step, high + 8);
        NovaUI_Button(left + i * step, top, NovaBenchPage_Wide, high, buttons[i], i == Focus, 1, 1, press);
    }
    NovaMenu_Cursor(left + min(Focus, count - 1) * step, top, NovaBenchPage_Wide, high);
    NovaDevice_Draw(lines, x + 14, width - 28, y + height);
}
