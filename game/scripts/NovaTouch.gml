// The buttons on a touch screen lie over the picture when a phone is held across, and beside it on a tablet. Whatever has to be read
// makes room for them. The program knows where they are: NovaTouch_Place(button) gives [x, y, width, height] in pixels of the screen,
// or undefined while there are none (library/pointer.cpp). NovaTouch_SetAside(button) says that the game has no use for one in this
// picture: it fades away, and comes back by itself when a picture is drawn without that. NovaTouch_SetFaint(button) lets one see through it in the
// same way. NovaTouch_Tapped() says whether a finger has just come that lies on none of them, and NovaTouch_IsOnSign() whether one lies on NovaTouch_Sign.
//
// Their size and their places are not always the same: in the game they are as the player wants them, on pages as always. But where a phone is held upright every
// page ends above them, and they stay as they are in the game. During a message only what it listens to is there, in the middle of where it is in the game, but not
// larger than usual. So whoever needs them asks in each picture. NovaTouch_SayUse() says at its beginning what it is. NovaTouch_IsAway(button) says whether one has
// been set aside in this picture, so that something else may lie there.
// NovaTouch_Place(button, NovaTouchUse.Play) is its place in the game, for what must not move when something opens, and NovaTouch_Seen(button) where it was in the
// last picture: the stick is where the thumb is.
//
// The game has 16:9 in the middle of a phone that is held across, and 4:3 above the buttons of one that is held upright: NovaTouch_Part() is that part of what
// scripts draw on, [x, y, width, height] in pixels. The place of the title, of the main menu and of the HD-2D view goes on behind the buttons.
// NovaTouch_Fill(true) says so (oNovaScreen, NovaLayout_Fill), and scripts have all of the display then. The flat picture ends at that part.

enum NovaTouch {
    A, B, X, Y, L, R, Select, Start, Status, Pad
}

// What a picture is for them (TouchControls::Use)
enum NovaTouchUse {
    Page, Message, Play, Show
}

function NovaTouch_There() { return NovaTouch_Place(NovaTouch.Status) != undefined; }

// ---- How the player wants them (Options > Controls). That belongs to this screen, so it is in options.ini

// way: 0 is the D-pad, 1 the stick, which everybody has who has not chosen. size: 0 to 14, from 80 % to 150 %, or -1 as long as nobody has chosen one: then a
// phone that is held upright has larger ones (NovaTouch_Size). clear: 0 to 10, from hardly there to solid
global.NovaTouchWish = {way: 1, size: -1, clear: 5};

// While options.ini is open
function NovaTouch_Load() {
    var size = ini_read_real("Controls", "TouchSize", 0);
    global.NovaTouchWish = {way: ini_read_real("Controls", "TouchStick", 1) == 1 ? 1 : 0, size: size > 0 ? clamp(NovaTouch_SizeStep(size / 100), 0, 14) : -1,
        clear: clamp(round(ini_read_real("Controls", "TouchOpacity", 5)), 0, 10)};
    NovaTouch_Wish(global.NovaTouchWish);
}

function NovaTouch_SizeStep(size) { return round(20 * size) - 16; }

function NovaTouch_Wish(wish) { NovaTouch_Choose(wish.way == 1, wish.size < 0 ? 0 : 0.8 + 0.05 * wish.size, wish.clear / 10); }

function NovaTouch_SetWish(name, value) {
    var wish = global.NovaTouchWish;
    wish[$ name] = value;
    NovaTouch_Wish(wish);
    if (name == "way") NovaOption_Write("Controls", "TouchStick", value);
    if (name == "size" && value >= 0) NovaOption_Write("Controls", "TouchSize", 80 + 5 * value);
    if (name == "size" && value < 0) NovaOption_Forget("Controls", "TouchSize");
    if (name == "clear") NovaOption_Write("Controls", "TouchOpacity", value);
}

// ---- In each picture

function NovaTouch_IsPage() {
    return instance_exists(oInventory) || instance_exists(oMenu_Game) || instance_exists(oMap) || instance_exists(oSave) || instance_exists(oChessBoard) || NovaEnd_Comes();
}

// What it is for them. On a page they lie as always, so every page fits between them, and there as beside a message a finger has to come right onto one. A page
// of an upright phone ends above L and R, so there nothing changes below that when it opens
function NovaTouch_SayUse() {
    if (NovaTouch_IsPage()) NovaTouch_SetUse(NovaTouchUse.Page);
    else if (instance_exists(oDialogueBox) || instance_exists(oLinkDeath)) NovaTouch_SayMessage();
    else NovaTouch_SetUse(NovaTouchUse.Play);
}

