// The glass of a touch screen for the page of the controls. Whoever plays on it has no controller that could be drawn (NovaPad.gml), but the screen
// itself: each button lies where it lies under the player's thumbs, and the one of the chosen action shines in gold.

// In the middle of this part of the page, as large as it can be there
function NovaPadGlass_Draw(state, chosen, x, y, width, height) {
    var game = NovaTouch_Part(), game_bottom = game[1] + game[3];
    var left = game[0], top = game[1], right = left + game[2], bottom = game_bottom;
    var places = [];
    for (var button = NovaTouch.A; button <= NovaTouch.Pad; button++) {
        var place = NovaTouch_Place(button);
        left = min(left, place[0]);
        top = min(top, place[1]);
        right = max(right, place[0] + place[2]);
        bottom = max(bottom, place[1] + place[3]);
        array_push(places, place);
    }
    var edge = 0.02 * (right - left + bottom - top);
    var size = min(width / (right - left + 2 * edge), height / (bottom - top + 2 * edge));
    var middle_x = (left + right) / 2, middle_y = (top + bottom) / 2;
    var body_w = (right - left + 2 * edge) * size, body_h = (bottom - top + 2 * edge) * size;
    NovaPen_Stroke(NovaPen_Block(0, 0, body_w, body_h, 7), x, y, 1, 1, 1, NovaPadInk, 0.85);
    var here = chosen == undefined ? -1 : NovaTouch_Of(chosen);
    for (var button = NovaTouch.A; button <= NovaTouch.Pad; button++) {
        var place = places[button];
        NovaPadGlass_DrawButton(button, x + (place[0] + place[2] / 2 - middle_x) * size, y + (place[1] + place[3] / 2 - middle_y) * size, place[2] * size, place[3] * size, button == here);
    }

    // What it does, where the picture of the game is free: between them if they lie over it, or all of it above them
    var status = places[NovaTouch.Status], start = places[NovaTouch.Start], pad = places[NovaTouch.Pad];
    var is_over = pad[1] < game_bottom, middle = game[0] + game[2] / 2;
    var from_y = is_over ? status[1] + status[3] : game[1], to_y = is_over ? start[1] : game_bottom;
    var room = is_over ? 2 * min(middle - pad[0] - pad[2], places[NovaTouch.X][0] - middle) : game[2];
    NovaPad_DrawScreen(state, chosen, x + (middle - middle_x) * size, y + ((from_y + to_y) / 2 - middle_y) * size, room * size - 8, (to_y - from_y) * size - 8);
}

// The D-pad, or the ring and the knob of the stick. `size` is how far it goes from its middle
function NovaPadGlass_DrawWay(x, y, size, stick, colour, line, alpha) {
    static cross = NovaPen_Cross(0, 0, 1);
    static circle = NovaPen_Circle(0, 0, 1);
    if (!stick) {
        NovaPen_Stroke(cross, x, y, size, 1, line, colour, alpha);
        return;
    }
    NovaPen_Stroke(circle, x, y, 0.9 * size, 1, line, colour, 0.7 * alpha);
    NovaPen_Stroke(circle, x, y, 0.4 * size, 1, line, colour, alpha);
}

// What Options > Controls says about them, in units of the page around (x, y): so large and so clear they are over the hero
function NovaPadGlass_DrawWish(row, x, y) {
    var wish = global.NovaTouchWish, size = 0.8 + 0.05 * wish.size, alpha = wish.clear < 5 ? lerp(0.12, 0.6, wish.clear / 5) : lerp(0.6, 1, wish.clear / 5 - 1);
    if (row == "touch_way") {
        NovaPadGlass_DrawWay(x, y, 27, wish.way == 1, NovaGold, 1.6, 1);
        return;
    }
    // As they lie on the glass, where X is at the left
    static buttons = [[gp_face2, 1, 0], [gp_face1, 0, 1], [gp_face3, -1, 0], [gp_face4, 0, -1]];
    for (var i = 0; i < 4; i++) {
        var button = buttons[i];
        NovaUI_ButtonPicture(NovaGlyph({__type: "gamepad button", __value: button[0]}), x + 17 * size * button[1], y + 17 * size * button[2], 21 * size, NovaCream, alpha);
    }
}

// (x, y) is its middle
function NovaPadGlass_DrawButton(button, x, y, width, height, chosen) {
    static letters = [gp_face2, gp_face1, gp_face3, gp_face4];
    var colour = chosen ? NovaGold : NovaPadInk, line = chosen ? 1.8 : 1;
    if (button <= NovaTouch.Y) {
        var place = NovaPad_Place(letters[button]);
        if (chosen) NovaUI_ButtonPicture(NovaGlyph({__type: "gamepad button", __value: letters[button]}), x, y, 1.2 * width, NovaGold, 1);
        else NovaUI_ButtonPicture(NovaGlyph_Line(place), x, y, 1.1 * width, c_white, 0.9);
    } else if (button == NovaTouch.Pad) NovaPadGlass_DrawWay(x, y, 0.42 * width, global.NovaTouchWish.way == 1, colour, line, 0.85);
    else NovaPen_Stroke(NovaPen_Block(0, 0, width, height, 0.35 * height), x, y, 1, 1, line, colour, chosen ? 1 : 0.7);
}
