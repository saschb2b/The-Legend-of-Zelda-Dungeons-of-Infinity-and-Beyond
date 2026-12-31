// A finger on a page, or a click of the mouse: it chooses what lies there, and a hint does what its button does. So nobody needs a button for a page.
// A page asks while it is drawn, right where a thing is, so that a tap means what is seen. The first one who asks gets it, and what nobody takes
// is forgotten with the picture (NovaTap_Take, library/pointer.cpp). It then presses what the page reads anyway, for its next step.
//
//   NovaTap_At(x, y, width, height)     how far from the left edge of this part of the page it came, 0 to 1, or -1. In its units
//   NovaTap_Press(verb)                 the button of an action. NovaTap_Confirm() is the one that takes what is chosen
//   NovaTap_Row(index, …)               a row of a list with this number in `Focus`: chooses and takes it
//   NovaTap_Button(index, …)            the same for a button. It counts when the finger leaves on it, and NovaUI_Button shows that it is pressed
//                                       (NovaPress.gml). So do an answer and a hint
//   NovaTap_Card(index, …)              something one looks at first: chooses it, and takes it when it is chosen already
//   NovaTap_Setting(index, …)           a row with a value: chooses it, and changes the value when it is chosen already
//   NovaTap_InRoom(x, y, width, height) like NovaTap_At, for what the flat view draws into the room itself

global.NovaTapRests = 0;
global.NovaTapped = {verb: "", time: 0, picture: 0};
global.NovaTapLeap = 1;    // how many leaves the next press of L or R turns
global.NovaTapAnswer = -1; // to a question, for its next step

// Whoever taps twice does not mean the page or the question that has just come, and neither does a finger that lies there already
function NovaTap_Rest() {
    global.NovaTapRests = current_time + 250;
    NovaPress_Forget();
}

// Whether something was not drawn for longer than this, in milliseconds: then it is another one now, or nobody can mean it any more. A picture that takes so
// long is no reason, because a finger lies there all the while. Whoever draws it marks it each time
function NovaTap_WasAway(thing, most) {
    var passed = current_time - thing.time;
    return passed > 2000 || (passed > most && NovaTap_Picture() > thing.picture + 1);
}

function NovaTap_Mark(thing) {
    thing.time = current_time;
    thing.picture = NovaTap_Picture();
}

// Where that lies in the picture, [x, y, width, height] in its pixels. Nobody means what he cannot see yet, or not any more: then it is undefined
function NovaTap_Place(x, y, width, height) {
    var ui = global.NovaUI;
    if (ui.alpha < 0.99 || current_time < global.NovaTapRests) return undefined;
    return [ui.x + x * ui.pixels, ui.y + y * ui.pixels, width * ui.pixels, height * ui.pixels];
}

function NovaTap_TakePlace(place) { return place == undefined || NovaClose_Covers() ? -1 : NovaTap_Take(place[0], place[1], place[2], place[3]); }

// What lies below a question or a message is out of reach
function NovaTap_Reaches() {
    var question = global.NovaMenuDialog;
    if (NovaClose_Covers()) return false;
    if (question != undefined && (current_time - question.time < 250 || NovaTap_Picture() <= question.picture + 1)) return false;
    return global.NovaUI.alpha >= 0.99 && current_time >= global.NovaTapRests && !instance_exists(oDialogueBox);
}

function NovaTap_At(x, y, width, height) { return NovaTap_Reaches() ? NovaTap_TakePlace(NovaTap_Place(x, y, width, height)) : -1; }

function NovaTap_On(x, y, width, height) { return NovaTap_At(x, y, width, height) >= 0; }

// The same for what a finger can also pull: the pointer that has come there, or -1 (NovaList.gml)
function NovaTap_Hold(x, y, width, height) {
    var place = NovaTap_Reaches() ? NovaTap_Place(x, y, width, height) : undefined;
    return place == undefined ? -1 : NovaTap_Catch(place[0], place[1], place[2], place[3]);
}

// The same for the flat view, in pixels of the room that the camera shows
function NovaTap_RoomPlace(x, y, width, height) {
    if (current_time < global.NovaTapRests) return undefined;
    var shown = NovaWorldRect(display_get_gui_width(), display_get_gui_height());
    var across = shown.w / CAM_W, down = shown.h / CAM_H;
    return [shown.x + (x - oCamera.X) * across, shown.y + (y - oCamera.Y) * down, width * across, height * down];
}

function NovaTap_InRoom(x, y, width, height) { return instance_exists(oDialogueBox) ? -1 : NovaTap_TakePlace(NovaTap_RoomPlace(x, y, width, height)); }

