// The way from the main menu into a new adventure, in one shot, because it is one place: the glass of the menu goes away, the camera flies down
// to the hero, between the crowns of old trees beside the path, and turns until it stands where the game's camera stands. Meanwhile he walks in.
//
// The game opens its first room at once, behind the last picture of the menu, and makes its floor. Then it waits. It goes on when the hero has to
// walk, so its steps, its dice and the player's time are the same as without all this, and at the end its picture appears in the place of ours.
// What the HD-2D view needs for that was made while the title and the menu stood there (NovaVista_Prepare).

#macro NovaFlight_First 4    // steps that the game takes before it waits
#macro NovaFlight_Long 230   // steps until its picture is alone
#macro NovaFlight_GameX 768  // the corner of its first picture
#macro NovaFlight_GameY 1296
#macro NovaFlight_Walk 38    // of the hero until he stands where the player can move him
#macro NovaFlight_Short 46   // steps that are left when a button is pressed: he sets off at once, and is there before the last ones
#macro NovaFlight_Most 900   // so many it waits at most for what the game's picture still lacks

global.NovaFlight = undefined;
global.NovaFlown = false;     // The adventure began with it. Then the view of the rooms has no opening of its own

// Only from a menu that has shown the place already
function NovaFlight_Can() { return PlaceSeen > 20; }

// The glass of the menu, which fades over the first pictures
function NovaFlight_KeepLast() {
    var last = surface_create(surface_get_width(application_surface), surface_get_height(application_surface));
    surface_copy(last, 0, 0, application_surface);
    return last;
}

// Of oMenu, right before the room changes
function NovaFlight_Begin() {
    var view = NovaMenuPlace_View(), fades = global.NovaHDView ? 14 : 30;
    global.NovaFlight = {
        steps: 0,           // since the room has changed
        time: 0,            // the same, or since a button made it short
        left: NovaFlight_Long,
        fades: fades,       // so many before the end the game's picture appears. In the flat view it is another one
        walks: fades + NovaFlight_Walk,  // so many before the end the game goes on, because he has to walk
        waits: false,
        misses: true,       // whether the game's first picture still lacks something. Before that is there he does not set off
        hurries: false,
        last: NovaFlight_KeepLast(), picture: -1,
        who: NovaMenu_Hero(), hero_y: NovaVista_HeroY, walked: 0,
        from: view, from_y: NovaVista_HeroY, view: view, seen: global.NovaScreen,
    };
    global.NovaFlown = true;
    PlaceStays = true;
    NovaPassage_Begin(NovaFlight_Step, NovaFlight_DrawPlace, NovaFlight_Show);
}

function NovaFlight_End() {
    var flight = global.NovaFlight;
    if (surface_exists(flight.last)) surface_free(flight.last);
    if (surface_exists(flight.picture)) surface_free(flight.picture);
    global.NovaFlight = undefined;
    NovaTitleRain_End();
    NovaVista_Close();
    NovaLogo_Free();
    NovaPassage_End();
}

// The game's own functions for buttons rest while it waits
function NovaFlight_Pressed() {
    if (keyboard_check_pressed(vk_anykey)) return true;
    for (var i = 0; i < gamepad_get_device_count(); i++) {
        if (!gamepad_is_connected(i)) continue;
        for (var button = gp_face1; button <= gp_padr; button++) if (gamepad_button_check_pressed(i, button)) return true;
    }
    return false;
}

function NovaFlight_Step() {
    var flight = global.NovaFlight;
    if (flight.steps == NovaFlight_First) {
        flight.waits = true;
        Time_PauseStart();
        // The rain of its first room is there
        NovaTitleRain_Fade(12);
    }
    if (flight.steps > 10 && flight.left > NovaFlight_Short && NovaFlight_Pressed()) {
        flight.hurries = true;
        flight.from = flight.view;
        flight.from_y = flight.hero_y;
        flight.time = 0;
        flight.left = NovaFlight_Short;
        flight.fades = NovaFlight_Short - NovaFlight_Walk;
        flight.walks = NovaFlight_Short;
    }
    flight.steps++;
    flight.time++;
    NovaFireworks_Listen(flight.from.time + flight.time);
    if (!flight.waits || !flight.misses || flight.left > flight.walks + 1 || flight.time > NovaFlight_Most) flight.left--;
    if (flight.left <= 0) {
        NovaFlight_End();
        return NovaPassage_GoesOn;
    }
    if (flight.steps <= NovaFlight_First) return NovaPassage_Unseen;
    if (flight.left > flight.walks) return NovaPassage_Stands;
    if (flight.waits) {
        flight.waits = false;
        Time_PauseEnd();
    }
    return flight.left > flight.fades ? NovaPassage_Unseen : NovaPassage_GoesOn;
}

// ---- The camera

function NovaFlight_Bend(from, first, second, to, part) {
    var rest = 1 - part;
    return rest * rest * rest * from + 3 * rest * rest * part * first + 3 * rest * part * part * second + part * part * part * to;
}

// How far below the middle of the picture the camera shows the hero, in heights of the picture
function NovaFlight_Row(y, z, tilt, lens, hero_y) { return dtan(darctan2(z, y - hero_y) - 90 + tilt) * 2.64 / lens; }

