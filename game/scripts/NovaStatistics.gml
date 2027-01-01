// May the game send anonymous statistics? The question before the first menu, the list of all that is sent, and the answer.
//
// The question comes once, before the main menu is seen for the first time (NovaMainMenu.gml). At the very first start that is after an adventure
// (NovaFirst.gml). Options > Game opens the same page and changes the answer. Before a yes nothing is sent: what there is to tell waits on the device, and a
// no deletes it. The answer lies in options.ini as Send under [Statistics]: 1 for yes, 0 for no, and anything else means that nobody has answered yet. What
// is sent, when and why is in docs/STATISTICS.md. Whoever changes that changes NovaStatistics_List, too.
//
//   NovaStatistics_Asks()               whether the question has to come. Not if this program cannot send anything, and never in a test
//   NovaStatistics_New(first)           the state of the page. As the first question it has no way back, there Back means No
//   NovaStatistics_Step(state, close)   true when the page is over
//   NovaStatistics_Draw(state)          between Begin and End of a page, like the others

enum NovaStatisticsRow {
    No,
    Yes,
    List
}
#macro NovaStatistics_Wait 24 // steps until the question listens: whoever still presses something on the title has not read it

global.NovaStatistics = undefined; // true or false once somebody has answered

// With the other settings of this device
function NovaStatistics_Load() {
    var answer = ini_read_real("Statistics", "Send", -1);
    global.NovaStatistics = answer == 1 ? true : (answer == 0 ? false : undefined);
    if (global.NovaStatistics != undefined) beyond_statistics_answer(global.NovaStatistics);
}

function NovaStatistics_Waits(state) { return state.first && state.steps < NovaStatistics_Wait; }

function NovaStatistics_Asks() { return beyond_statistics() && global.NovaStatistics == undefined; }

function NovaStatistics_Answer(yes) {
    // A first No discards the queued start. Changing a Yes to No must not count this launch again if the player changes back.
    if (!yes) NovaTell_Forget(global.NovaStatistics != undefined && global.NovaTell.started);
    global.NovaStatistics = yes;
    NovaOption_Write("Statistics", "Send", yes ? 1 : 0);
    beyond_statistics_answer(yes);
}

function NovaStatistics_New(first) {
    return {first: first, open: false, page: 0, focus: global.NovaStatistics == true ? NovaStatisticsRow.Yes : NovaStatisticsRow.No, steps: 0};
}

// What is seen of it: another text means another page
function NovaStatistics_Shown(state) { return state.open ? "list" + string(state.page) : "question"; }

// ---- What it says

function NovaStatistics_Reasons() {
    return [
        {icon: -1, frame: 0, name: Say("menus.statistics.what_for"), text: Say("menus.statistics.what_for.text")},
        {icon: sItem_Shield, frame: 2, name: Say("menus.statistics.never"), text: Say("menus.statistics.never.text")},
        {icon: sItem_Letter, frame: 0, name: Say("menus.statistics.where_to"), text: Say("menus.statistics.where_to.text")}
    ];
}

// Every page of the list: its name and what stands on it. The words have to say all of the table in docs/STATISTICS.md
function NovaStatistics_List() {
    return [
        {name: Say("menus.statistics.sent"), parts: [
            {name: Say("menus.statistics.list.always"), text: Say("menus.statistics.list.always.text")},
            {name: Say("menus.statistics.list.start"), text: Say("menus.statistics.list.start.text")},
            {name: Say("menus.statistics.list.way"), text: Say("menus.statistics.list.way.text")},
            {name: Say("menus.statistics.list.installing"), text: Say("menus.statistics.list.installing.text")}
        ]},
        {name: Say("menus.statistics.not_sent"), parts: [
            {name: Say("menus.statistics.list.never"), text: Say("menus.statistics.list.never.text")},
            {name: Say("menus.statistics.list.server"), text: Say("menus.statistics.list.server.text")},
            {name: Say("menus.statistics.list.waits"), text: Say("menus.statistics.list.waits.text")}
        ]}
    ];
}

// The list on as many pages as it needs: in a language with longer words the rest of one has a page of its own. That only changes with the language and
// with the room on a page or the chosen menu letters
global.NovaStatisticsPages = {of: "", pages: []};

