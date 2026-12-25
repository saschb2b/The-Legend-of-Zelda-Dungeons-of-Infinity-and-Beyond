// The shapes of controllers for NovaPad.gml, as we draw them ourselves: true in their outlines and in the places of all buttons, without the signs of
// their makers. All places count from the middle of a controller, which is 150 to 160 units wide.

enum NovaPadCross { One, Arrows, Buttons } // in one piece, four arrows or four buttons

// `body`   corners of the right half, from the middle of the upper edge to that of the lower one (NovaPen_Round). The left half is its mirror image
// `apart`  whether both halves are pieces of their own, with corners all around
// `screen` the size of its own screen
// `upper`  the upper shoulder: from where to where it lies on the edge, and how high it is. `lower` is the one behind it
// `cross`  a NovaPadCross, its middle and its size
// `faces`  the middle of the four buttons at the right, and how far each is from there
// `stick_l` and `stick_r`  the middle and two radii, a trackpad has only the outer one
// `middle` START as x, y, width, height, radius and turn. SELECT is its mirror image
// `plates` more of that kind that are only to be seen, `lines` open ones on both sides
global.NovaPadShapes = NovaPad_MakeShapes();
global.NovaPadLooks = array_create(2 * array_length(global.NovaPadShapes), undefined);

function NovaPad_MakeShapes() {
    var shapes = [];
    shapes[NovaPadKind.Nintendo] = {body: [28, -51, 55, -47, 64, -36, 70, -4, 77, 30, 74, 55, 57, 57, 46, 37, 37, 21], apart: false, screen: undefined,
        upper: [25, 58, 5], lower: [32, 57, 14], cross: [NovaPadCross.One, -21, 1, 10], faces: [40, -19, 9.6], stick_l: [-40, -19, 11, 7.5], stick_r: [21, 1, 11, 7.5],
        middle: [14, -33, 6, 6, 3, 0], plates: [[11, -20, 6, 6, 3, 0], [-11, -20, 5.5, 5.5, 1, 0]], lines: [[70, -14, 58, -2, 46, 12, 37, 21]]};
    shapes[NovaPadKind.Xbox] = {body: [22, -50, 48, -49, 60, -38, 68, -8, 77, 28, 75, 53, 57, 56, 45, 38, 34, 22], apart: false, screen: undefined,
        upper: [21, 56, 5], lower: [29, 55, 14], cross: [NovaPadCross.One, -20, 1, 9], faces: [40, -22, 10], stick_l: [-40, -22, 11, 7.5], stick_r: [20, 1, 11, 7.5],
        middle: [11, -22, 6, 6, 3, 0], plates: [[-20, 1, 25, 25, 12.5, 0], [0, -37, 10, 10, 5, 0]], lines: [[24, -48, 18, -36, 8, -28, 0, -28]]};
    shapes[NovaPadKind.Xbox360] = {body: [20, -45, 38, -56, 59, -50, 68, -22, 77, 20, 76, 53, 61, 60, 46, 46, 31, 29, 14, 27], apart: false, screen: undefined,
        upper: [27, 58, 5], lower: [33, 57, 14], cross: [NovaPadCross.One, -18, 9, 8.5], faces: [42, -16, 11], stick_l: [-42, -18, 11, 7.5], stick_r: [18, 9, 11, 7.5],
        middle: [17, -18, 7, 5, 2.5, 0], plates: [[-18, 9, 24, 24, 12, 0], [0, -18, 15, 15, 7.5, 0]], lines: []};
    shapes[NovaPadKind.PlayStation3] = {body: [18, -35, 28, -36, 36, -49, 56, -49, 63, -32, 70, -8, 77, 28, 70, 50, 53, 48, 44, 30, 35, 20, 28, 27, 14, 27, 9, 16],
        apart: false, screen: undefined, upper: [36, 57, 4], lower: [38, 56, 12], cross: [NovaPadCross.Arrows, -45, -11, 11.5], faces: [45, -11, 11.5],
        stick_l: [-22, 10, 11.5, 8], stick_r: [22, 10, 11.5, 8], middle: [12, -17, 7, 4.5, 1, 0], plates: [[0, -4, 7, 7, 3.5, 0]], lines: []};
    shapes[NovaPadKind.PlayStation4] = {body: [34, -43, 40, -47, 55, -46, 62, -34, 70, -4, 77, 27, 71, 47, 54, 46, 45, 25, 38, 13, 30, 17, 18, 17, 12, 12],
        apart: false, screen: undefined, upper: [37, 57, 4], lower: [40, 56, 12], cross: [NovaPadCross.Arrows, -47, -16, 11.5], faces: [47, -16, 11],
        stick_l: [-24, 1, 11.5, 8], stick_r: [24, 1, 11.5, 8], middle: [31, -34, 3.5, 7, 1.7, 0], plates: [[0, -28, 46, 27, 3, 0], [0, 2, 7, 7, 3.5, 0]], lines: []};
    shapes[NovaPadKind.PlayStation5] = {body: [30, -52, 57, -51, 67, -36, 74, -4, 78, 28, 70, 52, 55, 52, 46, 28, 37, 12, 24, 13], apart: false, screen: undefined,
        upper: [36, 58, 4.5], lower: [40, 57, 13], cross: [NovaPadCross.Arrows, -48, -21, 11.5], faces: [49, -21, 10.5], stick_l: [-24, -2, 11, 7.5], stick_r: [24, -2, 11, 7.5],
        middle: [34, -39, 3.2, 7, 1.6, 12], plates: [[0, 3, 6, 5, 2, 0]], lines: [[29, -51, 28, -30, 22, -19, 0, -19], [31, -50, 27.5, -24, 40, -5, 51, 20, 60, 50]]};
    shapes[NovaPadKind.Steam2015] = {body: [26, -51, 54, -56, 64, -42, 71, -8, 78, 28, 69, 54, 50, 55, 40, 34, 28, 19], apart: false, screen: undefined,
        upper: [28, 59, 5], lower: [34, 58, 14], cross: [NovaPadCross.One, -41, -21, 7.5], faces: [18, 3, 10], stick_l: [-18, 3, 9.5, 6.5], stick_r: [41, -21, 15.5, 0],
        middle: [13, -29, 7, 4.5, 2.2, 0], plates: [[-41, -21, 31, 31, 15.5, 0], [0, -29, 9, 9, 4.5, 0]], lines: []};
    shapes[NovaPadKind.Steam2026] = {body: [26, -50, 54, -49, 64, -34, 72, 0, 77, 32, 68, 55, 51, 55, 45, 38, 30, 34], apart: false, screen: undefined,
        upper: [29, 58, 4.5], lower: [35, 57, 13], cross: [NovaPadCross.One, -47, -27, 9.5], faces: [47, -27, 9], stick_l: [-22, -17, 11, 7.5], stick_r: [22, -17, 11, 7.5],
        middle: [27, -38, 5, 5, 2.5, 0], plates: [[0, -28, 9, 9, 4.5, 0], [29, 11, 28, 28, 5, -10], [-29, 11, 28, 28, 5, 10], [0, 12, 11, 4, 2, 0]], lines: []};
    shapes[NovaPadKind.SteamDeck] = {body: [44, -33, 77, -34, 82, -14, 80, 12, 74, 33, 52, 31], apart: false, screen: [82, 52],
        upper: [54, 78, 4], lower: [60, 78, 10], cross: [NovaPadCross.One, -69, -19, 8], faces: [68.5, -19, 6.8], stick_l: [-49.3, -17, 7.2, 4.9], stick_r: [49.3, -17, 7.2, 4.9],
        middle: [45.5, -27.5, 2.6, 4.6, 1.3, 0], plates: [[61, 7, 19, 19, 2.5, 0], [-61, 7, 19, 19, 2.5, 0]], lines: []};
    shapes[NovaPadKind.Handheld] = {body: [62, -38, 81, -38, 81, -18, 81, 18, 81, 38, 62, 38], apart: false, screen: [82, 60],
        upper: [52, 79, 4.5], lower: [60, 79, 11], cross: [NovaPadCross.One, -61, -16, 10], faces: [61, -16, 9.2], stick_l: [-61, 17, 9.5, 6.5], stick_r: [61, 17, 9.5, 6.5],
        middle: [47, -29, 5, 3, 1.5, 0], plates: [], lines: []};
    shapes[NovaPadKind.JoyCons] = {body: [15, -54, 15, -54, 34, -54, 55, -54, 55, -30, 55, 30, 55, 54, 34, 54, 15, 54, 15, 54], apart: true, screen: undefined,
        upper: [18, 51, 4.5], lower: [26, 51, 13], cross: [NovaPadCross.Buttons, -35, 13, 9.4], faces: [35, -15, 9.4], stick_l: [-35, -17, 10, 7], stick_r: [35, 15, 10, 7],
        middle: [23, -41, 5, 5, 2.5, 0], plates: [[23, 40, 6, 6, 3, 0], [-23, 40, 5.5, 5.5, 1, 0]], lines: []};
    shapes[NovaPadKind.Switch] = {body: [62, -34.5, 81, -34.5, 81, -14, 81, 14, 81, 34.5, 62, 34.5], apart: false, screen: [98, 58],
        upper: [57, 79, 3], lower: [62, 79, 9], cross: [NovaPadCross.Buttons, -68.5, 4, 7], faces: [68.5, -15, 7], stick_l: [-68.5, -15, 8, 5.6], stick_r: [68.5, 8, 8, 5.6],
        middle: [60.5, -27, 3.6, 3.6, 1.8, 0], plates: [[60.5, 24, 4, 4, 2, 0], [-60.5, 24, 4, 4, 0.8, 0]], lines: [[56.5, -34.5, 56.5, 34.5]]};
    return shapes;
}

