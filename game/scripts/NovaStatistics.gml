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
    global.NovaStatistics = yes;
    NovaOption_Write("Statistics", "Send", yes ? 1 : 0);
    beyond_statistics_answer(yes);
    if (!yes) NovaTell_Forget();
}

function NovaStatistics_New(first) {
    return {first: first, open: false, page: 0, focus: global.NovaStatistics == true ? NovaStatisticsRow.Yes : NovaStatisticsRow.No, steps: 0};
}

// What is seen of it: another text means another page
function NovaStatistics_Shown(state) { return state.open ? "list" + string(state.page) : "question"; }

// ---- What it says

function NovaStatistics_Reasons() {
    return [
        {icon: -1, frame: 0, name: "What for", text: "They show on which devices the game runs well, how far adventures get and what ends them."},
        {icon: sItem_Shield, frame: 2, name: "Never sent", text: "Your name, an ID, your saves or anything you type."},
        {icon: sItem_Letter, frame: 0, name: "Where to", text: "Our own server. It guesses country and city, and forgets your IP address. You can change this in Options at any time."}
    ];
}

// Every page of the list: its name and what stands on it. The words have to say all of the table in docs/STATISTICS.md
function NovaStatistics_List() {
    return [
        {name: "What is sent", parts: [
            {name: "Always", text: "The version of the game, your language, the size of the screen, the quality of the picture, the names of the graphics chip and of the system, and the time."},
            {name: "At the start", text: "How long the game took to open, how fast it draws, and how the last start ended. Roughly, when you last played and how many adventures. Settings for picture and vibration. Keys, mouse, touch with stick or D-pad, or which controller, also when an adventure begins."},
            {name: "On the way", text: "Which floors and houses you visit, how smoothly they run and for how long. Hero, bonus, challenges, bosses, tents, shops, machines, and what ended it."},
            {name: "Installing", text: "Whether the original and updates arrived, or one word for what went wrong."}
        ]},
        {name: "What is not sent", parts: [
            {name: "Never", text: "Your name, an ID of you, of this copy or of your device, anything you type, your files and saves, logs, and the model of your device."},
            {name: "What the server does", text: "It is our own, umami.saschb2b.com. From your IP address it guesses country and city and makes a number that changes every month, to count players. It does not keep the address."},
            {name: "Until it is sent", text: "What waits for your answer or for a network lies in a file beside your saves, the last 60 entries. If you say No, it is deleted."}
        ]}
    ];
}

// ---- What the player does there

function NovaStatistics_Step(state, close) {
    state.steps++;
    if (NovaStatistics_Waits(state)) return false;
    var confirm = NovaConfirmPressed();
    if (state.open) {
        var pages = array_length(NovaStatistics_List());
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
    var wide = (width - 10) / 2, y = bottom - 45, high = 22, list = {name: "What is sent", x: x, y: bottom - 18, width: width, height: 18, size: 0.95};
    if (NovaTouch_There()) {
        wide = (width - 20) / 3;
        high = max(22, NovaMenu_Finger());
        y = bottom - high;
        list = {name: list.name, x: x + 2 * (wide + 10), y: y, width: wide, height: high, size: 1};
    }
    return [{name: "No", x: x, y: y, width: wide, height: high, size: 1.1}, {name: "Yes", x: x + wide + 10, y: y, width: wide, height: high, size: 1.1}, list];
}

function NovaStatistics_DrawQuestion(state) {
    NovaMenu_Heading(state.first ? ["Statistics"] : ["Options", "Statistics"]);
    var menu = NovaMenu_Layout();
    var left = menu.left, width = menu.width;
    NovaUI_Panel(left, menu.top, width, menu.height);
    NovaUI_Text(200, menu.top + 7, "May the game send anonymous statistics?", 1.15, c_white, 0.5);
    NovaUI_Line(left + 34, menu.top + 29, width - 68, 0.8, NovaGold);

    var reasons = NovaStatistics_Reasons();
    var py = menu.top + 34;
    for (var i = 0; i < array_length(reasons); i++) {
        var reason = reasons[i];
        NovaUI_Slot(left + 14, py + 1, 25);
        if (reason.icon >= 0) NovaUI_Icon(reason.icon, reason.frame, left + 17, py + 4, 19);
        else NovaStatistics_DrawChart(left + 26.5, py + 21, 5, 15, NovaGold);
        NovaUI_Text(left + 48, py - 1, reason.name, 0.95, NovaGold);
        py += 13 + NovaUI_Paragraph(left + 48, py + 12, reason.text, width - 62, 0.85, NovaCream, 0, 1, 14.4) + 5;
    }

    // They light up when they can be pressed
    var ready = state.first ? lerp(0.35, 1, NovaUI_Ease(state.steps / NovaStatistics_Wait)) : 1;
    var buttons = NovaStatistics_Buttons(left + 14, menu.bottom - 7, width - 28);
    for (var i = 0; i <= NovaStatisticsRow.List; i++) {
        var one = buttons[i];
        var press = NovaStatistics_Tap(state, i, one);
        NovaUI_Button(one.x, one.y, one.width, one.height, one.name, state.focus == i, one.size, ready, press);
    }
    var chosen = buttons[state.focus];
    NovaMenu_Cursor(chosen.x, chosen.y, chosen.width, chosen.height, ready);
    NovaMenu_Hints([NovaHint_Select()], state.first ? "No" : "Back");
}

function NovaStatistics_DrawList(state) {
    var list = NovaStatistics_List();
    var page = list[state.page];
    NovaMenu_Heading(["Statistics", page.name]);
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
