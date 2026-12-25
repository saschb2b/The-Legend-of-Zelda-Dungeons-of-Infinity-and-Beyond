// A finger on a page, or a click of the mouse: it chooses what lies there, and a hint does what its button does. So nobody needs a button for a page.
// A page asks while it is drawn, right where a thing is, so that a tap means what is seen. The first one who asks gets it, and what nobody takes
// is forgotten with the picture (NovaTap_Take, library/pointer.cpp). It then presses what the page reads anyway, for its next step.
//
//   NovaTap_At(x, y, width, height)     how far from the left edge of this part of the page it came, 0 to 1, or -1. In its units
//   NovaTap_Press(verb)                 the button of an action. NovaTap_Confirm() is the one that takes what is chosen
//   NovaTap_Row(index, …)               a row or a button with this number in `Focus`: chooses and takes it
//   NovaTap_Card(index, …)              something one looks at first: chooses it, and takes it when it is chosen already
//   NovaTap_InRoom(x, y, width, height) like NovaTap_At, for what the flat view draws into the room itself

global.NovaTapRests = 0;
global.NovaTapped = {verb: "", time: 0};
global.NovaTapLeap = 1;    // how many leaves the next press of L or R turns
global.NovaTapAnswer = -1; // to a question, for its next step

// Whoever taps twice does not mean the page or the question that has just come
function NovaTap_Rest() { global.NovaTapRests = current_time + 250; }

// Also over a question. Nobody means what he cannot see yet, or not any more
function NovaTap_Over(x, y, width, height) {
    var ui = global.NovaUI;
    if (ui.alpha < 0.99 || current_time < global.NovaTapRests) return -1;
    return NovaTap_Take(ui.x + x * ui.pixels, ui.y + y * ui.pixels, width * ui.pixels, height * ui.pixels);
}

// What lies below a question or a message is out of reach
function NovaTap_At(x, y, width, height) {
    var question = global.NovaMenuDialog;
    if (instance_exists(oDialogueBox) || (question != undefined && current_time - question.time < 250)) return -1;
    return NovaTap_Over(x, y, width, height);
}

function NovaTap_On(x, y, width, height) { return NovaTap_At(x, y, width, height) >= 0; }

// The same two for the flat view, in pixels of the room that the camera shows
function NovaTap_OverRoom(x, y, width, height) {
    if (current_time < global.NovaTapRests) return -1;
    var shown = NovaWorldRect(display_get_gui_width(), display_get_gui_height());
    var across = shown.w / CAM_W, down = shown.h / CAM_H;
    return NovaTap_Take(shown.x + (x - oCamera.X) * across, shown.y + (y - oCamera.Y) * down, width * across, height * down);
}

function NovaTap_InRoom(x, y, width, height) { return instance_exists(oDialogueBox) ? -1 : NovaTap_OverRoom(x, y, width, height); }

function NovaTap_Press(verb) {
    if (!input_player_connected()) NovaTap_FindDevice();
    global.NovaTapped = {verb: verb, time: current_time};
    input_verb_set(verb, 1);
}

// As long as nobody has pressed a button the input library listens to no device, and then it would not hear this either
function NovaTap_FindDevice() {
    var sources = __input_global();
    var found = sources.__source_keyboard;
    for (var pad = gamepad_get_device_count() - 1; pad >= 0; pad--) if (input_gamepad_is_connected(pad)) found = sources.__source_gamepad[pad];
    input_source_set(found);
}

// The items read another verb than all other pages
function NovaTap_Confirm() {
    NovaTap_Press("menu_input");
    input_verb_set(NovaVerb_Confirm, 1);
}

// For a page that does not listen to the verb itself, because its button means something else there (NovaPage_Pressed)
function NovaTap_Pressed(verb) { return global.NovaTapped.verb == verb && current_time - global.NovaTapped.time < 500 && input_check_pressed(verb); }

function NovaTap_Row(index, x, y, width, height) {
    if (!NovaTap_On(x, y, width, height)) return;
    Focus = index;
    NovaTap_Confirm();
}

function NovaTap_Card(index, x, y, width, height) {
    if (!NovaTap_On(x, y, width, height)) return;
    if (Focus == index) NovaTap_Confirm();
    else audio_play_sound(Sound_Text, 1, false);
    Focus = index;
}

