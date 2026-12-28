// An answer, a button of a page or a hint under a finger or the mouse. It counts when the finger leaves on it, as a row of a list does (NovaList.gml): whoever
// slides away from it before that has done nothing. As long as the finger lies on it, it looks pressed, and it is the chosen one, so that a button that
// somebody presses meanwhile means the same.
//
//   press = NovaPress_On(place)                    what is with it in this picture. `place` is a part of the picture (NovaTap_Place), or undefined while it
//                                                  hears nothing. A page asks for it in every picture, for each of them
//   chosen = NovaPress_Chosen(index, chosen, press)  which one of several is the chosen one then
//   NovaPress_Forget()                             another question or page has come
//   NovaPress_Widen(edges, least)                  room for a finger on things that stand beside each other

enum NovaPress {
    None,
    Down, // a finger lies on it that has come to it
    Away, // it has just slid away
    Up    // it has left on it: this counts
}

global.NovaPressed = {pointer: -1, x: 0, y: 0, there: false, before: undefined, time: 0, picture: 0};

function NovaPress_Forget() { global.NovaPressed.pointer = -1; }

function NovaPress_On(place) {
    var held = global.NovaPressed;
    if (place == undefined || NovaClose_Covers()) return NovaPress.None;
    if (NovaTap_WasAway(held, 500)) NovaPress_Forget(); // what it lay on is not there any more
    if (held.pointer < 0) {
        held.pointer = NovaTap_Catch(place[0], place[1], place[2], place[3]);
        if (held.pointer < 0) return NovaPress.None;
        held.there = false;
        held.before = undefined;
    } else if (!NovaPress_IsIn(place, held.x, held.y)) return NovaPress.None;
    // By its middle it is known again in the next picture, also if it moves
    held.x = place[0] + place[2] / 2;
    held.y = place[1] + place[3] / 2;
    NovaTap_Mark(held);
    var was = held.there, down = device_mouse_check_button(held.pointer, mb_left);
    held.there = NovaPress_IsIn(place, device_mouse_x_to_gui(held.pointer), device_mouse_y_to_gui(held.pointer), NovaPress_Slip());
    if (!down) NovaPress_Forget();
    if (held.there) return down ? NovaPress.Down : NovaPress.Up;
    return was ? NovaPress.Away : NovaPress.None;
}

// So far beside it a finger may get, in pixels of the screen: it moves a little while it only touches something, as in a list (NovaList_Slip)
function NovaPress_Slip() { return max(min(display_get_gui_width() / 100, display_get_gui_height() / 75), 0.18 * NovaTouch_Finger()); }

function NovaPress_IsIn(place, x, y, beside = 0) {
    return x >= place[0] - beside && y >= place[1] - beside && x < place[0] + place[2] + beside && y < place[1] + place[3] + beside;
}

// When the finger slides away, everything is as it was before
function NovaPress_Chosen(index, now, press) {
    var held = global.NovaPressed;
    if (press == NovaPress.None) return now;
    if (press == NovaPress.Away) return held.before ?? now;
    held.before = held.before ?? now;
    return index;
}

// ---- As large as a finger needs it: 7 mm high (NovaMenu_Finger) and 9 mm wide

function NovaPress_Wide(finger) { return finger * 9 / 7; }

// `edges` says where the first one begins and where each of them ends. The outer ones grow outwards, and those between them take from them
function NovaPress_Widen(edges, least) {
    var last = array_length(edges) - 1;
    if (last < 1) return edges;
    if (last > 2) {
        var lacks = max(0, (last - 2) * least - edges[last - 1] + edges[1]) / 2;
        edges[1] -= lacks;
        edges[last - 1] += lacks;
        for (var i = 2; i < last - 1; i++) edges[i] = max(edges[i], edges[i - 1] + least);
        for (var i = last - 2; i > 1; i--) edges[i] = min(edges[i], edges[i + 1] - least);
    }
    edges[0] = min(edges[0], edges[1] - least);
    edges[last] = max(edges[last], edges[last - 1] + least);
    return edges;
}
