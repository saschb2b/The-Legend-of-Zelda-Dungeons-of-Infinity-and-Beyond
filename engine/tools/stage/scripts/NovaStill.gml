// The place of the title alone, for pictures of it outside of the game: "page NovaStill_Place", or with our logo "page NovaStill_Title".
// "set global NovaStill.x 900" and the like move the camera: its eye, how far off the way straight down it looks, and its lens
// (NovaVista_Look). tools/title_pictures.py makes the pictures.
global.NovaStill = {x: 940, y: 2212, z: 385, tilt: 73.33, lens: 1.69, storm: 1, strikes: 0, first: 0.12, last: 1, blur: 0.5, time: 900};

function NovaStill_Place() {
    var width = display_get_gui_width(), height = display_get_gui_height(), still = global.NovaStill;
    var view = NovaVista_Look(still.x, still.y, still.z, still.tilt, still.lens, {left: 0, top: 0, right: 300 * width / height, bottom: 300});
    view.storm = still.storm;
    view.strikes = still.strikes;
    view.first = still.first;
    view.last = still.last;
    view.blur = still.blur;
    view.time = still.time;
    with (oTitle) visible = false;
    NovaVista_Open(false);
    NovaVista_DrawHero(NovaVista_HeroX, NovaVista_HeroY);
    NovaVista_Draw(view);
    NovaVista_Show(0, 0, width, height);
}

function NovaStill_Title() {
    NovaStill_Place();
    var seen = global.NovaScreen, logo = NovaTitle_Logo(1000), scale = seen.scale;
    logo.gleam = -1;
    logo.glow = 0;
    var wide = logo.width * scale;
    // Pixels of the window are the units here
    seen.scale = 1;
    NovaLogo_DrawParts(round((logo.x - seen.left) * scale - NovaLogo_RingX * wide / NovaLogo_Wide),
        round((logo.y - seen.top) * scale - NovaLogo_RingY * wide / NovaLogo_Wide), wide, logo);
    seen.scale = scale;
}
