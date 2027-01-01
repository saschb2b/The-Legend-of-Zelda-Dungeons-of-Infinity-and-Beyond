// The very first start. Nobody has played here before, so nobody is asked anything either: the first touch on the title leads into the forest, as Link and
// on the Hero's Path. The main menu, and before it the question about the statistics, come when this adventure is over or left.
//
// The menu's room lies between the title and the game all the same, because it makes the players and knows the way to the hero. It shows nothing of itself:
// oMenu has the page "first", on which the name of the game fades from the place, and then the camera flies.

#macro NovaFirst_Patience 300  // steps until it goes on without the flight, if the place does not come

// From the beginning of such a start until the first touch
global.NovaFirst = false;

// With the other settings of this device, before the game has written anything: there are no players, nothing that comes with them, and nobody has chosen
// anything
function NovaFirst_Load() {
    global.NovaFirst = !file_exists(USERSFILE) && !file_exists("Users_Temp") && !file_exists("nova-menu.ini") && !NovaFirst_HasChosen();
}

// Even a restart before the first adventure must keep the original answer.
function NovaFirst_Calm(answer = undefined) {
    if (!ini_key_exists("Accessibility", "AtFirst")) ini_write_real("Accessibility", "AtFirst", answer ?? NovaWindow_Calm());
}

// Whether options.ini, which is open, has one of these. Everything else in it may have come with the original, or the program has written it by itself, like
// the Off of HDR after a start that nobody has seen (engine/app/hdr_trial.h)
function NovaFirst_HasChosen() {
    var chosen = {
        Accessibility: ["MenuText", "BetweenRooms", "Shaking", "Flashes", "FlickeringFire", "DarkRooms", "DoorLight"],
        Audio: ["Vibration", "MuteMusic"],
        Controls: ["ButtonPictures", "LookInvert", "LookSpeed", "RightStick", "TouchOpacity", "TouchSize", "TouchStick"],
        Custom: ["Characters", "Music", "Online", "Outfit"],
        Display: ["AlwaysSplit", "Camera", "Companion", "ExtendedView", "FrameLimit", "FrameRate", "FullScreen", "HD2D", "HD2DBlur", "HD2DQuality", "IntegerScale", "Rotation", "RunTimer", "Shoulder", "SmoothMotion", "SquarePixels"],
        Preferences: ["AppList", "CanSkipTitle", "Language", "Lantern", "Seasons", "StreamOverlay"],
        Privacy: ["Streaming"],
        Statistics: ["Send"],
        Together: ["Internet"],
        Updates: ["Automatic"]
    };
    var sections = variable_struct_get_names(chosen);
    for (var i = 0; i < array_length(sections); i++) {
        var keys = chosen[$ sections[i]];
        for (var j = 0; j < array_length(keys); j++) {
            if (global.NovaSlowDriver && keys[j] == "HD2D" && ini_read_real("Display", "HD2DSlow", 0) == 1) continue;
            if (ini_key_exists(sections[i], keys[j])) return true;
        }
    }
    return false;
}

// Of oMenu, when it begins. Whoever has a controller that cannot play here hears that first (NovaPadHelp.gml)
function NovaFirst_Comes() {
    var comes = global.NovaFirst && !NovaPad_Locked() && !beyond_bench_asked();
    global.NovaFirst = false;
    if (comes) NovaMenu_KeepLast(application_surface, true);
    return comes;
}

function NovaFirst_Step() {
    NovaParty_Listen();
    NovaMenuPlace_Step(false);
    if (NovaFlight_Can() || PlaceTime > NovaFirst_Patience) NovaSetup_Begin();
}

// The place as the title sees it, but no longer with the name above it: the windows of the castle that were dark behind its letters light up. Whoever was
// faster than the camera finds it where it comes to rest
function NovaFirst_View() {
    var view = NovaTitle_View(max(PlaceFrom ?? 0, NovaTitle_Theme + 14) + PlaceTime), name = 1 - NovaTitle_Smooth(0, 20, PlaceTime);
    view.name_wide *= name;
    view.name_high *= name;
    return view;
}

function NovaFirst_Draw() {
    var seen = global.NovaScreen;
    NovaMenu_DrawLast(seen.left, seen.top, seen.right - seen.left, seen.bottom - seen.top);
    NovaTitleWords_DrawAnswer();
    NovaTouch_Only();
}
