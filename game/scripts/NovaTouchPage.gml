// Options > Controls > Layout: the buttons of a touch screen go to where the player's thumbs want them. The room stands still behind this page, with everything that
// lies over the picture while the game is played. The program lets fingers carry the buttons and make them larger, and draws a frame around each (system/touch_editor.h,
// app/touch_picture.h). Here is the panel with what else one can do. It lies between them, wherever that is, and goes away as long as a finger carries something.
//
// A phone that is held upright has a layout of its own, so whoever turns it sees that one. What has changed is kept at once (NovaTouch_KeepLayouts).

#macro NovaTouchPageButton 40  // so high one is, in units of the panel. That is a finger
#macro NovaTouchPageLeast 60   // and so wide at least
#macro NovaTouchPageGap 4
#macro NovaTouchPageEdge 7
#macro NovaTouchPageLine 17    // for what is said above them,
#macro NovaTouchPageNext 13    // and for a second line of it
#macro NovaTouchPageText 0.95

// What its buttons ask for
enum NovaTouchAsk { Nothing, Undo, SwapSides, Defaults, TryIt, Change, Done }

function NovaTouchPage_Label(ask) {
    static labels = ["", Say("options.layout.undo"), Say("options.layout.swap"), Say("options.hint.defaults"), Say("options.layout.try"), Say("options.layout.change"), Say("options.layout.done")];
    return labels[ask];
}

// While it is open: whether the player only tries how they work, what a button has asked for, where the panel is and will be, and what that was found for
global.NovaTouchPage = undefined;

function NovaTouchPage_IsOpen() { return global.NovaTouchPage != undefined; }

// Whether fingers move the buttons right now, so that each of them has to be there
function NovaTouchPage_Moves() { return NovaTouchPage_IsOpen() && !global.NovaTouchPage.tries; }

function NovaTouchPage_Open() {
    global.NovaTouchPage = {tries: false, asked: NovaTouchAsk.Nothing, motion: NovaUI_NewMotion(), form: undefined, lines: 1, place: undefined, shown: undefined, time: 0, found_for: "", covers: false, gone: false};
    NovaTouchEdit_Start();
}

function NovaTouchPage_Close() {
    global.NovaTouchPage = undefined;
    NovaTouchEdit_Stop();
    NovaTouch_KeepLayouts();
}

// Answers whether the player leaves it. Whoever takes a controller or the keyboard has no such buttons any more. The press that did it comes one step after them
// (Input::follow_hand). It belongs to this page, or the same Escape would close the options, too
function NovaTouchPage_Step(close) {
    var page = global.NovaTouchPage, asked = page.asked;
    page.asked = NovaTouchAsk.Nothing;
    if (page.tries) close = keyboard_check_pressed(vk_escape); // the key of a phone for that. Their own ones do nothing here
    input_clear_momentary(true);
    switch (asked) {
        case NovaTouchAsk.Undo: NovaTouchEdit_Undo(); break;
        case NovaTouchAsk.SwapSides: NovaTouchEdit_SwapSides(); break;
        case NovaTouchAsk.Defaults: NovaTouchEdit_Reset(); break;
        case NovaTouchAsk.TryIt:
            page.tries = true;
            NovaTouchEdit_Try();
            break;
        case NovaTouchAsk.Change:
            page.tries = false;
            NovaTouchEdit_Start();
            break;
    }
    if (close || asked == NovaTouchAsk.Done || page.gone) {
        NovaTouchPage_Close();
        audio_play_sound(Sound_TextDone, 1, false);
        return true;
    }
    page.gone = !NovaTouch_There();
    if (asked != NovaTouchAsk.Nothing) audio_play_sound(Sound_Text, 1, false);
    if (!NovaTouchEdit_State().busy) NovaTouch_KeepLayouts();
    return false;
}

// `alpha` is that of the page
function NovaTouchPage_Draw(alpha) {
    var page = global.NovaTouchPage, ui = global.NovaUI, edit = NovaTouchEdit_State();
    NovaTouch_SetUse(page.tries ? NovaTouchUse.Play : NovaTouchUse.Show);
    if (!NovaTouch_There()) return;
    var unit = max(NovaTouch_Finger() / NovaTouchPageButton, 1.6);
    NovaUI_Keep();
    NovaUI_Shrink(-ui.x / ui.pixels, -ui.y / ui.pixels, unit / ui.pixels);
    if (!edit.busy) NovaTouchPage_FindPlace(page, edit, unit);
    var there = NovaUI_Move(page.motion, !edit.carried, 6);
    if (page.form != undefined) {
        NovaTouchPage_Glide(page);
        var place = page.place, hears = there >= 1 && alpha >= 0.99;
        if (hears) NovaTouchEdit_KeepClear(place[0] * unit, place[1] * unit, place[2] * unit, place[3] * unit);
        else NovaTouchEdit_KeepClear(0, 0, 0, 0);
        ui.alpha = alpha * there;
        if (there > 0) NovaTouchPage_DrawPanel(page, edit);
    }
    NovaUI_End();
}