// The drawing of the controller in the player's hands: its shape, `lines` that are always the same as {path, side, alpha}, a `button` for each that has a
// line of its own as {value, path, side, alpha}, and the signs of the shoulders beside it as {value, x, y, lead}. A small one without sticks has a
// drawing of its own
function NovaPad_Look() {
    var kind = NovaPad_Kind();
    var small = !NovaPad_Has(gp_stickl) && !NovaPad_Has(gp_axislh);
    var number = 2 * kind + small;
    if (global.NovaPadLooks[number] == undefined) global.NovaPadLooks[number] = NovaPad_MakeLook(global.NovaPadShapes[kind], small);
    return global.NovaPadLooks[number];
}

// Without sticks the cross has the better place, where one of them would be above it
function NovaPad_MakeLook(shape, small) {
    var cross = shape.cross, stick = shape.stick_l;
    if (small && stick[1] < cross[2]) cross = [cross[0], stick[0], stick[1], cross[3]];
    var look = {shape: shape, cross: cross, lines: [], buttons: [], signs: []};
    var corners = array_concat(shape.body);
    if (!shape.apart) {
        for (var i = array_length(shape.body) - 2; i >= 0; i -= 2) array_push(corners, -shape.body[i], shape.body[i + 1]);
    }
    var body = NovaPen_Round(corners, true);
    NovaPad_AddLine(look, body, 0.85, shape.apart);
    for (var i = 0; i < array_length(shape.lines); i++) NovaPad_AddLine(look, NovaPen_Round(shape.lines[i], false), 0.45, true);
    if (shape.screen != undefined) NovaPad_AddLine(look, NovaPen_Block(0, 0, shape.screen[0], shape.screen[1], 2), 0.5);
    for (var i = 0; i < array_length(shape.plates); i++) {
        var plate = shape.plates[i];
        NovaPad_AddLine(look, NovaPen_Block(plate[0], plate[1], plate[2], plate[3], plate[4], plate[5]), 0.5);
    }
    NovaPad_AddCross(look, cross);

    var middle = shape.middle, upper = shape.upper, lower = shape.lower;
    NovaPad_AddPair(look, gp_select, gp_start, NovaPen_Block(middle[0], middle[1], middle[2], middle[3], middle[4], middle[5]), 0.85);
    NovaPad_AddPair(look, gp_shoulderlb, gp_shoulderrb, NovaPad_Lid(body, lower[0], lower[1], 3.4 + upper[2], 1.6 + lower[2]), 0.6);
    NovaPad_AddPair(look, gp_shoulderl, gp_shoulderr, NovaPad_Lid(body, upper[0], upper[1], 1.6, 1.6 + upper[2]), 0.85);
    NovaPad_AddSigns(look, body, upper, lower);
    return look;
}

