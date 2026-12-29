// A list on a page that may be longer than its room. It glides to what is chosen, a finger or the mouse pulls it, and the wheel turns it. Its rows fade at
// both ends, where a small sign says that it goes on. A tap counts when the finger leaves, because nobody knows before that it is one: whoever pulls a list
// wants to read it, also one that does not go on, and touches a value on the way. A page without a list has one for that alone (NovaSetup_Draw).
//
//   list = NovaList_New()                                  one for each list, kept by the page
//   NovaList_Move(list, x, y, width, height, total, …)     in every picture before its rows: its room on the page, how high all of them are together, and
//                                                          where the chosen one lies, `from` and how `high`
//   list.shown                                             so far it has gone up: a row of it is at list.y + ITS PLACE - list.shown
//   list.hears                                             whether its rows may ask for a tap in this picture (NovaTap.gml)
//   NovaList_RowHeight(count, height)                      how high so many rows are in a room of this height
//   NovaList_Seen(list, y, height)                         how much can be seen of a row that is drawn there, 0 to 1
//   NovaList_Cursor(…), NovaList_DrawMore(…)               the light around the chosen row, and the signs
//   NovaList_Slide(list, x, y, width, height)              how far a finger has come that goes sideways there, along a bar, 0 to 1, or -1
//   NovaList_Return(list)                                  a button is pressed for what is chosen: if that is out of sight, it comes back
//   NovaList_Begin(list)                                   it holds something else now

function NovaList_New() {
    return {at: 0, shown: 0, total: 0, most: 0, time: -3000, picture: 0, ease: 0.7, y: 0, height: 0, from: -1, high: 0, tapped: false, hears: false, x: 0, width: 0,
        pointer: -1, pulled: false, slides: false, leaves: false, still: false, start: 0, finger_x: 0, finger_y: 0, speed: 0};
}

// Many rows lie closer together, so that all of them can be seen, but only as long as letters have room, or on the glass of a phone a finger. A list
// that goes on shows a part of its next row there, if that takes only a little more: otherwise it looks as if it ended
function NovaList_RowHeight(count, height) {
    // A row of letters can use 15 units at 1.05, including accents and descenders. Leave space between two such rows.
    var finger = NovaMenu_Finger(), least = max(finger, 18), share = floor(height / max(1, count) * 2) / 2;
    if (share >= max(18, finger * 0.95)) return min(share, max(finger, 26)); // nobody has to pull a list for the last bit of its rows
    var cut = height / (floor(height / least - 0.75) + 0.75);
    return finger > 0 && cut >= least && cut < least * 1.12 ? cut : least;
}

function NovaList_Begin(list) { list.time = -3000; }

function NovaList_Return(list) { if (list.from < list.at || list.from + list.high > list.at + list.height) list.from = -1; }

// `above` and `below` are how much beside the chosen row should be seen, too, when a button leads there. What a finger chooses stays where it is
function NovaList_Move(list, x, y, width, height, total, from, high, above = high, below = high) {
    var passed = current_time - list.time;
    var comes = NovaTap_WasAway(list, 250); // or it is new
    NovaTap_Mark(list);
    list.x = x;
    list.y = y;
    list.width = width;
    list.height = height;
    list.total = total;
    list.most = max(0, total - height);
    list.hears = false;
    if (comes) {
        list.at = 0;
        list.from = -1;
        list.pointer = -1;
        list.pulled = false;
    }
    if (from != list.from || high != list.high) {
        var beside = list.tapped ? 0 : 1;
        list.at = min(from - above * beside, max(list.at, from + high + below * beside - height));
        list.from = from;
        list.high = high;
        list.ease = 0.7;
    }
    list.tapped = false;
    list.at = clamp(list.at, 0, list.most);
    if (comes) list.shown = list.at;
    NovaList_Pull(list, max(1, passed));
    list.shown = list.pulled ? list.at : lerp(list.shown, list.at, 1 - power(list.ease, passed * 0.06));
}

// So far a finger moves by itself while it only touches something
function NovaList_Slip() { return max(4, NovaMenu_Finger() * 0.18); }

