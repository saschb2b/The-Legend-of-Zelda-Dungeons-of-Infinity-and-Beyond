// The place behind the title and the main menu: the floor in front of the castle, where every adventure begins, and the valley around it. The
// program draws it with the HD-2D view and has functions of its own with these names. Without that there is nothing to see.
//
// Between its first and its last picture:
//   NovaVista_OpenFor(w, h)       in a Pre-Draw event, before every picture: it gets the size of the window, and makes a part of what is
//                                 still missing. The game will show its rooms w and h large. Gives whether it is there: that takes the program a while,
//                                 which also finds out then what suits the computer
//   NovaVista_OpenWall(open)      whether there is a hole in the castle's wall already. _IsWallOpen() says it. It takes some pictures until one
//                                 sees that, and as long as _HasPicture() says so the last one can still be shown
//   NovaVista_Begin, _Hero        around the hero's picture, then where he is, in the room of the game, and where his light is (NovaLantern.gml).
//                                 _Lantern() says how large its flame is, from 0 to 1
//   NovaVista_Draw(view)          a struct: x, y, z the point in the middle, tilt and away of the camera, width and height that are seen
//                                 there. play how far it is on its way to the game's camera, whose picture has its corner at play_x, play_y
//                                 of the rooms, and in the window at play_left, play_top, where it is play_wide and play_high large. storm
//                                 how hard it rains, wait the steps until lightning strikes and strikes whether it does now, clouds how many
//                                 hang between the towers of the castle and veil how much of them is before the camera, first and last (the
//                                 sharp rows), blur, swift whether everything flies by or the menu lies over it, time. name_x, name_y the
//                                 middle of our logo in parts of the picture and name_wide, name_high half its size: no window of the castle
//                                 is lit behind it
//   NovaVista_Show(x, y, w, h)    in a Draw event
//   NovaVista_Cover(surface, alpha)  the same for a surface as large as the glass, over all of that, also behind the buttons of a phone
//   NovaVista_Expect(w, h, long, x, y)  a new adventure begins at this place. Makes a part of what the game's first picture there needs, which it shows
//                                 so large and there in the window, for about so many milliseconds. Gives whether something is missing
function NovaVista_OpenFor(W, H){ return true; }
function NovaVista_Close(){}
function NovaVista_OpenWall(open){}
function NovaVista_IsWallOpen(){ return false; }
function NovaVista_HasPicture(){ return false; }
function NovaVista_Begin(){}
function NovaVista_Hero(X, Y, Light){}
function NovaVista_Own(Who, Walk, Lamp){}
function NovaVista_Lantern(){ return 0; }
function NovaVista_Draw(view){}
function NovaVista_Show(X, Y, W, H){}
function NovaVista_Cover(surface, alpha){}
function NovaVista_Expect(W, H, Long, X, Y){ return false; }

// The distant castle and sky keep moving on the drivers that would spend minutes on the trees.
function NovaVista_OnlySky() { return global.NovaSlowDriver && !global.NovaHDView; }

// How large the game will show its rooms
function NovaVista_Rooms() {
    var part = NovaTouch_Part();
    return NovaWorldRect(part[2], part[3]);
}

function NovaVista_Open() {
    var shown = NovaVista_Rooms();
    return NovaVista_OpenFor(shown.w, shown.h);
}

// For every picture in which not much moves. Then the flight into the game never has to wait. In the dark there is more time
function NovaVista_Prepare(dark = false) {
    if (NovaVista_OnlySky()) return false;
    var shown = NovaVista_Rooms(), part = NovaTouch_Part();
    return NovaVista_Expect(shown.w, shown.h, dark ? 12 : 3, part[0] + shown.x, part[1] + shown.y);
}

// Where the hero waits. From there the game lets him walk to the north into its first picture (oIntro)
#macro NovaVista_HeroX 896
#macro NovaVista_HeroY 1552
// The foot of the place in the castle's wall where a bomb makes a hole
#macro NovaVista_HoleX 936
#macro NovaVista_HoleY 584

// Which of the characters he is: the one of the last adventure, with the lamp that he has there, as the game counts them
global.NovaVista_Who = 0;
global.NovaVista_Lamp = 0;