function NovaStatistics_Pages() {
    var menu = NovaMenu_Layout(), of = beyond_language() + string(menu.height) + "/" + string(global.NovaMenuText);
    if (global.NovaStatisticsPages.of == of) return global.NovaStatisticsPages.pages;
    // The step counts the pages, too. Use the same letters there as when drawing them.
    var before = global.NovaUI.lettering;
    global.NovaUI.lettering = global.NovaMenuText;
    var list = NovaStatistics_List(), pages = [];
    for (var i = 0; i < array_length(list); i++) {
        var parts = [], high = 0, first = array_length(pages);
        for (var j = 0; j < array_length(list[i].parts); j++) {
            var part = list[i].parts[j], needs = 15 + array_length(NovaUI_Lines(part.text, menu.width - 32, 0.88)) * 14.2 * 0.88;
            if (j > 0 && high + needs > menu.height - 11) {
                array_push(pages, {name: list[i].name, parts: parts});
                parts = [];
                high = 0;
            }
            array_push(parts, part);
            high += needs + 6;
        }
        // Nobody turns a page for one part alone, so the one before comes along
        var last = array_length(pages);
        if (last > first && array_length(parts) == 1 && array_length(pages[last - 1].parts) > 2) array_insert(parts, 0, array_pop(pages[last - 1].parts));
        array_push(pages, {name: list[i].name, parts: parts});
    }
    global.NovaUI.lettering = before;
    global.NovaStatisticsPages = {of: of, pages: pages};
    return pages;
}

// ---- What the player does there

function NovaStatistics_Step(state, close) {
    state.steps++;
    if (NovaStatistics_Waits(state)) return false;
    var confirm = NovaConfirmPressed();
    if (state.open) {
        var pages = array_length(NovaStatistics_Pages());
        var turn = (NovaPage_Pressed("nova_bag_next") || input_check_pressed("right") || input_check_pressed("down"))
            - (NovaPage_Pressed("nova_bag_previous") || input_check_pressed("left") || input_check_pressed("up"));
        if (close) state.open = false;
        else if (turn != 0) state.page = clamp(state.page + turn, 0, pages - 1);
        else if (confirm) {
            // The next page, and from the last one back
            if (state.page < pages - 1) state.page++;
            else state.open = false;
        } else return false;
        audio_play_sound(close ? Sound_Throw : Sound_Text, 1, false);
        input_clear_momentary(true);
        return false;
    }
    var vertical = input_check_pressed("down") - input_check_pressed("up");
    var horizontal = input_check_pressed("right") - input_check_pressed("left");
    var before = state.focus;
    var last = NovaTouch_There() ? NovaStatisticsRow.List : NovaStatisticsRow.Yes; // there all three stand beside each other
    if (vertical != 0) state.focus = state.focus == NovaStatisticsRow.List ? NovaStatisticsRow.No : NovaStatisticsRow.List;
    else if (horizontal != 0 && state.focus <= last) state.focus = clamp(state.focus + horizontal, 0, last);
    if (state.focus != before) audio_play_sound(Sound_Text, 1, false);
    if (!confirm && !close) return false;
    audio_play_sound(close ? Sound_Throw : Sound_TextDone, 1, false);
    input_clear_momentary(true);
    if (close) {
        if (state.first) NovaStatistics_Answer(false);
        return true;
    }
    if (state.focus == NovaStatisticsRow.List) {
        state.open = true;
        state.page = 0;
        return false;
    }
    NovaStatistics_Answer(state.focus == NovaStatisticsRow.Yes);
    return true;
}

// A finger or a click on a button
function NovaStatistics_Tap(state, index, button) {
    if (NovaStatistics_Waits(state)) return NovaPress.None;
    var press = NovaPress_On(NovaTap_Place(button.x, button.y, button.width, button.height));
    state.focus = NovaPress_Chosen(index, state.focus, press);
    if (press == NovaPress.Up) NovaTap_Confirm();
    return press;
}

// ---- What one sees

function NovaStatistics_Draw(state) {
    if (state.open) NovaStatistics_DrawList(state);
    else NovaStatistics_DrawQuestion(state);
}

// Numbers as bars that stand on y. x is the middle, `step` the way from one to the next
function NovaStatistics_DrawChart(x, y, step, high, colour, shade = 0) {
    var parts = [0.4, 0.68, 1];
    for (var i = 0; i < 3; i++) {
        var width = step * 0.7;
        if (shade > 0) NovaStage_Shade(x + (i - 1) * step, y + 1, width * 1.7, shade);
        NovaUI_Fill(x + (i - 1) * step - width / 2, y - high * parts[i], width, high * parts[i], colour, 1, width * 0.12, 0.3);
    }
}