// The panel can be one row of buttons, or two or three where that has no room or the words are long
function NovaTouchPage_Forms(page) {
    if (page.tries) return [[[NovaTouchAsk.Change, NovaTouchAsk.Done]]];
    var undo = NovaTouchAsk.Undo, swap = NovaTouchAsk.SwapSides, defaults = NovaTouchAsk.Defaults, try_it = NovaTouchAsk.TryIt, done = NovaTouchAsk.Done;
    return [[[undo, swap, defaults, try_it, done]], [[undo, swap, defaults], [try_it, done]], [[undo, swap], [defaults, try_it], [done]]];
}

function NovaTouchPage_ButtonWidth(ask) { return max(NovaTouchPageLeast, NovaUI_TextWidth(NovaTouchPage_Label(ask)) + 14); }

function NovaTouchPage_RowWidth(row) {
    var wide = -NovaTouchPageGap;
    for (var i = 0; i < array_length(row); i++) wide += NovaTouchPage_ButtonWidth(row[i]) + NovaTouchPageGap;
    return wide;
}

// [width, height, lines of what is said]: as wide as its rows need it, or with `whole` as the longest hint in one line does, whatever is picked now
function NovaTouchPage_Size(form, page, edit, whole) {
    var rows = array_length(form), says = NovaTouchPage_Says(page, edit), longest = NovaTouchPage_Says(page, {picked: [NovaTouch.A, NovaTouch.B], size: 100}), wide = 0;
    for (var i = 0; i < rows; i++) wide = max(wide, NovaTouchPage_RowWidth(form[i]));
    if (whole) wide = max(wide, NovaTouchPage_Width(says), NovaTouchPage_Width(longest));
    var lines = array_length(NovaTouchPage_Lines(says, wide));
    return [wide + 2 * NovaTouchPageEdge, NovaTouchPageLine + (lines - 1) * NovaTouchPageNext + rows * (NovaTouchPageButton + NovaTouchPageGap) - NovaTouchPageGap + 2 * NovaTouchPageEdge, lines];
}

function NovaTouchPage_Width(says) { return NovaUI_RunsWidth(NovaUI_SplitRuns(says[0] + says[1] + says[2]), NovaTouchPageText); }

// Both halves of it in one line or below each other, or only the first one if that takes more than two lines
function NovaTouchPage_Lines(says, wide) {
    if (NovaTouchPage_Width(says) <= wide + 0.01) return [says[0] + says[1] + says[2]]; // the panel may be just as wide as that
    var first = NovaUI_Lines(says[0], wide, NovaTouchPageText), both = array_concat(first, NovaUI_Lines(says[2], wide, NovaTouchPageText));
    return says[2] != "" && array_length(both) <= 2 ? both : first;
}

// Above the hero, or below him if he stands high in the room, and there where none of the buttons is. The form that comes nearest to that is taken, rather one with fewer
// rows, with its hint in one line and not wider than the picture. Only where there is no other room it lies over him. If somebody has left no room for any, one sees it
// through the buttons
function NovaTouchPage_FindPlace(page, edit, unit) {
    var layout = NovaHUDLayout(display_get_gui_width(), display_get_gui_height()), width = layout.screen_width / unit, height = layout.screen_height / unit;
    var found_for = string([page.tries, edit.picked, NovaTouch_Layout(height >= width), NovaTouch_Place(NovaTouch.A), NovaTouch_Place(NovaTouch.Pad), width, height, beyond_language()]);
    if (page.found_for != found_for) {
        page.found_for = found_for;
        var forms = NovaTouchPage_Forms(page), game = NovaTouch_Part(), hero = [0, 0, 0, 0], is_high = false, nearest = infinity;
        with (oLink) {
            hero = NovaTouch_Body(layout);
            is_high = hero[1] + hero[3] / 2 < game[1] + 0.4 * game[3];
        }
        var wish_x = game[0] + game[2] / 2, wish_y = game[1] + (is_high ? 0.68 : 0.32) * game[3];
        page.place = undefined;
        for (var over = 0; over < 2 && page.place == undefined; over++) {
            for (var way = 0; way < 2 * array_length(forms); way++) {
                var form = forms[way div 2], size = NovaTouchPage_Size(form, page, edit, way mod 2 == 0), x = wish_x - size[0] / 2 * unit, y = wish_y - size[1] / 2 * unit, apart = 10 * unit;
                var room = over ? NovaTouchEdit_FindRoom(x, y, size[0] * unit, size[1] * unit, apart)
                    : NovaTouchEdit_FindRoom(x, y, size[0] * unit, size[1] * unit, apart, hero[0], hero[1], hero[2], hero[3]);
                if (room == undefined) continue;
                var far = point_distance(x, y, room[0], room[1]) / unit + 20 * way + (size[0] * unit > layout.stage_width ? 1000 : 0);
                if (far >= nearest) continue;
                nearest = far;
                page.form = form;
                page.lines = size[2];
                page.place = [room[0] / unit, room[1] / unit, size[0], size[1]];
            }
        }
        page.covers = page.place == undefined;
        if (page.covers) {
            page.form = forms[array_length(forms) - 1];
            var size = NovaTouchPage_Size(page.form, page, edit, false);
            page.lines = size[2];
            page.place = [(width - size[0]) / 2, (height - size[1]) / 2, size[0], size[1]];
        }
    }
    if (page.covers) for (var button = NovaTouch.A; button <= NovaTouch.Pad; button++) {
        var there = NovaTouch_Place(button);
        if (there != undefined && NovaUI_Apart([there[0] / unit, there[1] / unit, there[2] / unit, there[3] / unit], page.place) < 0) NovaTouch_SetFaint(button);
    }
}