// What it sees when `part` of the way is behind it. It sinks between the crowns and rises again behind the hero, who stays in the lower half of
// the picture all the time: how it looks follows from that
function NovaFlight_View(flight, part) {
    var from = flight.from;
    // The game's camera stands still while he comes into its picture. This one goes there with him, a little ahead
    var rest = max(0, flight.hero_y - NovaFlight_GameY - 198), game_y = NovaFlight_GameY + rest * (0.4 + 0.6 * rest / 58);
    // Its eye, how it looks, and how much its lens takes in
    var there_x = NovaFlight_GameX + 128, there_y = game_y + 369, there_z = 381, there_tilt = 34, there_lens = 1.288;
    var x, y, z, row = lerp(NovaFlight_Row(from.eye_y, from.eye_z, from.tilt, from.lens, flight.from_y), NovaFlight_Row(there_y, there_z, there_tilt, there_lens, flight.hero_y), part);
    if (flight.hurries) {
        x = lerp(from.x, there_x, part);
        y = lerp(from.eye_y, there_y, part);
        z = lerp(from.eye_z, there_z, part);
    } else {
        x = NovaFlight_Bend(from.x, 850, 896, there_x, part);
        y = NovaFlight_Bend(from.eye_y, 1975, 1790, there_y, part);
        z = NovaFlight_Bend(from.eye_z, 20, 10, there_z, part);
        row -= 0.22 * dsin(180 * part);
    }
    var lens = from.lens * power(there_lens / from.lens, part);
    var view = NovaVista_Look(x, y, z, 90 + darctan(row * lens / 2.64) - darctan2(z, y - flight.hero_y), lens, flight.seen);
    // The rest is how the game's lens differs from ours
    var width = window_get_width(), height = window_get_height(), shown = NovaWorldRect(width, height);
    view.play = lerp(from.play, 1, NovaTitle_Smooth(flight.hurries ? 0 : 0.55, 1, part));
    view.play_x = NovaFlight_GameX;
    view.play_y = game_y;
    view.play_wide = width / shown.w;
    view.play_high = height / shown.h;
    return view;
}

// ---- The picture

function NovaFlight_DrawPlace() {
    var flight = global.NovaFlight;
    if (flight.steps == 0) return;
    // In its first steps the game has let him walk already
    var is_new = flight.steps <= NovaFlight_First, y = is_new ? NovaVista_HeroY : flight.waits ? min(NovaVista_HeroY, oLink.y + 1.5 * (flight.left - flight.walks)) : oLink.y;
    var walks = y != flight.hero_y;
    flight.hero_y = y;
    if (walks) flight.walked += 0.27;

    var part = clamp(flight.time / (flight.time + flight.left - flight.fades), 0, 1);
    part = flight.hurries ? NovaTitle_Ease(0, 1, part) : lerp(NovaTitle_Smooth(0, 1, part), part * part * part * (part * (part * 6 - 15) + 10), 0.5);
    var view = NovaFlight_View(flight, part), sharp = NovaTitle_Smooth(0, 50, flight.time);
    view.first = lerp(flight.from.first, 0.27, sharp);
    view.last = lerp(flight.from.last, 1, sharp);
    view.blur = lerp(flight.from.blur, global.NovaHDBlur / 10, sharp);
    view.swift = true;
    view.time = flight.from.time + flight.time;
    if (!is_new && !flight.waits && instance_exists(oIntro)) {
        view.wait = oIntro.alarm[1];
        view.strikes = !global.GlobalLighting;
    }
    flight.view = view;
    var width = window_get_width(), height = window_get_height();
    if (surface_exists(flight.picture) && (surface_get_width(flight.picture) != width || surface_get_height(flight.picture) != height)) surface_free(flight.picture);
    // The camera and the hero have arrived. All that still moves goes on in the game's picture: two such views at once are too much for a handheld
    if (global.NovaHDView && surface_exists(flight.picture)) return;
    if (!NovaVista_Open()) return;
    NovaVista_DrawHero(is_new ? NovaVista_HeroX : oLink.x, y, walks ? flight.walked : -1, flight.who);
    NovaVista_Draw(view);
    if (flight.left > flight.fades + 1) {
        // The game has just made its first floor, and that alone takes a slow device a while
        if (!is_new) flight.misses = NovaVista_Prepare();
        return;
    }
    // It lets the game's picture through, so it is made on a surface
    if (!surface_exists(flight.picture)) flight.picture = surface_create(width, height);
    surface_set_target(flight.picture);
    NovaVista_Show(0, 0, width, height);
    surface_reset_target();
}

function NovaFlight_Show() {
    var flight = global.NovaFlight, width = window_get_width(), height = window_get_height();
    draw_set_alpha(1);
    draw_set_color(c_white);
    if (flight.steps > 0) {
        if (flight.left > flight.fades) NovaVista_Show(0, 0, width, height);
        else if (surface_exists(flight.picture)) draw_surface_ext(flight.picture, 0, 0, 1, 1, 0, c_white, global.NovaHDView ? sqr(min(1, flight.left / flight.fades)) : NovaTitle_Smooth(0, flight.fades + 1, flight.left));
    }
    var glass = 1 - NovaTitle_Smooth(0, 26, flight.steps);
    if (glass > 0 && surface_exists(flight.last)) draw_surface_stretched_ext(flight.last, 0, 0, width, height, c_white, glass);
}
