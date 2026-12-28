// The buttons on a touch screen lie over the picture when a phone is held across, and beside it on a tablet. Whatever has to be read
// makes room for them. The program knows where they are: NovaTouch_Place(button) gives [x, y, width, height] in pixels of the screen,
// or undefined while there are none (library/pointer.cpp). NovaTouch_SetAside(button) says that the game has no use for one in this
// picture: it fades away, and comes back by itself when a picture is drawn without that. NovaTouch_SetFaint(button) lets one see through it in the
// same way. NovaTouch_Tapped() says whether a finger has just come that lies on none of them, and NovaTouch_IsOnSign() whether one lies on NovaTouch_Sign.
//
// Their size and their places are not always the same: in the game they are as the player wants them, on pages as always. But PAUSE and BAG do not move when a page
// opens: L and R come below them. Where a phone is held upright every page ends above them all, and all stay as they are in the game, with L and R between PAUSE
// and BAG. During a message only what it listens to is there, in the middle of where it is in the game, but not larger than usual. So whoever needs them asks in
// each picture. NovaTouch_SayUse() says at its beginning what it is.
// NovaTouch_IsAway(button) says whether one has been set aside in this picture, so that something else may lie there.
// NovaTouch_Place(button, NovaTouchUse.Play) is its place in the game, for what must not move when something opens, and NovaTouch_Seen(button) where it was in the
// last picture: the stick is where the thumb is. NovaTouch_Seen(button, use) is what one sees of it in such a picture while nobody touches it.
//
// A button is there when it has a use. L and R turn the leaves of a page, so in the game they have no place. If the player has put something on them they have the upper
// corners everywhere, and PAUSE and BAG lie on the lower edge. The one for the thing in hand comes with the first thing and shows it (NovaTouch_SayNeeds).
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
    for (var upright = 0; upright < 2; upright++) {
        NovaTouch_SetLayout(upright, ini_read_string("Controls", global.NovaTouchLayouts.keys[upright], ""));
        global.NovaTouchLayouts.kept[upright] = NovaTouch_Layout(upright);
    }
}

// Where the player has put them (NovaTouchPage.gml), for a screen that is wider than high and for the other one
global.NovaTouchLayouts = {keys: ["TouchLayout", "TouchLayoutUpright"], kept: ["", ""]};

function NovaTouch_HasLayouts() { return NovaTouch_Layout(false) != "" || NovaTouch_Layout(true) != ""; }

function NovaTouch_KeepLayouts() {
    var layouts = global.NovaTouchLayouts;
    for (var upright = 0; upright < 2; upright++) {
        var layout = NovaTouch_Layout(upright);
        if (layout == layouts.kept[upright]) continue;
        layouts.kept[upright] = layout;
        ini_open("options.ini");
        if (layout == "") ini_key_delete("Controls", layouts.keys[upright]);
        else ini_write_string("Controls", layouts.keys[upright], layout);
        ini_close();
    }
}

function NovaTouch_ForgetLayouts() {
    for (var upright = 0; upright < 2; upright++) NovaTouch_SetLayout(upright, "");
    NovaTouch_KeepLayouts();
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
    // What lies over the picture shows itself behind the page that moves them
    var plays = false;
    if (NovaTouchPage_IsOpen()) NovaTouch_SetUse(NovaTouchUse.Play);
    else if (NovaTouch_IsPage()) NovaTouch_SetUse(NovaTouchUse.Page);
    else if (instance_exists(oDialogueBox) || instance_exists(oLinkDeath)) NovaTouch_SayMessage();
    else {
        NovaTouch_SetUse(NovaTouchUse.Play);
        plays = true;
    }
    if (NovaTouch_There()) NovaTouch_SayNeeds(plays);
}

// What of them the game needs. The machines of the arcade ask for the button of the thing in hand, too, when they want a stake
function NovaTouch_SayNeeds(plays) {
    var used = NovaTouch_SayShoulders(), thing = global.NovaTouchThing, button = array_pop(used);
    thing.has_button = button >= NovaTouch.A && button <= NovaTouch.Y && !array_contains(used, button);
    if (plays && !global.ArcadeVP_Show && thing.has_button) NovaTouch_SayThing(thing, button);
}

// L and R are there for the machines of the arcade, and for what the player has put on them. Answers what the game uses, the button of the thing in hand at the end. The
// main menu says it as well: before an adventure nobody else has
function NovaTouch_SayShoulders() {
    static verbs = ["sword", "action", "map", "strafe", "inventory", "menu_access", "hud", "item"];
    var used = [];
    for (var i = 0; i < array_length(verbs); i++) array_push(used, NovaTouch_Of(NovaBinding(verbs[i])));
    NovaTouch_UseShoulders(global.ArcadeVP_Show || array_contains(used, NovaTouch.L) || array_contains(used, NovaTouch.R));
    return used;
}