// It goes there softly, unless it has just come
function NovaTouchPage_Glide(page) {
    var passed = current_time - page.time, part = page.shown == undefined || page.motion.part <= 0 ? 1 : 1 - power(0.7, passed * 0.06);
    page.time = current_time;
    if (page.shown == undefined) page.shown = [0, 0, 0, 0];
    for (var i = 0; i < 4; i++) page.shown[i] = lerp(page.shown[i], page.place[i], part);
}

function NovaTouchPage_DrawPanel(page, edit) {
    var x = page.shown[0], y = page.shown[1], width = page.shown[2], height = page.shown[3], wide = width - 2 * NovaTouchPageEdge;
    NovaUI_Panel(x, y, width, height);
    var lines = NovaTouchPage_Lines(NovaTouchPage_Says(page, edit), page.place[2] - 2 * NovaTouchPageEdge), top = y + NovaTouchPageEdge;
    for (var i = 0; i < min(array_length(lines), page.lines); i++) NovaUI_Text(x + width / 2, top - 2 + i * NovaTouchPageNext, lines[i], NovaTouchPageText, NovaCream, 0.5);
    var row_y = top + NovaTouchPageLine + (page.lines - 1) * NovaTouchPageNext, usual = NovaTouch_Layout(window_get_height() >= window_get_width()) == "";
    for (var i = 0; i < array_length(page.form); i++) {
        var row = page.form[i], count = array_length(row), more = (wide - NovaTouchPage_RowWidth(row)) / count, row_x = x + NovaTouchPageEdge;
        for (var k = 0; k < count; k++) {
            var can = row[k] == NovaTouchAsk.Undo ? edit.can_undo : (row[k] == NovaTouchAsk.Defaults ? !usual : true), one = NovaTouchPage_ButtonWidth(row[k]) + more;
            NovaTouchPage_DrawButton(page, row[k], row_x, row_y, one, can);
            row_x += one + NovaTouchPageGap;
        }
        row_y += NovaTouchPageButton + NovaTouchPageGap;
    }
}

function NovaTouchPage_DrawButton(page, ask, x, y, width, can) {
    var press = can ? NovaPress_On(NovaTap_Place(x, y, width, NovaTouchPageButton)) : NovaPress.None;
    if (press == NovaPress.Up) page.asked = ask;
    NovaUI_Button(x, y, width, NovaTouchPageButton, NovaTouchPage_Label(ask), ask == NovaTouchAsk.Done, 1, can ? 1 : 0.45, press);
}

// What is picked and how large it is, and what else one can do with it: [the first half, what stands between them in one line, the other half]
function NovaTouchPage_Says(page, edit) {
    if (page.tries) return [Say("options.layout.tries"), " ", Say("options.layout.tries.waits")];
    var count = array_length(edit.picked);
    if (count == 0) return [Say("options.layout.drag"), "", ""];
    if (count > 1) return [Say("options.layout.picked", {name: Say("options.layout.four"), number: edit.size}), " - ", Say("options.layout.alone")];
    static names = ["A", "B", "X", "Y", "L", "R", Say("play.glass.pause"), Say("play.glass.bag"), Say("play.glass.status"), Say("options.touch_way.1")];
    var name = edit.picked[0] == NovaTouch.Pad && global.NovaTouchWish.way == 1 ? Say("options.touch_way.2") : names[edit.picked[0]];
    return [Say("options.layout.picked", {name: name, number: edit.size}), " - ", Say("options.layout.resize")];
}
