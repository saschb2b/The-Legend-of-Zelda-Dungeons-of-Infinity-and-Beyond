// The place of the title alone, for pictures of it outside of the game: "page NovaStill_Place", or with our logo "page NovaStill_Title".
// "set global NovaStill.x 900" and the like move the camera: its eye, how far off the way straight down it looks, and its lens
// (NovaVista_Look). name_x to name_high say where a name will be laid over the picture. tools/title_pictures.py makes the pictures.
global.NovaStill = {x: 908, y: 2212, z: 330, tilt: 75.17, lens: 1.69, storm: 1, strikes: 0, first: 0.12, last: 1, blur: 0.5, time: 900,
    name_x: 0, name_y: 0, name_wide: 0, name_high: 0};

function NovaStill_Place(named = false) {
    var width = display_get_gui_width(), height = display_get_gui_height(), still = global.NovaStill;
    var view = NovaVista_Look(still.x, still.y, still.z, still.tilt, still.lens, {left: 0, top: 0, right: 300 * width / height, bottom: 300});
    view.storm = still.storm;
    view.strikes = still.strikes;
    view.first = still.first;
    view.last = still.last;
    view.blur = still.blur;
    view.name_x = still.name_x;
    view.name_y = still.name_y;
    view.name_wide = still.name_wide;
    view.name_high = still.name_high;
    if (named) NovaTitle_KeepDark(view, 1);
    still.time++; // Without a storm the last drops that are in the air have to land.
    view.time = still.time;
    with (oTitle) visible = false;
    NovaVista_Open();
    NovaVista_DrawHero(NovaVista_HeroX, NovaVista_HeroY);
    NovaVista_Draw(view);
    NovaVista_Show(0, 0, width, height);
}

function NovaStill_Title() {
    NovaStill_Place(true);
    var seen = global.NovaScreen, logo = NovaTitle_Logo(1000), scale = seen.scale;
    logo.gleam = -1;
    logo.shine = 0;
    logo.light = 0;
    var wide = logo.width * scale;
    // Pixels of the window are the units here
    seen.scale = 1;
    NovaLogo_DrawParts(round((logo.x - seen.left) * scale - NovaLogo_GateX * wide / NovaLogo_Wide),
        round((logo.y - seen.top) * scale - NovaLogo_GateY * wide / NovaLogo_Wide), wide, logo);
    seen.scale = scale;
}

// The way from the title down to the hero without a logo and without a menu, for a film: "page NovaStill_Journey". It begins at once with the
// place as the title leaves it, and after `hold` steps the camera sets off. From `hold` + 110 on it is exactly where the camera of a new adventure
// is so many steps after `hold` + 40, so both films can be faded into each other.
global.NovaStill_Hold = 200;
global.NovaStill_Begin = undefined;

function NovaStill_Journey() {
    global.NovaStill_Begin ??= oNovaStage.Frame;
    var width = display_get_gui_width(), height = display_get_gui_height(), time = oNovaStage.Frame - global.NovaStill_Begin, hold = global.NovaStill_Hold;
    // The title waits here, and the lightning of its loudest beat comes once more
    var view = NovaTitle_View(1000 + time), bolt = 75;
    view.wait = time < bolt && time >= bolt - 20 ? bolt - time : -1;
    view.strikes = time >= bolt && time < bolt + 3 ? 1 : 0;
    NovaTitle_KeepDark(view, 0); // No name lies over it
    var menu = NovaVista_Look(787, 2052, 260, 69.8, 1.9);
    menu.first = 0.6;
    menu.last = 0.78;
    menu.blur = min(1, global.NovaHDBlur * 0.16);
    view = NovaVista_Between(view, menu, NovaTitle_Swing((time - hold) / 110));
    var flown = time - hold - 40;
    if (flown > 0) {
        var part = clamp(flown / (NovaFlight_Long - 14), 0, 1), from = view, sharp = NovaTitle_Smooth(0, 50, flown);
        part = lerp(NovaTitle_Smooth(0, 1, part), part * part * part * (part * (part * 6 - 15) + 10), 0.5);
        view = NovaFlight_View({from: from, from_y: NovaVista_HeroY, hero_y: NovaVista_HeroY, hurries: false}, part);
        view.first = lerp(from.first, 0.27, sharp);
        view.last = lerp(from.last, 1, NovaTitle_Smooth(70, 170, flown));
        view.blur = lerp(from.blur, global.NovaHDBlur / 10, sharp);
    }
    view.time = 1000 + time;
    with (oTitle) visible = false;
    NovaVista_Open();
    NovaVista_DrawHero(NovaVista_HeroX, NovaVista_HeroY, -1, global.NovaVista_Who, time >= bolt + 6 && time < bolt + 66);
    NovaVista_Draw(view);
    NovaVista_Show(0, 0, width, height);
}
