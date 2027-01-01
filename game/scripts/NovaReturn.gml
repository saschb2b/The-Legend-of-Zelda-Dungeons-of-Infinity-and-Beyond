// The way from the main menu back into a saved run, in one shot as well. The game only saves behind the castle's wall, so there is a hole in it, and a
// fire burns behind that. The camera flies along the path and through the hole into the dark. Out of that comes the room where the run goes on.
//
// The game opens that room at once, behind the last picture of the menu, but takes its first step only when the camera is through. Meanwhile the
// HD-2D view makes what its first picture needs.

#macro NovaReturn_Long 84    // steps until the camera is in the hole,
#macro NovaReturn_Short 22   // or it would take so many from the beginning when a button is pressed
#macro NovaReturn_Black 3    // and so many it stays dark at least
#macro NovaReturn_Dark 0.86  // the part of the way after which it gets dark

global.NovaReturn = undefined;

// Only from a menu that has shown the place with the open wall
function NovaReturn_Can() { return PlaceSeen > 20 && NovaVista_IsWallOpen(); }

// Of oMenu, right before the room changes
function NovaReturn_Begin() {
    var view = NovaMenuPlace_View();
    global.NovaReturn = {
        steps: 0,         // since then
        part: 0,          // of the way that is behind the camera, and how much of it comes with every step
        pace: 1 / NovaReturn_Long,
        hurries: false,
        black: 0,         // steps in the dark
        misses: true,     // whether the game's first picture still needs something
        last: NovaFlight_KeepLast(), who: NovaMenu_Hero(), from: view,
    };
    PlaceStays = true;
    NovaPassage_Begin(NovaReturn_Step, NovaReturn_DrawPlace, NovaReturn_Show);
}

function NovaReturn_Step() {
    NovaParty_Listen();
    var way = global.NovaReturn;
    if (way.steps == 0) Time_PauseStart();
    way.steps++;
    NovaRain_Listen(way.from.time + way.steps);
    if (way.steps > 10 && NovaAnything_Pressed()) way.hurries = true;
    if (way.hurries) way.pace = min(way.pace + 0.004, 1 / NovaReturn_Short);
    var before = way.part;
    way.part = min(1, before + way.pace);
    if (before < NovaReturn_Dark && way.part >= NovaReturn_Dark) NovaTitleRain_Fade((1 - way.part) / way.pace + NovaReturn_Black);
    if (way.part < 1) return NovaPassage_Stands;
    NovaTouch_Fill(global.NovaHDView);
    way.black++;
    if (way.black <= NovaReturn_Black || (way.misses && way.black < NovaFlight_Most)) return NovaPassage_Stands;
    if (surface_exists(way.last)) surface_free(way.last);
    global.NovaReturn = undefined;
    NovaTitleRain_End();
    NovaVista_Close();
    NovaLogo_Free();
    NovaPassage_End();
    Time_PauseEnd();
    return NovaPassage_GoesOn;
}

// It sinks over the hero and the bend of the path, below the crowns, and looks into the hole all the time. It gets faster until the end. Two trees
// stand in the middle of the way, and it goes around them as the path does
function NovaReturn_View(way) {
    var from = way.from, part = power(way.part, 1.7);
    var x = NovaFlight_Bend(from.x, 862, 934, NovaVista_HoleX, part);
    var y = NovaFlight_Bend(from.eye_y, 1760, 1180, NovaVista_HoleY + 6, part);
    var z = NovaFlight_Bend(from.eye_z, 130, 40, 13, part);
    x += 31 * exp(-sqr((y - 1031) / 140));
    // The hole itself is too close at the end to say where it looks, so that is a place further behind it
    var deep = NovaVista_HoleY - 250, off = from.tilt - darctan2(from.eye_y - deep, from.eye_z - 13);
    var view = NovaVista_Look(x, y, z, darctan2(y - deep, z - 13) + off * (1 - NovaTitle_Smooth(0, 0.8, part)), lerp(from.lens, 1.5, part), NovaScreen_In(window_get_width(), window_get_height()));
    view.up = from.up * (1 - NovaTitle_Smooth(0, 0.8, part));
    var sharp = NovaTitle_Smooth(0, 40, way.steps);
    view.first = lerp(from.first, view.first, sharp);
    view.last = lerp(from.last, 1, sharp);
    view.blur = lerp(from.blur, view.blur, sharp);
    view.swift = true;
    view.time = from.time + way.steps;
    return view;
}

function NovaReturn_DrawPlace() {
    var way = global.NovaReturn;
    NovaTouch_SetUse(NovaTouchUse.Play);
    if (way.steps == 0) return;
    if (way.part < 1) {
        // He sets off as well
        var walked = max(0, way.steps - 10);
        if (!NovaVista_Open()) return;
        NovaVista_DrawHero(NovaVista_HeroX, NovaVista_HeroY - walked, walked > 0 ? walked * 0.2 : -1, way.who);
        NovaVista_Draw(NovaReturn_View(way));
    }
    // The game has just loaded the run, and that alone takes a slow device a while
    if (way.steps > 2) way.misses = NovaVista_Prepare(way.part >= 1);
}

function NovaReturn_Show() {
    var way = global.NovaReturn, width = window_get_width(), height = window_get_height();
    draw_set_alpha(1);
    draw_set_color(c_white);
    if (way.steps > 0 && way.part < 1) NovaVista_Show(0, 0, width, height);
    var dark = way.steps == 0 ? 0 : NovaTitle_Smooth(NovaReturn_Dark, 0.985, way.part), glass = 1 - NovaTitle_Smooth(0, 26, way.steps);
    if (dark > 0) {
        draw_set_color(c_black);
        draw_set_alpha(dark);
        draw_rectangle(0, 0, width, height, false);
        draw_set_alpha(1);
        draw_set_color(c_white);
    }
    if (glass > 0 && surface_exists(way.last)) draw_surface_stretched_ext(way.last, 0, 0, width, height, c_white, glass);
}