// As long as there is nothing for it that button is away, as the slot in the row above is (NovaStatus.gml). It lights up when it comes for the first time. From then on the
// thing in hand lies on it instead of its letter, so nobody has to learn what X does. Function of oRender
function NovaTouch_SayThing(thing, button) {
    if (Status.parts[NovaStatusPart.Slot] <= 0) {
        NovaTouch_SetAside(button);
        thing.lacked++;
        return;
    }
    if (thing.lacked > 60) NovaTouch_LightUp(button);
    thing.lacked = 0;
    if (!Inventory_ItemIsEquiped) return;
    var item = Inventory_EquipedItem, object = ObjIndexFromItemClass(item.ItemClass);
    if (object == -1) return;
    var key = item.ItemClass * 100 + item.ItemIndex, size = round(NovaTouch_Place(button, NovaTouchUse.Play)[2]);
    if (thing.key != key || !surface_exists(thing.surface) || surface_get_width(thing.surface) != size) {
        // The game knows how each of them lies in a square of 16 pixels. They stay whole ones, as large as the letter was
        var scale = max(1, round(0.7 * size / 16)), edge = round((size - 16 * scale) / 2), picture = object_get_sprite(object);
        var offset = Inventory_GetPosOffset(picture, item.ItemIndex);
        thing.surface = NovaUI_BeginSurface(thing.surface, size, size, edge, edge, scale);
        NovaUI_Sprite(picture, item.ItemIndex, offset[0], offset[1]);
        NovaUI_EndSurface();
        thing.key = key;
    }
    NovaTouch_SetThing(button, thing.surface);
}

// `lacked`: in so many pictures there was nothing for it. `key` is what `surface` shows
global.NovaTouchThing = {surface: -1, key: -1, lacked: 0, has_button: false};

// Whether the thing in hand has a button of its own on the glass, which shows it while the game is played
function NovaTouch_ShowsThing() { return NovaTouch_There() && global.NovaTouchThing.has_button; }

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

// One sees through a button while Link is behind it, an enemy, who speaks to him, or the words in the box of the flat picture, which has its place. And one that the player has
// put over the hearts or the counters lets him see those
function NovaTouch_LookBehind(layout) {
    if (!NovaTouch_There()) return;
    var people = [oLink, instance_exists(oDialogueBox) ? NovaMessage_SpeakerOf(oDialogueBox) : noone, oEnemy], bodies = [];
    for (var i = 0; i < 3; i++) with (people[i]) if (i < 2 || CanHurtLink) array_push(bodies, NovaTouch_Body(layout)); // no enemy that waits unseen, and no chicken
    if (NovaTouch_IsMoved()) {
        // In the flat picture that is a strip with the hearts, the bar with the thing in hand, and the counters (NovaHUD_Draw)
        var tilted = NovaHD_On(), scale = tilted ? NovaStatus_Scale(layout) : layout.scale, left = tilted ? layout.stage_left : layout.x, top = tilted ? layout.stage_top : layout.y;
        var places = tilted ? Status.places : [[layout.width - 95, 14, 80, 26], [16, 17, 40, 43], [72, 14, 84, 20]];
        for (var i = 0; i < array_length(places); i++) array_push(bodies, [left + places[i][0] * scale, top + places[i][1] * scale, places[i][2] * scale, places[i][3] * scale]);
    }
    if (!NovaHD_On()) with (oDialogueBox) if (variable_instance_exists(id, "TextX")) { // as soon as it has been drawn
        array_push(bodies, [layout.world_left + (TextX - oCamera.X) * layout.world_x, layout.world_top + (TextY - oCamera.Y) * layout.world_y, SurfaceW * layout.world_x, SurfaceMaxH * layout.world_y]);
    }
    for (var button = NovaTouch.A; button <= NovaTouch.Pad; button++) {
        var place = NovaTouch_Seen(button);
        // Nothing is behind the corners of a round one
        var corner = button <= NovaTouch.Y || button == NovaTouch.Pad ? place[2] * 0.1 : 0;
        if (NovaUI_Room([place[0] + corner, place[1] + corner, place[2] - 2 * corner, place[3] - 2 * corner], bodies) < -3 * layout.world_x) NovaTouch_SetFaint(button);
    }
}