// The two answers and below them the list of all that is sent. On the glass of a touch screen they stand in one row, as high as a finger
function NovaStatistics_Buttons(x, bottom, width) {
    var wide = (width - 10) / 2, y = bottom - 45, high = 22, list = {name: Say("menus.statistics.sent"), x: x, y: bottom - 18, width: width, height: 18, size: 0.95};
    if (NovaTouch_There()) {
        wide = (width - 20) / 3;
        high = max(22, NovaMenu_Finger());
        y = bottom - high;
        list = {name: list.name, x: x + 2 * (wide + 10), y: y, width: wide, height: high, size: 1};
    }
    return [{name: Say("menus.no"), x: x, y: y, width: wide, height: high, size: 1.1}, {name: Say("menus.yes"), x: x + wide + 10, y: y, width: wide, height: high, size: 1.1}, list];
}

function NovaStatistics_DrawQuestion(state) {
    NovaMenu_Heading(state.first ? [Say("options.statistics")] : [Say("menus.options"), Say("options.statistics")]);
    var menu = NovaMenu_Layout();
    var left = menu.left, width = menu.width;
    NovaUI_Panel(left, menu.top, width, menu.height);
    var title = Say("menus.statistics");
    NovaUI_Text(200, menu.top + 7, title, NovaUI_Fitting(title, width - 25, 1.15), c_white, 0.5);
    NovaUI_Line(left + 34, menu.top + 29, width - 68, 0.8, NovaGold);

    var reasons = NovaStatistics_Reasons();
    var buttons = NovaStatistics_Buttons(left + 14, menu.bottom - 7, width - 28);
    // Keep every line above the answers, also where the words of one reason need a third line.
    var py = menu.top + 34, size = 0.85;
    while (size > 0.65) {
        var below = py;
        for (var i = 0; i < array_length(reasons); i++) below += 18 + array_length(NovaUI_Lines(reasons[i].text, width - 62, size)) * 14.4 * size;
        if (below <= buttons[0].y) break;
        size = max(0.65, size - 0.04);
    }
    for (var i = 0; i < array_length(reasons); i++) {
        var reason = reasons[i];
        NovaUI_Slot(left + 14, py + 1, 25);
        if (reason.icon >= 0) NovaUI_Icon(reason.icon, reason.frame, left + 17, py + 4, 19);
        else NovaStatistics_DrawChart(left + 26.5, py + 21, 5, 15, NovaGold);
        NovaUI_Text(left + 48, py - 1, reason.name, 0.95, NovaGold);
        py += 13 + NovaUI_Paragraph(left + 48, py + 12, reason.text, width - 62, size, NovaCream, 0, 1, 14.4) + 5;
    }

    // They light up when they can be pressed
    var ready = state.first ? lerp(0.35, 1, NovaUI_Ease(state.steps / NovaStatistics_Wait)) : 1;
    for (var i = 0; i <= NovaStatisticsRow.List; i++) {
        var one = buttons[i];
        var press = NovaStatistics_Tap(state, i, one);
        NovaUI_Button(one.x, one.y, one.width, one.height, one.name, state.focus == i, one.size, ready, press);
    }
    var chosen = buttons[state.focus];
    NovaMenu_Cursor(chosen.x, chosen.y, chosen.width, chosen.height, ready);
    NovaMenu_Hints([NovaHint_Select()], state.first ? Say("menus.no") : Say("menus.hint.back"));
}

function NovaStatistics_DrawList(state) {
    var list = NovaStatistics_Pages();
    var page = list[min(state.page, array_length(list) - 1)];
    NovaMenu_Heading([Say("options.statistics"), page.name]);
    var menu = NovaMenu_Layout();
    NovaUI_Panel(menu.left, menu.top, menu.width, menu.height);
    var py = menu.top + 9;
    for (var i = 0; i < array_length(page.parts); i++) {
        var part = page.parts[i];
        NovaUI_Text(menu.left + 16, py, part.name, 1, NovaGold);
        py += 15 + NovaUI_Paragraph(menu.left + 16, py + 15, part.text, menu.width - 32, 0.88, NovaCream, 0, 1, 14.2) + 6;
    }
    var right = menu.right - 16;
    var next = NovaPage_Binding("nova_bag_next"), previous = NovaPage_Binding("nova_bag_previous");
    var px = right - NovaUI_GlyphWidth(next, 15);
    NovaUI_Glyph(next, px, menu.top + 16, 15);
    NovaUI_Text(px - 22, menu.top + 9, string(state.page + 1) + " / " + string(array_length(list)), 0.9, NovaCream, 0.5);
    var back = px - 44 - NovaUI_GlyphWidth(previous, 15);
    NovaUI_Glyph(previous, back, menu.top + 16, 15);
    NovaTap_Turn(back, px, menu.top + 16);
    if (NovaTap_On(menu.left, menu.top, menu.width, menu.height)) NovaTap_Confirm();
    NovaMenu_Hints([]);
}