function NovaPad_AddLine(look, path, alpha, both = false) {
    array_push(look.lines, {path: path, side: 1, alpha: alpha});
    if (both) array_push(look.lines, {path: path, side: -1, alpha: alpha});
}

function NovaPad_AddPair(look, left, right, path, alpha) { array_push(look.buttons, {value: left, path: path, side: -1, alpha: alpha}, {value: right, path: path, side: 1, alpha: alpha}); }

function NovaPad_AddCross(look, cross) {
    static ways = [[0, -1], [1, 0], [0, 1], [-1, 0]];
    var middle_x = cross[1], middle_y = cross[2], size = cross[3];
    if (cross[0] == NovaPadCross.One) {
        var half = 0.34 * size, corners = [];
        for (var i = 0; i < 4; i++) { // the three corners of an arm and the one behind it, each twice
            var out_x = ways[i][0], out_y = ways[i][1], on_x = -out_y, on_y = out_x;
            var arm = [out_x * size - on_x * half, out_y * size - on_y * half, out_x * size + on_x * half, out_y * size + on_y * half, (out_x + on_x) * half, (out_y + on_y) * half];
            for (var k = 0; k < 6; k += 2) array_push(corners, middle_x + arm[k], middle_y + arm[k + 1], middle_x + arm[k], middle_y + arm[k + 1]);
        }
        NovaPad_AddLine(look, NovaPen_Round(corners, true), 0.85);
        return;
    }
    for (var i = 0; i < 4; i++) {
        var out_x = ways[i][0], out_y = ways[i][1], on_x = -out_y, on_y = out_x;
        if (cross[0] == NovaPadCross.Buttons) {
            NovaPad_AddLine(look, NovaPen_Circle(middle_x + out_x * size, middle_y + out_y * size, 0.45 * size), 0.75);
            continue;
        }
        var places = [1, -0.31, 1, 0.31, 0.5, 0.31, 0.2, 0, 0.5, -0.31], corners = []; // outwards and aside
        for (var k = 0; k < 10; k += 2) {
            var px = middle_x + (out_x * places[k] + on_x * places[k + 1]) * size, py = middle_y + (out_y * places[k] + on_y * places[k + 1]) * size;
            array_push(corners, px, py, px, py);
        }
        NovaPad_AddLine(look, NovaPen_Round(corners, true), 0.75);
    }
}