// Where an instance stands on the screen, in pixels as the buttons are
function NovaTouch_Body(layout) {
    var body = NovaStatus_Body(layout.world_x, layout.world_y);
    return [layout.world_left + body[0], layout.world_top + body[1], body[2], body[3]];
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

// The player may have put any of them anywhere (NovaTouchPage.gml). So these ask where they are, and not which ones lie at that edge usually. What cannot make
// room for one is seen through it (NovaTouch_LookBehind)

// The left and the upper edge of them all on a page, whatever is open now, [x, y]. On a phone that is held upright every page ends there
function NovaTouch_PageCorner() {
    var corner = [infinity, infinity];
    for (var button = NovaTouch.A; button <= NovaTouch.Pad; button++) {
        var place = NovaTouch_Place(button, NovaTouchUse.Page);
        if (place != undefined) corner = [min(corner[0], place[0]), min(corner[1], place[1])];
    }
    return corner;
}

// Those that the thumbs use all the time
#macro NovaTouchThumbs [NovaTouch.A, NovaTouch.B, NovaTouch.X, NovaTouch.Y, NovaTouch.Pad]

// How much of the screen is free around its middle between the D-pad and the round buttons, if they reach up into a picture that ends at y. With a `use` in such
// a picture (NovaTouchUse), whatever is open now. It is never too little to be read
function NovaTouch_FreeWidth(width, y, use = undefined) {
    var free = width, thumbs = NovaTouchThumbs;
    for (var i = 0; i < 5; i++) {
        var place = NovaTouch_Place(thumbs[i], use);
        if (place == undefined) return width;
        if (place[1] >= y || (use == undefined && NovaTouch_IsAway(thumbs[i]))) continue;
        free = min(free, 2 * max(place[0] - width / 2, width / 2 - place[0] - place[2]));
    }
    return NovaTouch_IsMoved() ? max(free, 0.3 * width) : free;
}

// Where the lower edge of the stage ends at the right: in its corner, or at the first of those buttons that reach up into it
function NovaTouch_RightEnd(layout) {
    var corner = layout.stage_left + layout.stage_width, middle = layout.stage_left + layout.stage_width / 2, bottom = layout.stage_top + layout.stage_height;
    return NovaTouch_RowEnd(NovaTouchThumbs, bottom - 0.3 * layout.stage_height, bottom, middle, corner);
}

// The same for any row of the picture: `corner`, or where the first of these buttons begins that lies in it at the right of the middle
function NovaTouch_RowEnd(buttons, top, bottom, middle, corner) {
    for (var i = 0; i < array_length(buttons); i++) {
        var place = NovaTouch_Place(buttons[i]);
        if (place == undefined || NovaTouch_IsAway(buttons[i]) || place[1] >= bottom || place[1] + place[3] <= top) continue;
        if (place[0] + place[2] / 2 > middle) corner = min(corner, place[0]);
    }
    return corner;
}

// From where to where a screen of this height is free between those of them that lie in the upper half of the game's part and those below that. One that the player
// has put into its middle takes nothing away
function NovaTouch_Free(buttons, height, use = undefined) {
    var free = [0, height], part = NovaTouch_Part(), half = part[1] + part[3] / 2, is_moved = NovaTouch_IsMoved();
    for (var i = 0; i < array_length(buttons); i++) {
        var place = NovaTouch_Place(buttons[i], use);
        if (place == undefined) continue;
        var middle = place[1] + place[3] / 2;
        if (is_moved && abs(middle - half) < 0.25 * part[3]) continue;
        if (middle < half) free[0] = max(free[0], place[1] + place[3]);
        else free[1] = min(free[1], place[1]);
    }
    return free;
}

// The highest piece from `top` to `bottom` in which none of them lies in the bars at both sides of a screen, each so wide: [from, to]. For something that stands in both
function NovaTouch_FreeRows(bar, width, top, bottom, use = undefined) {
    var taken = [];
    for (var button = NovaTouch.A; button <= NovaTouch.Pad; button++) {
        var place = NovaTouch_Place(button, use);
        if (place != undefined && (place[0] < bar || place[0] + place[2] > width - bar)) array_push(taken, place);
    }
    array_sort(taken, function(a, b) { return a[1] - b[1]; });
    array_push(taken, [0, bottom, 0, 0]);
    var free = [top, top], from = top;
    for (var i = 0; i < array_length(taken); i++) {
        var to = min(taken[i][1], bottom);
        if (to - from > free[1] - free[0]) free = [from, to];
        from = max(from, taken[i][1] + taken[i][3]);
    }
    return free;
}

// What is free of the bars at both sides of a picture that goes from `top` to `bottom`: between these buttons where they usually lie, or between all of them as soon as the
// player has moved one
function NovaTouch_FreeBeside(buttons, bar, top, bottom, width, height) {
    if (NovaTouch_IsMoved()) return NovaTouch_FreeRows(bar, width, top, bottom, NovaTouchUse.Play);
    var free = NovaTouch_Free(buttons, height, NovaTouchUse.Play);
    return [max(free[0], top), min(free[1], bottom)];
}

// How far down from y one can go until the first of these buttons begins, at most to `bottom`. 0 where one of them lies already
function NovaTouch_FreeBelow(buttons, y, bottom, use = undefined) {
    for (var i = 0; i < array_length(buttons); i++) {
        var place = NovaTouch_Place(buttons[i], use);
        if (place != undefined && place[1] + place[3] > y + 1) bottom = min(bottom, place[1]);
    }
    return max(0, bottom - y);
}
