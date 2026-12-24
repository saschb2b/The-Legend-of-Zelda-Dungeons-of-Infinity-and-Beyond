// The place behind the title and the main menu: a clearing at night, and an old road to the gate of the castle. The program draws it
// with the HD-2D view and has functions of its own with these names. Without that there is nothing to see.
//
// Between its first and its last picture:
//   NovaVista_Open(unseen)        in a Pre-Draw event, before every picture: it gets the size of the window. Only while nobody sees it may
//                                 it change to what suits the computer. Gives whether it is there: the program needs a while to make it,
//                                 and does that between the pictures
//   NovaVista_Begin, _Hero        around the hero's picture, then where his feet are and how far beside and above them his lamp is
//   NovaVista_Draw(view)          a struct: x, y, z the point in the middle, tilt and away of the camera, width and height that are
//                                 seen, storm, open (the clouds before the moon), flash, lamps, first and last (the sharp rows), blur, time
//   NovaVista_Show(x, y, w, h)    in a Draw event
function NovaVista_Open(unseen){ return true; }
function NovaVista_Close(){}
function NovaVista_Begin(){}
function NovaVista_Hero(X, Y, aside, high){}
function NovaVista_Draw(view){}
function NovaVista_Show(X, Y, W, H){}

// The hero from behind, with his lamp in the right hand. x and y are where his feet are, `walk` counts his steps, -1 when he stands
global.NovaVista_Walk = [[96, 16, 2], [0, 32, 1], [112, 288, 0], [48, 304, 2], [112, 304, 2], [64, 304, 1], [80, 304, 0], [96, 304, 2]];

function NovaVista_DrawHero(x, y, walk = -1) {
    var sheet = global.LinkCharacterSpr[0];
    var left = floor(x) - 8, top = floor(y) - 23;
    var body = [16, 32], down = 0, swing = 0;
    if (walk >= 0) {
        var step = global.NovaVista_Walk[floor(walk) mod 8];
        body = [step[0], step[1]];
        down = step[2] - 2;
        swing = step[2] == 0 ? -1 : 0;
    }
    NovaVista_Begin();
    draw_sprite_part(sheet, 0, body[0], body[1], 16, 16, left, top + 8);
    draw_sprite_part(sheet, 0, 32, 0, 16, 16, left, top + down);
    draw_sprite(sNovaLantern, 0, left + 13, top + 11 + swing);
    NovaVista_Hero(floor(x), floor(y), 10, 9 - swing);
}

// What the camera sees on its way from one view to another
function NovaVista_Between(from, to, part) {
    var view = {}, names = variable_struct_get_names(from);
    for (var i = 0; i < array_length(names); i++) variable_struct_set(view, names[i], lerp(variable_struct_get(from, names[i]), variable_struct_get(to, names[i]), part));
    return view;
}
