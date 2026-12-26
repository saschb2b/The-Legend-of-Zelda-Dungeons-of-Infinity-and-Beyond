// The buttons on a touch screen lie over the picture when a phone is held across, and beside it on a tablet. Whatever has to be read
// makes room for them. The program knows where they are: NovaTouch_Place(button) gives [x, y, width, height] in pixels of the screen,
// or undefined while there are none (library/pointer.cpp). NovaTouch_SetAside(button) says that the game has no use for one in this
// picture: it fades away, and comes back by itself when a picture is drawn without that. NovaTouch_SetFaint(button) lets one see through it in the
// same way. NovaTouch_Tapped() says whether a finger has just come that lies on none of them.
//
// The game has 16:9 in the middle of a phone that is held across, and 4:3 above the buttons of one that is held upright. But the place of the title and
// of the main menu goes on behind the buttons: oNovaScreen says so with NovaTouch_Fill(true), and the flight into the game ends it. NovaTouch_Part()
// is the game's part meanwhile, [x, y, width, height] in pixels.

enum NovaTouch {
    A, B, X, Y, L, R, Select, Start, Status, Pad
}

function NovaTouch_There() { return NovaTouch_Place(NovaTouch.Status) != undefined; }

// PAUSE, BAG and STATUS lie where there is the most to read. Those that none of these actions needs go away for as long as this is
// called in every picture. Answers which of them stay
function NovaTouch_Need(verbs) {
    if (!NovaTouch_There()) return [];
    var needed = [];
    for (var i = 0; i < array_length(verbs); i++) {
        var binding = NovaBinding(verbs[i]);
        if (binding.__type == "gamepad button") array_push(needed, binding.__value);
    }
    var stay = [];
    var buttons = [[NovaTouch.Select, gp_select], [NovaTouch.Start, gp_start], [NovaTouch.Status, gp_stickr]];
    for (var i = 0; i < array_length(buttons); i++) {
        if (array_contains(needed, buttons[i][1])) array_push(stay, buttons[i][0]);
        else NovaTouch_SetAside(buttons[i][0]);
    }
    return stay;
}

// One sees through a button while Link is behind it, or who speaks to him
function NovaTouch_LookBehind(layout) {
    if (!NovaTouch_There()) return;
    var people = [oLink, instance_exists(oDialogueBox) ? NovaMessage_SpeakerOf(oDialogueBox) : noone], bodies = [];
    for (var i = 0; i < 2; i++) with (people[i]) {
        var body = NovaStatus_Body(layout.world_x, layout.world_y);
        array_push(bodies, [layout.world_left + body[0], layout.world_top + body[1], body[2], body[3]]);
    }
    for (var button = NovaTouch.A; button <= NovaTouch.Pad; button++) {
        var place = NovaTouch_Place(button);
        // Nothing is behind the corners of a round one
        var corner = button <= NovaTouch.Y || button == NovaTouch.Pad ? place[2] * 0.1 : 0;
        if (NovaUI_Room([place[0] + corner, place[1] + corner, place[2] - 2 * corner, place[3] - 2 * corner], bodies) < -3 * layout.world_x) NovaTouch_SetFaint(button);
    }
}

// Which of them presses this button of a gamepad, or -1
function NovaTouch_Of(binding) {
    static numbers = [gp_face2, gp_face1, gp_face3, gp_face4, gp_shoulderl, gp_shoulderr, gp_select, gp_start, gp_stickr];
    return binding.__type == "gamepad button" ? array_get_index(numbers, binding.__value) : -1;
}

// For a picture that waits for one button, or for a finger wherever it comes: all others go away, for as long as this is called in every picture
function NovaTouch_Only(binding = undefined) {
    if (!NovaTouch_There()) return;
    var only = binding == undefined ? -1 : NovaTouch_Of(binding);
    if (only < 0 && binding != undefined) return;
    for (var button = NovaTouch.A; button <= NovaTouch.Pad; button++) if (button != only) NovaTouch_SetAside(button);
}

// How much of the screen is free around its middle between the D-pad and the round buttons, if they reach up into a picture that ends at y
function NovaTouch_FreeWidth(width, y) {
    var pad = NovaTouch_Place(NovaTouch.Pad);
    if (pad == undefined || pad[1] >= y) return width;
    return 2 * min(width / 2 - pad[0] - pad[2], NovaTouch_Place(NovaTouch.X)[0] - width / 2);
}

// Where the lower edge of the picture ends at the right: in its corner, or at the round buttons if they reach up into it
function NovaTouch_RightEnd(layout) {
    var corner = layout.world_left + layout.world_width;
    var place = NovaTouch_Place(NovaTouch.X);
    return place == undefined || place[1] >= layout.world_top + layout.world_height ? corner : min(corner, place[0]);
}

// From where to where a screen of this height is free between those of them that lie in its upper half and those in its lower half
function NovaTouch_Free(buttons, height) {
    var free = [0, height];
    for (var i = 0; i < array_length(buttons); i++) {
        var place = NovaTouch_Place(buttons[i]);
        if (place == undefined) return free;
        if (place[1] + place[3] / 2 < height / 2) free[0] = max(free[0], place[1] + place[3]);
        else free[1] = min(free[1], place[1]);
    }
    return free;
}