// Whether a player has a run that was saved behind the wall
function NovaVista_HasBeenIn(player) {
    var run = NovaSave_Summary(player);
    return run.saved && run.floor > 0;
}

// The title shows who played last and whether the wall is open, long before the menu has read the players. So that is noted whenever they are written
global.NovaVista_Noted = -1;

function NovaVista_Note() {
    var run = NovaSave_Summary(global.UserIndex), hero = run.character, open = NovaVista_HasBeenIn(global.UserIndex), note = (hero * 2 + open) * 4 + run.lamp + 1;
    if (note == global.NovaVista_Noted) return;
    global.NovaVista_Noted = note;
    ini_open("nova-menu.ini");
    ini_write_real("Title", "Hero", hero);
    ini_write_real("Title", "Lamp", run.lamp);
    ini_write_real("Title", "WallOpen", open);
    ini_close();
}

function NovaVista_Remember() {
    ini_open("nova-menu.ini");
    global.NovaVista_Who = clamp(floor(ini_read_real("Title", "Hero", 0)), 0, LinkCharacters - 1);
    global.NovaVista_Lamp = floor(ini_read_real("Title", "Lamp", 0));
    NovaVista_OpenWall(ini_read_real("Title", "WallOpen", 0) > 0.5);
    ini_close();
}

// The hero from behind, as the game draws him. `walk` counts his steps, -1 when he stands. Then he can lean his head back to look up. `swing` is that of
// the lantern at his belt
global.NovaVista_Walk = [[96, 16, 2], [0, 32, 1], [112, 288, 0], [48, 304, 2], [112, 304, 2], [64, 304, 1], [80, 304, 0], [96, 304, 2]];

function NovaVista_DrawHero(x, y, walk = -1, who = global.NovaVista_Who, looks_up = false, lamp = global.NovaVista_Lamp, swing = 0) {
    if (NovaVista_OnlySky()) return;
    var sheet = global.LinkCharacterSpr[who];
    var left = floor(x) - 8, top = floor(y) - 21;
    var body = [16, 32], down = looks_up ? 1 : 0, low = 8;
    if (walk >= 0) {
        var step = global.NovaVista_Walk[floor(walk) mod 8];
        body = [step[0], step[1]];
        down = step[2];
        low = 10;
    }
    NovaVista_Begin();
    draw_sprite_part(sheet, 0, body[0], body[1], 16, 16, left, top + low);
    draw_sprite_part(sheet, 0, 32, 0, 16, 16, left, top + down);
    NovaVista_Own(who < LinkCharacters ? who : LinkCharacter.Link, walk, lamp);
    NovaVista_Hero(floor(x), floor(y), NovaLantern_DrawBefore(floor(x), floor(y), walk, lamp, swing));
}

// What a camera sees whose eye is here. It looks to the north, `tilt` degrees off the way straight down. The larger the number of its lens, the
// more it takes in
function NovaVista_Look(x, y, z, tilt, lens = 1.6, seen = global.NovaScreen) {
    var away = 792;
    return {x: x, y: y - away * dsin(tilt), z: z - away * dcos(tilt), tilt: tilt, away: away, width: (seen.right - seen.left) * lens, height: (seen.bottom - seen.top) * lens, up: 0,
        eye_y: y, eye_z: z, lens: lens, play: 0, storm: 1, wait: -1, strikes: 0, clouds: 0, veil: 0, first: 0.12, last: 1, blur: global.NovaHDBlur / 10, time: 0,
        name_x: 0, name_y: 0, name_wide: 0, name_high: 0};
}

// So many degrees further up it looks while it waits on an upright screen. The hero stands in the lower part of the picture there, too, nothing
// comes before him, and the name has the clouds for itself
function NovaVista_Raised() { return 0.87 * (darctan((global.NovaScreen.bottom - global.NovaScreen.top) / 937) - 17.75); }

// What the camera sees on its way from one view to another
function NovaVista_Between(from, to, part) {
    var view = {}, names = variable_struct_get_names(from);
    for (var i = 0; i < array_length(names); i++) variable_struct_set(view, names[i], lerp(variable_struct_get(from, names[i]), variable_struct_get(to, names[i]), part));
    return view;
}