// The height of the upper edge of a body at this place
function NovaPad_EdgeAt(body, x) {
    var edge = 0;
    for (var i = 0; i < array_length(body) - 2; i += 2) {
        var from_x = body[i], to_x = body[i + 2];
        if (from_x == to_x || x < min(from_x, to_x) || x > max(from_x, to_x)) continue;
        edge = min(edge, lerp(body[i + 1], body[i + 3], (x - from_x) / (to_x - from_x)));
    }
    return edge;
}

// A shoulder: it follows the upper edge from one place to another, `low` to `high` above it, and is lower at its ends
function NovaPad_Lid(body, from, to, low, high) {
    var corners = [];
    for (var i = 0; i < 18; i++) {
        var part = i < 9 ? i / 8 : (17 - i) / 8;
        var px = lerp(from, to, part);
        var lift = i < 9 ? 1 - max(0, abs(2 * part - 1) - 0.72) * 1.96 : 0;
        array_push(corners, px, NovaPad_EdgeAt(body, px) - lerp(low, high, lift));
    }
    return NovaPen_Round(corners, true, 3);
}

// The signs of the shoulders. They stand beside a controller, each with a line to its button, and above a device that is as wide as the page
function NovaPad_AddSigns(look, body, upper, lower) {
    if (look.shape.screen != undefined) {
        var near = upper[0] + 3, far = lower[1] - 1;
        NovaPad_AddSign(look, gp_shoulderl, gp_shoulderr, near, -61, [near, -53, near, NovaPad_EdgeAt(body, near) - upper[2] - 1.6]);
        NovaPad_AddSign(look, gp_shoulderlb, gp_shoulderrb, far, -61, [far, -53, far, NovaPad_EdgeAt(body, far) - lower[2] - 1.6]);
        return;
    }
    var end_x = upper[1] + 1, end_y = NovaPad_EdgeAt(body, upper[1]) - 0.6 * upper[2] - 1.6;
    NovaPad_AddSign(look, gp_shoulderl, gp_shoulderr, 82, end_y, [72, end_y, end_x, end_y]);
    end_x = lower[1] + 1;
    var tip_y = NovaPad_EdgeAt(body, lower[1]) - 0.7 * lower[2] - 1.6;
    NovaPad_AddSign(look, gp_shoulderlb, gp_shoulderrb, 82, end_y - 18, [72, end_y - 18, end_x + 5, end_y - 18, end_x, tip_y]);
}

function NovaPad_AddSign(look, left, right, x, y, lead) { array_push(look.signs, {value: left, x: -x, y: y, lead: lead, side: -1}, {value: right, x: x, y: y, lead: lead, side: 1}); }