// A value between two arrows, which are so far from its middle: the one that is nearer. Answers false if the tap came to something else in the row
function NovaTap_Arrows(x, middle, far) {
    if (abs(x - middle) > far + 12) return false;
    NovaTap_Press(x < middle ? "left" : "right");
    return true;
}

// The row of such a value. Answers whether the tap came to the rest of it, which only chooses it
function NovaTap_Setting(index, x, y, width, height, middle, far) {
    var at = NovaTap_At(x, y, width, height);
    if (at < 0) return false;
    Focus = index;
    if (NovaTap_Arrows(x + at * width, middle, far)) return false;
    audio_play_sound(Sound_Text, 1, false);
    return true;
}

// ---- What many pages have

// A hint on its strip, also that of a question
function NovaTap_Hint(hint, x, y, width, height) { if (!instance_exists(oDialogueBox) && NovaTap_Over(x, y, width, height) >= 0) NovaTap_Follow(hint); }

// One of the flat view, in pixels of the screen (NovaHintRow)
function NovaTap_FlatHint(hint) {
    if (current_time >= global.NovaTapRests && NovaTap_Take(hint.x - hint.size / 2, hint.y - hint.size, hint.width + hint.size, 2 * hint.size) >= 0) NovaTap_Follow(hint);
}

// Which action it stands for says its button, or itself (`verb`), where that means something else than on all other pages
function NovaTap_Follow(hint) {
    if (global.NovaRemapping) NovaRemap_Cancel(global.NovaRemapState); // nobody hears an action now
    else if (hint[$ "verb"] != undefined) NovaTap_Press(hint.verb);
    else {
        var key = NovaRemap_Key(hint.binding);
        var verbs = ["item", "nova_bag_previous", "nova_bag_next"];
        for (var i = 0; i < 3; i++) if (key == NovaRemap_Key(NovaPage_Binding(verbs[i]))) NovaTap_Press(verbs[i]);
        if (key == NovaRemap_Key(NovaBinding(NovaVerb_Back))) NovaTap_Press(NovaVerb_Back);
        else if (key == NovaRemap_Key(NovaConfirmBinding()) || key == NovaRemap_Key(NovaBinding(NovaVerb_Confirm))) NovaTap_Confirm();
    }
}

// The pictures of L and R, where their left ends are and their middle
function NovaTap_Turn(previous, next, y, wide = NovaHint_Size()) {
    if (NovaTap_On(previous - 8, y - 14, wide + 16, 28)) NovaTap_Press("nova_bag_previous");
    else if (NovaTap_On(next - 8, y - 14, wide + 16, 28)) NovaTap_Press("nova_bag_next");
}

// The name of a leaf between them, so many after the open one
function NovaTap_Tab(after, x, y, width, height) {
    if (!NovaTap_On(x, y, width, height) || after == 0) return;
    global.NovaTapLeap = abs(after);
    NovaTap_Press(after > 0 ? "nova_bag_next" : "nova_bag_previous");
}

// Of a question. It reads in its next step which one was meant
function NovaTap_Answer(answer, x, y, width, height) {
    if (NovaTap_Over(x, y, width, height) < 0) return;
    global.NovaTapAnswer = answer;
    NovaTap_Confirm();
}

function NovaTap_AnswerOr(chosen) {
    var answer = global.NovaTapAnswer;
    global.NovaTapAnswer = -1;
    return answer < 0 ? chosen : answer;
}

// ---- Messages, and what they ask. `at` is what NovaTap_Over or NovaTap_OverRoom says

// An answer, as soon as the game takes one (oDialogueBox/Step_2)
function NovaTap_Reply(answer, at) {
    if (at < 0 || !instance_exists(oDialogueBox) || oDialogueBox.Status != DialogueBoxStatus.Input || oDialogueBox.InputDelay > 0) return;
    oDialogueBox.InputChoice = answer;
    NovaTap_Press(NovaVerb_Confirm);
}

// The text goes on, or closes
function NovaTap_GoOn(at) {
    if (at >= 0 && instance_exists(oDialogueBox) && oDialogueBox.Status == DialogueBoxStatus.NextLineWait) NovaTap_Press(oDialogueBox.IsMenu ? NovaVerb_Confirm : "action");
}