// A message, an offer and "Game Over" listen to a few actions. What the player has put none of them on goes away, except D-pad, A and B: that is where the
// thumbs rest
function NovaTouch_SayMessage() {
    NovaTouch_SetUse(NovaTouchUse.Message);
    if (!NovaTouch_There()) return;
    var verbs = ["action", "sword", NovaVerb_Confirm, NovaVerb_Back, "left", "right", "up", "down"], used = [];
    NovaTouch_Need(verbs);
    for (var i = 0; i < array_length(verbs); i++) array_push(used, NovaTouch_Of(NovaBinding(verbs[i])));
    for (var button = NovaTouch.X; button <= NovaTouch.R; button++) if (!array_contains(used, button)) NovaTouch_SetAside(button);
}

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

// One sees through a button while Link is behind it, or who speaks to him, or the words in the box of the flat picture, which has its place
function NovaTouch_LookBehind(layout) {
    if (!NovaTouch_There()) return;
    var people = [oLink, instance_exists(oDialogueBox) ? NovaMessage_SpeakerOf(oDialogueBox) : noone], bodies = [];
    for (var i = 0; i < 2; i++) with (people[i]) {
        var body = NovaStatus_Body(layout.world_x, layout.world_y);
        array_push(bodies, [layout.world_left + body[0], layout.world_top + body[1], body[2], body[3]]);
    }
    if (!NovaHD_On()) with (oDialogueBox) {
        array_push(bodies, [layout.world_left + (x + 7 - oCamera.X) * layout.world_x, layout.world_top + (y + 7 - oCamera.Y) * layout.world_y, SurfaceW * layout.world_x, SurfaceMaxH * layout.world_y]);
    }
    for (var button = NovaTouch.A; button <= NovaTouch.Pad; button++) {
        var place = NovaTouch_Seen(button);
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

// The colours of the four round ones, so that a sign has that of the button that it means. White for all others, and while none of them is there
function NovaTouch_Colour(binding) {
    static colours = [#7EE2BD, #FD9B82, #90C8ED, #F9D17C];
    var button = NovaTouch_There() ? NovaTouch_Of(binding) : -1;
    return button >= NovaTouch.A && button <= NovaTouch.Y ? colours[button] : c_white;
}

// Something at this place of the screen says what a button does right now, [x, y, width, height] in pixels. A finger on it holds that button, as long as this is said in
// every picture
function NovaTouch_Sign(binding, x, y, width, height) {
    var button = NovaTouch_There() ? NovaTouch_Of(binding) : -1;
    if (button >= 0) NovaTouch_SetSign(button, x, y, width, height);
}

// For a picture that waits for one button, or for a finger wherever it comes: all others go away, for as long as this is called in every picture
function NovaTouch_Only(binding = undefined) {
    if (!NovaTouch_There()) return;
    var only = binding == undefined ? -1 : NovaTouch_Of(binding);
    if (only < 0 && binding != undefined) return;
    for (var button = NovaTouch.A; button <= NovaTouch.Pad; button++) if (button != only) NovaTouch_SetAside(button);
}

// The place of the round button that begins first at the left: X, or B while X is away
function NovaTouch_FirstRound() { return NovaTouch_Place(NovaTouch_IsAway(NovaTouch.X) ? NovaTouch.B : NovaTouch.X); }

// How much of the screen is free around its middle between the D-pad and the round buttons, if they reach up into a picture that ends at y. With a `use` in such
// a picture (NovaTouchUse), whatever is open now
function NovaTouch_FreeWidth(width, y, use = undefined) {
    var pad = NovaTouch_Place(NovaTouch.Pad, use);
    if (pad == undefined || pad[1] >= y) return width;
    var first = use == undefined ? NovaTouch_FirstRound() : NovaTouch_Place(NovaTouch.X, use);
    return 2 * min(width / 2 - pad[0] - pad[2], first[0] - width / 2);
}

// Where the lower edge of the stage ends at the right: in its corner, or at the round buttons if they reach up into it
function NovaTouch_RightEnd(layout) {
    var corner = layout.stage_left + layout.stage_width;
    var place = NovaTouch_FirstRound();
    return place == undefined || place[1] >= layout.stage_top + layout.stage_height ? corner : min(corner, place[0]);
}

// From where to where a screen of this height is free between those of them that lie in the upper half of the game's part and those below that
function NovaTouch_Free(buttons, height, use = undefined) {
    var free = [0, height], part = NovaTouch_Part(), middle = part[1] + part[3] / 2;
    for (var i = 0; i < array_length(buttons); i++) {
        var place = NovaTouch_Place(buttons[i], use);
        if (place == undefined) continue;
        if (place[1] + place[3] / 2 < middle) free[0] = max(free[0], place[1] + place[3]);
        else free[1] = min(free[1], place[1]);
    }
    return free;
}

// How far down from y one can go until the first of these buttons begins, at most to `bottom`. 0 where one of them lies already
function NovaTouch_FreeBelow(buttons, y, bottom, use = undefined) {
    for (var i = 0; i < array_length(buttons); i++) {
        var place = NovaTouch_Place(buttons[i], use);
        if (place != undefined && place[1] + place[3] > y + 1) bottom = min(bottom, place[1]);
    }
    return max(0, bottom - y);
}
