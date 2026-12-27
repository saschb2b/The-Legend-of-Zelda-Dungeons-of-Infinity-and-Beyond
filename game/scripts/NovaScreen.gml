// The picture of the title and of the main menu has as many pixels as the window, so whatever is drawn on it can be as sharp as the
// screen: letters and our logo with a filter, pictures of the game with their square pixels. These are functions of oNovaScreen.
//
// Pages are laid out on 400x300 units, from 0 to 400 and from -38 to 262. They are shown as large as they fit into the window and
// in its middle, or into the part that the buttons of a phone leave to the game. Wider and higher windows, also upright phones, show
// more of the place around them:
//   global.NovaScreen.left, top, right, bottom   what is seen, in the same units
//   global.NovaScreen.scale                      pixels of the window for one unit
//   global.NovaMenuInset                         units beside the page at each side, 0 on 4:3
// 0, -38 always lies on a whole pixel. In other rooms, where pages are drawn into surfaces, only the 400x300 units are there.

global.NovaScreen = {left: 0, top: -38, right: 400, bottom: 262, scale: 1};

// What is seen in a window of this size
function NovaScreen_In(width, height) {
    var part = NovaTouch_Part(), scale = min(part[2] / 400, part[3] / 300);
    var left = -(part[0] + floor((part[2] - 400 * scale) / 2)) / scale;
    var top = -38 - (part[1] + floor((part[3] - 300 * scale) / 2)) / scale;
    return {left: left, top: top, right: left + width / scale, bottom: top + height / scale, scale: scale};
}

function NovaScreen_Fit() {
    WindowW = max(1, window_get_width());
    WindowH = max(1, window_get_height());
    var seen = NovaScreen_In(WindowW, WindowH);
    global.NovaScreen = seen;
    global.NovaMenuInset = -seen.left;

    camera_set_view_size(view_camera[0], WindowW / seen.scale, WindowH / seen.scale);
    camera_set_view_pos(view_camera[0], seen.left, seen.top);
    view_set_wport(0, WindowW);
    view_set_hport(0, WindowH);
    surface_resize(application_surface, WindowW, WindowH);
    display_set_gui_maximise();
}

// A window can change while it is open: on a desktop, in a browser, when a phone is turned. And its buttons come with a finger and go with a controller
function NovaScreen_Follow() {
    var width = max(1, window_get_width()), height = max(1, window_get_height()), now = NovaScreen_In(width, height), seen = global.NovaScreen;
    if (WindowW != width || WindowH != height || now.left != seen.left || now.top != seen.top || now.scale != seen.scale) {
        NovaScreen_Fit();
        with (oMenu) PlaceIsDrawn = false; // for this window
    }
}

function NovaScreen_Free() {
    global.NovaScreen = {left: 0, top: -38, right: 400, bottom: 262, scale: 1};
    global.NovaMenuInset = 0;
    display_set_gui_maximise(-1, -1);
    application_surface_draw_enable(true);
}
