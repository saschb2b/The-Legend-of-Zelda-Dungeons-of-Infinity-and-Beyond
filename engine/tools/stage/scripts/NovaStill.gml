// The place of the title alone, for pictures of it outside of the game: "page NovaStill_Place", or with our logo "page NovaStill_Title".
// "set global NovaStill.x 330" and the like move the camera. tools/title_pictures.py makes the pictures.
global.NovaStill = {x: 352, y: 50, z: 38, tilt: 61, away: 1000, width: 400, height: 300, storm: 0.25, open: 1, moon: 0, flash: 0, bolt: 0, bolt_at: 0, strike: 0,
    lamps: 1, first: 0.30, last: 0.95, blur: 0.5, time: 900};

function NovaStill_Place() {
    var width = display_get_gui_width(), height = display_get_gui_height();
    var view = global.NovaStill;
    with (oTitle) visible = false;
    NovaVista_Open(false);
    view.width = view.height * width / height;
    NovaVista_DrawHero(352, 166);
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