// It follows the finger as soon as that has moved a little, and goes on for a while when it is thrown
function NovaList_Pull(list, passed) {
    if (list.leaves) list.pointer = -1;
    list.leaves = false;
    var turned = NovaTap_Reaches() ? mouse_wheel_down() - mouse_wheel_up() : 0;
    if (turned != 0) {
        list.at = clamp(list.at + turned * 30, 0, list.most);
        list.ease = 0.7;
    }
    if (list.pointer < 0) {
        list.pointer = NovaTap_Hold(list.x, list.y, list.width, list.height);
        if (list.pointer < 0) return;
        list.still = abs(list.at - list.shown) < 3; // otherwise it only stops the list
        list.at = list.shown;
        list.finger_x = device_mouse_x_to_gui(list.pointer);
        list.finger_y = device_mouse_y_to_gui(list.pointer);
        list.speed = 0;
        list.slides = false;
    }
    var here = device_mouse_y_to_gui(list.pointer), pixels = global.NovaUI.pixels;
    var way = (list.finger_y - here) / pixels, beside = abs(device_mouse_x_to_gui(list.pointer) - list.finger_x) / pixels;
    if (max(abs(way), beside) >= NovaList_Slip()) list.still = false;
    if (!device_mouse_check_button(list.pointer, mb_left)) {
        if (list.pulled) {
            list.at = clamp(list.at + list.speed * 208, 0, list.most); // begins as fast as the finger was
            list.ease = 0.92;
        } else if (list.still && NovaTap_Reaches()) {
            NovaTap_Give(list.finger_x, list.finger_y);
            list.hears = true;
            list.tapped = true;
        }
        list.leaves = list.slides; // a bar still hears in this picture where the finger was at last, which is far from the one before where pictures are few
        if (!list.leaves) list.pointer = -1;
        list.pulled = false;
        return;
    }
    if (!list.pulled) {
        if (list.slides || abs(way) < max(NovaList_Slip(), beside)) return;
        list.pulled = true;
        list.start = list.at;
        list.finger_y = here;
        way = 0;
    }
    var at = clamp(list.start + way, 0, list.most);
    if (at != list.start + way) { // at its end it waits for the way back
        list.start = at;
        list.finger_y = here;
    }
    list.speed = lerp(list.speed, (at - list.at) / passed, 0.4);
    list.at = at;
}

// It has to begin there, and then the list stays where it is
function NovaList_Slide(list, x, y, width, height) {
    if (list.pointer < 0 || list.pulled) return -1;
    var ui = global.NovaUI, from = (list.finger_x - ui.x) / ui.pixels, row = (list.finger_y - ui.y) / ui.pixels;
    var here = (device_mouse_x_to_gui(list.pointer) - ui.x) / ui.pixels;
    if (abs(from - x - width / 2) > width / 2 + 8 || row < y || row >= y + height || (!list.slides && abs(here - from) < NovaList_Slip())) return -1;
    list.slides = true;
    return clamp((here - x) / width, 0, 1);
}

// Letters lie in the middle of a row. They fade before they come to the end of the list, so they never lie on the frame around it
function NovaList_Seen(list, y, height) {
    var beside = (height - 15) / 2, inside = min(y - list.y, list.y + list.height - y - height) + beside;
    var full = min(beside, 6), gone = min(full - 4, -2);
    return clamp((inside - gone) / (full - gone), 0, 1);
}

// The light goes ahead to where a button leads, and stays on its row while the list is moved. `y` is the place of the row
function NovaList_Cursor(list, x, y, width, height, alpha = 1) {
    var moved = list.pulled || list.ease > 0.8;
    if (moved && abs(list.at - list.shown) > 0.1) global.NovaMenuLight.time = -1;
    var py = list.y + y - (moved ? list.shown : list.at);
    NovaMenu_Cursor(x, py, width, height, alpha * NovaList_Seen(list, py, height));
}

// x is its middle, and they stand so far `out` of its room. A click on such an end moves it by half of what one sees
function NovaList_DrawMore(list, x, out) {
    var way = 0;
    if (list.at > 1) {
        NovaRemap_DrawMore(x, list.y - out, -1);
        if (NovaTap_On(list.x, list.y - 10, list.width, 10)) way = -1;
    }
    if (list.at < list.most - 1) {
        NovaRemap_DrawMore(x, list.y + list.height + out, 1);
        if (NovaTap_On(list.x, list.y + list.height, list.width, 10)) way = 1;
    }
    if (way == 0) return;
    list.at = clamp(list.at + way * list.height / 2, 0, list.most);
    list.ease = 0.7;
    audio_play_sound(Sound_Text, 1, false);
}