// So [wide, high] something has to be there for a finger
function NovaTap_RoomFinger() {
    var shown = NovaWorldRect(display_get_gui_width(), display_get_gui_height()), finger = NovaTouch_Finger();
    return [NovaPress_Wide(finger) * CAM_W / shown.w, finger * CAM_H / shown.h];
}

function NovaTap_Press(verb) {
    if (!input_player_connected()) NovaTap_FindDevice();
    global.NovaTapped = {verb: verb, time: current_time, picture: NovaTap_Picture()};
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
function NovaTap_Pressed(verb) { return global.NovaTapped.verb == verb && !NovaTap_WasAway(global.NovaTapped, 500) && input_check_pressed(verb); }

function NovaTap_Row(index, x, y, width, height) {
    if (!NovaTap_On(x, y, width, height)) return;
    Focus = index;
    NovaTap_Confirm();
}

function NovaTap_Button(index, x, y, width, height) {
    var press = NovaPress_On(NovaTap_Reaches() ? NovaTap_Place(x, y, width, height) : undefined);
    Focus = NovaPress_Chosen(index, Focus, press);
    if (press == NovaPress.Up) NovaTap_Confirm();
    return press;
}

function NovaTap_Card(index, x, y, width, height) {
    if (!NovaTap_On(x, y, width, height)) return;
    if (Focus == index) NovaTap_Confirm();
    else audio_play_sound(Sound_Text, 1, false);
    Focus = index;
}

// A value between two arrows, which are so far from its middle: one of them, or the value itself, which goes on to the next one. Answers false if the
// tap came to something else in the row
function NovaTap_Value(x, middle, far) {
    if (abs(x - middle) > far + 12) return false;
    NovaTap_Press(x < middle - far / 2 ? "left" : "right");
    return true;
}

// The row of such a value. Whoever wants to read what it is touches it, too, so the first tap only chooses it, wherever it came. Its arrows can be seen
// from then on. Answers whether a tap came to the rest of a row that was chosen already
function NovaTap_Setting(index, x, y, width, height, middle, far) {
    var at = NovaTap_At(x, y, width, height);
    if (at < 0) return false;
    if (Focus == index) return !NovaTap_Value(x + at * width, middle, far);
    Focus = index;
    audio_play_sound(Sound_Text, 1, false);
    return false;
}

// ---- What many pages have

// A hint on its strip, also that of a question. While somebody asks something only his own ones hear it (`answers`)
function NovaTap_Hint(hint, x, y, width, height) {
    if (beyond_party_apart() && hint[$ "wire"] != undefined) return NovaTap_Choose(NovaTap_Place(x, y, width, height), hint.wire);
    var press = NovaPress_On(!instance_exists(oDialogueBox) || hint[$ "answers"] != undefined ? NovaTap_Place(x, y, width, height) : undefined);
    if (press == NovaPress.Up) NovaTap_Follow(hint);
    return press;
}

// Those of the flat view that can be seen, in pixels of the screen (NovaHintRow). One ends in the middle between it and the next
function NovaTap_FlatHints(hints) {
    var last = array_length(hints) - 1, edges = [hints[0].x - hints[0].size / 2];
    for (var i = 0; i < last; i++) array_push(edges, (hints[i].x + hints[i].width + hints[i + 1].x) / 2);
    array_push(edges, hints[last].x + hints[last].width + hints[last].size / 2);
    NovaPress_Widen(edges, NovaPress_Wide(NovaTouch_Finger()));
    for (var i = 0; i <= last; i++) NovaTap_FlatHint(hints[i], edges[i], edges[i + 1]);
}

// On a phone answers end right above it, and it lies close to the lower edge of the screen
function NovaTap_FlatHint(hint, left = hint.x - hint.size / 2, right = hint.x + hint.width + hint.size / 2) {
    var finger = NovaTouch_Finger(), top = finger > 2 * hint.size ? min(hint.y - 0.7 * hint.size, display_get_gui_height() - finger) : hint.y - hint.size;
    var place = [left, top, right - left, max(2 * hint.size, finger)];
    if (beyond_party_apart() && hint[$ "wire"] != undefined) return NovaTap_Choose(place, hint.wire);
    var press = NovaPress_On(current_time >= global.NovaTapRests ? place : undefined);
    if (press == NovaPress.Up) NovaTap_Follow(hint);
    if (press == NovaPress.Down) NovaTap_DrawPress(hint.x - 0.25 * hint.size, hint.y - 0.65 * hint.size, hint.width + 0.5 * hint.size, 1.3 * hint.size);
}

// Something of the flat view is pressed. Its words come on top of this
function NovaTap_DrawPress(x, y, width, height) {
    draw_set_color(#8A7234); // the gold of our cursor, so dark that white words can be read on it
    draw_rectangle(x, y, x + width - 1, y + height - 1, false);
    draw_set_color(c_white);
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
    var finger = NovaMenu_Finger(), width = max(wide + 16, finger), height = max(28, finger);
    if (NovaTap_On(previous + (wide - width) / 2, y - height / 2, width, height)) NovaTap_Press("nova_bag_previous");
    else if (NovaTap_On(next + (wide - width) / 2, y - height / 2, width, height)) NovaTap_Press("nova_bag_next");
}

// The name of a leaf between them, so many after the open one
function NovaTap_Tab(after, x, y, width, height) {
    if (!NovaTap_On(x, y, width, height) || after == 0) return;
    global.NovaTapLeap = abs(after);
    NovaTap_Press(after > 0 ? "nova_bag_next" : "nova_bag_previous");
}

// Of a question, where `focus` is chosen now. It reads in its next step which one is meant
function NovaTap_Answer(answer, focus, x, y, width, height) {
    var press = NovaPress_On(NovaTap_Place(x, y, width, height));
    if (press != NovaPress.None) global.NovaTapAnswer = NovaPress_Chosen(answer, focus, press);
    if (press == NovaPress.Up) NovaTap_Confirm();
    return press;
}

function NovaTap_AnswerOr(chosen) {
    var answer = global.NovaTapAnswer;
    global.NovaTapAnswer = -1;
    return answer < 0 ? chosen : answer;
}

// These pages take a finger on this device. Only the choice goes to the game, on release.
function NovaTap_Choose(place, choice) {
    beyond_party_listen(true);
    var press = NovaPress_On(place);
    beyond_party_listen(false);
    if (press == NovaPress.Up) NovaPartyWire_Tap(choice);
    return press;
}

// ---- Messages, and what they ask

// An answer, as soon as the game takes one (oDialogueBox/Step_2). `place` is what NovaTap_Place or NovaTap_RoomPlace says
function NovaTap_Reply(answer, place) {
    if (!instance_exists(oDialogueBox) || oDialogueBox.Status != DialogueBoxStatus.Input || oDialogueBox.InputDelay > 0) return NovaPress.None;
    if (beyond_party_apart()) return NovaTap_Choose(place, NovaWireTap.Reply + answer);
    var press = NovaPress_On(place);
    oDialogueBox.InputChoice = NovaPress_Chosen(answer, oDialogueBox.InputChoice, press);
    if (press == NovaPress.Up) NovaTap_Press(NovaVerb_Confirm);
    return press;
}

// Those of the flat box: where the first one begins, counted from its middle, and where each of them ends. Their words begin at y
function NovaTap_FlatReplies(edges, middle, y) {
    var finger = NovaTap_RoomFinger(), high = max(26, finger[1]);
    edges = NovaPress_Widen(edges, finger[0]);
    for (var i = 0; i < array_length(edges) - 1; i++) {
        var left = middle + edges[i], width = edges[i + 1] - edges[i];
        if (NovaTap_Reply(i, NovaTap_RoomPlace(left, y + 7 - high / 2, width, high)) == NovaPress.Down) NovaTap_DrawPress(left + 2, y, width - 4, 16);
    }
}

// The text goes on, or closes, once it waits for that
function NovaTap_GoOn(place) {
    if (!instance_exists(oDialogueBox) || oDialogueBox.Status != DialogueBoxStatus.NextLineWait || NovaTap_TakePlace(place) < 0) return;
    NovaTap_Press(oDialogueBox.IsMenu ? NovaVerb_Confirm : "action");
}

// ---- What only one of them has

// The heroes on their stage: whoever is touched steps into the light, and who stands there already turns once. `low` is where the ground ends, below it
// stands the name between its arrows, which are so far from the middle
function NovaTap_Heroes(x, y, width, height, low, far) {
    var at = NovaTap_At(x, y, width, low);
    var below = at < 0 ? NovaTap_At(x, y + low, width, height - low) : -1;
    if (at < 0 && below < 0) return;
    var hero = -1, gap = 23; // half of the way to the next one, at most
    for (var i = 0; at >= 0 && i < NovaCustom_Count(); i++) {
        var away = abs(NovaSetup_HeroPlace(NovaSetup_HeroBeside(i)).x - x - at * width);
        if (away >= gap) continue;
        gap = away;
        hero = i;
    }
    if (hero < 0 && Focus == 0) {
        var px = x + below * width - 200;
        if (below >= 0 && abs(abs(px) - far) < 14) NovaTap_Press(px < 0 ? "left" : "right");
        return;
    }
    Focus = 0;
    if (hero >= 0) Draft.character = hero;
    if (hero >= 0) HeroTurn = current_time;
    audio_play_sound(Sound_Text, 1, false);
}

function NovaTap_Letter(index, place) {
    if (!NovaTap_On(place.x - 1.3, place.y - 1, place.width + 2.6, place.height + 2)) return;
    NameCell = index;
    NovaTap_Confirm();
}

// The first tap on an option only chooses it, and beside it one reads what it is. After that a switch turns, a choice has its arrows, and a bar goes to
// where it is touched. A link changes nothing: its arrow opens at once, its name with the second tap
function NovaTap_Option(state, index, row, y, height) {
    var layout = NovaOptions_Layout();
    var at = NovaTap_At(layout.row_x, y, layout.row_w, height);
    if (at < 0) return;
    var x = layout.row_x + at * layout.row_w - layout.value_right;
    var info = NovaOption_Info(row), kind = info.kind;
    var chosen = state.focus == index;
    state.focus = index;
    if (kind == "link" && (chosen || x > -24)) NovaTap_Confirm();
    else if (!chosen) audio_play_sound(Sound_Text, 1, false);
    else if (kind == "toggle" && x > -60) NovaTap_Confirm();                                                  // NovaOptions_DrawSwitch
    else if (kind == "volume") {
        var bar = NovaOptions_Bar(info), along = x + layout.value_right - bar.left;
        if (along > -8) NovaOptions_Change(row, NovaOption_At(info, along / bar.width));
    } else if (kind == "choice") NovaTap_Value(x + layout.value_right, layout.value_center, 34);
}

// A finger that goes along a bar takes its knob along, if that option is chosen. Otherwise this chooses it, like a tap, and no more
function NovaTap_Bar(state, list, index, row, y, height) {
    var info = NovaOption_Info(row), bar = NovaOptions_Bar(info), at = NovaList_Slide(list, bar.left, y, bar.width, height);
    if (at < 0) return;
    if (state.focus == index) {
        var value = NovaOption_At(info, at);
        if (value != NovaOption_Get(row)) NovaOptions_Change(row, value);
        NovaOptions_Look(row, 100);
        return;
    }
    state.focus = index;
    list.tapped = true;
    list.pointer = -1;
    audio_play_sound(Sound_Text, 1, false);
}

// An action in the list of buttons
function NovaTap_Binding(state, index, y, height) {
    var layout = NovaRemap_Layout(state.device);
    if (state.capture || !NovaRemap_Focusable(NovaRemap_Items(state.device)[index])) return;
    var at = NovaTap_At(layout.x, y, layout.width, height);
    if (at < 0) return;
    var key = layout.x + at * layout.width > (NovaRemap_KeyPlace(0)[0] + NovaRemap_KeyPlace(1)[0]) / 2 ? 1 : 0;
    if (state.bind_focus == index && (state.bind_key == key || state.device == Input_Index.Gamepad)) {
        NovaTap_Confirm();
        return;
    }
    state.bind_focus = index;
    state.bind_key = key;
    state.notice = "";
    audio_play_sound(Sound_Text, 1, false);
}

// A thing among the items, in both views. What it is can be read first, and a bag opens in the panel above it
function NovaTap_Thing(page, index, place) {
    var apart = beyond_party_apart();
    if (apart) beyond_party_listen(true);
    var hit = NovaTap_TakePlace(place) >= 0;
    if (apart) beyond_party_listen(false);
    if (!hit) return;
    if (apart) return NovaPartyWire_Tap(NovaWireTap.Thing + page * 32 + index);
    NovaTap_Select(page, index);
}

function NovaTap_Select(page, index) {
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
function NovaTap_Action(index, place) {
    if (!MenuEnable || !MenuItemGrid[# 1, index]) return NovaPress.None;
    if (instance_exists(oDialogueBox)) return NovaPress.None;
    if (beyond_party_apart()) return NovaTap_Choose(place, NovaWireTap.Action + index);
    var press = NovaPress_On(place);
    MenuSelectionIndex = NovaPress_Chosen(index, MenuSelectionIndex, press);
    if (press == NovaPress.Up) NovaTap_Confirm();
    return press;
}

// A row of squares on the chess board, counted from above: that square is chosen and taken
function NovaTap_Squares(row, at) {
    if (at < 0) return;
    SelectionX = min(7, floor(at * 8));
    SelectionY = row;
    NovaTap_Press("action");
}

// What he does after "Game Over", once
function NovaTap_Fate(index, place) {
    if (Quit || Rests > 0) return NovaPress.None;
    if (beyond_party_apart()) return NovaTap_Choose(place, NovaWireTap.Fate + index);
    var press = NovaPress_On(place);
    Selector_Index = NovaPress_Chosen(index, Selector_Index, press);
    if (press == NovaPress.Up) NovaTap_Press("menu_input");
    return press;
}