// ---- What only one of them has

// The heroes on their stage: the next one to the left or to the right
function NovaTap_Heroes(x, y, width, height) {
    var at = NovaTap_At(x, y, width, height);
    if (at < 0) return;
    Focus = 0;
    if (abs(at - 0.5) > 0.08) NovaTap_Press(at < 0.5 ? "left" : "right");
}

function NovaTap_Letter(index, place) {
    if (!NovaTap_On(place.x - 1.3, place.y - 1, place.width + 2.6, place.height + 2)) return;
    NameCell = index;
    NovaTap_Confirm();
}

// A switch turns, a link opens, a choice has its arrows, and a bar goes to where it was touched. Its name only says what it is
function NovaTap_Option(state, index, row, y, height) {
    var layout = NovaOptions_Layout();
    var at = NovaTap_At(layout.row_x, y, layout.row_w, height);
    if (at < 0) return;
    state.focus = index;
    var x = layout.row_x + at * layout.row_w;
    var kind = NovaOption_Info(row).kind;
    if (kind == "toggle" || kind == "link") NovaTap_Confirm();
    else if (kind == "volume" && x > layout.value_right - 98) NovaOptions_Change(row, clamp(round((x - layout.value_right + 90) / 7.2), 0, 10)); // NovaOptions_DrawSlider
    else if (kind != "choice" || !NovaTap_Arrows(x, layout.value_center, 34)) audio_play_sound(Sound_Text, 1, false);
}

// An action in the list of buttons, or the end of the list when it goes on there, which moves it by half of what one sees
function NovaTap_Binding(state, index, y) {
    var layout = NovaRemap_Layout(state.device);
    if (state.capture || !NovaRemap_Focusable(NovaRemap_Items(state.device)[index]) || !NovaTap_On(layout.x, y, layout.width, layout.row_height)) return;
    if (state.bind_focus == index) {
        NovaTap_Confirm();
        return;
    }
    state.bind_focus = index;
    state.notice = "";
    NovaRemap_Scroll(state);
    audio_play_sound(Sound_Text, 1, false);
}

function NovaTap_Bindings(state, most) {
    var layout = NovaRemap_Layout(state.device);
    if (state.capture) return;
    var way = 0;
    if (state.bind_scroll > 0 && NovaTap_On(layout.x, layout.top - 12, layout.width, 20)) way = -1;
    if (state.bind_scroll < most && NovaTap_On(layout.x, layout.bottom - 8, layout.width, 20)) way = 1;
    if (way == 0) return;
    var height = layout.bottom - layout.top;
    state.bind_scroll = clamp(state.bind_scroll + way * height / 2, 0, most);
    // What is chosen stays in sight. The last rows of all cannot be chosen
    var rows = NovaRemap_Rows(state).rows;
    var last = state.bind_scroll + height - layout.row_height;
    while (!NovaRemap_Focusable(rows[state.bind_focus].item) || rows[state.bind_focus].y < state.bind_scroll || rows[state.bind_focus].y > last) state.bind_focus += way;
    state.notice = "";
    audio_play_sound(Sound_Text, 1, false);
}

// A thing among the items, in both views. What it is can be read first, and a bag opens in the panel above it
function NovaTap_Thing(page, index, at) {
    if (at < 0) return;
    if (page == Page && index == Cell && !MenuEnable) {
        NovaTap_Confirm();
        return;
    }
    Page = page;
    Cell = index;
    MenuEnable = false;
    audio_play_sound_stopall(Sound_Text);
    NovaInventory_Refresh();
}

// What can be done with it
function NovaTap_Action(index, at) {
    if (at < 0 || !MenuEnable || !MenuItemGrid[# 1, index]) return;
    MenuSelectionIndex = index;
    NovaTap_Confirm();
}

// A row of squares on the chess board, counted from above: that square is chosen and taken
function NovaTap_Squares(row, at) {
    if (at < 0) return;
    SelectionX = min(7, floor(at * 8));
    SelectionY = row;
    NovaTap_Press("action");
}

// What he does after "Game Over"
function NovaTap_Fate(index, at) {
    if (at < 0) return;
    Selector_Index = index;
    NovaTap_Press("menu_input");
}
