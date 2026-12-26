// Drawings with a pen. A path is an array of x, y, x, y and so on. It is made once and then drawn in every step, moved, stretched or mirrored.

// A line around these corners, rounded: it touches the middle of every side. A corner that is there twice in a row stays sharp. An open one begins at
// its first corner and ends at its last
function NovaPen_Round(corners, closed, steps = 6) {
    var path = [];
    var count = array_length(corners) div 2;
    for (var i = 0; i < count; i++) {
        var before = 2 * ((i + count - 1) mod count), here = 2 * i, after = 2 * ((i + 1) mod count);
        var corner_x = corners[here], corner_y = corners[here + 1];
        var sharp = corners[after] == corner_x && corners[after + 1] == corner_y;
        if (sharp || (!closed && (i == 0 || i == count - 1))) {
            array_push(path, corner_x, corner_y);
            if (sharp) i++;
            continue;
        }
        var from_x = (corners[before] + corner_x) / 2, from_y = (corners[before + 1] + corner_y) / 2;
        var to_x = (corners[after] + corner_x) / 2, to_y = (corners[after + 1] + corner_y) / 2;
        for (var s = 0; s <= steps; s++) {
            var t = s / steps;
            array_push(path, lerp(lerp(from_x, corner_x, t), lerp(corner_x, to_x, t), t), lerp(lerp(from_y, corner_y, t), lerp(corner_y, to_y, t), t));
        }
    }
    if (closed) array_push(path, path[0], path[1]);
    return path;
}

// Around a box with its middle there, which has round corners and is turned by so many degrees. A radius of half its size makes a circle
function NovaPen_Block(x, y, width, height, radius, turn = 0) {
    static sides = [[1, -1], [1, 1], [-1, 1], [-1, -1]];
    var path = [];
    var steps = radius < 5 ? 4 : 7;
    for (var i = 0; i < 4; i++) {
        for (var s = 0; s <= steps; s++) {
            var angle = 90 * (i - 1 + s / steps);
            var across = sides[i][0] * (width / 2 - radius) + radius * dcos(angle), down = sides[i][1] * (height / 2 - radius) + radius * dsin(angle);
            array_push(path, x + across * dcos(turn) - down * dsin(turn), y + across * dsin(turn) + down * dcos(turn));
        }
    }
    array_push(path, path[0], path[1]);
    return path;
}

function NovaPen_Circle(x, y, radius) { return NovaPen_Block(x, y, 2 * radius, 2 * radius, radius); }

// A cross with sharp corners. `size` is how far its arms go out
function NovaPen_Cross(x, y, size) {
    static ways = [[0, -1], [1, 0], [0, 1], [-1, 0]];
    var half = 0.34 * size, corners = [];
    for (var i = 0; i < 4; i++) { // the three corners of an arm and the one behind it, each twice
        var out_x = ways[i][0], out_y = ways[i][1], on_x = -out_y, on_y = out_x;
        var arm = [out_x * size - on_x * half, out_y * size - on_y * half, out_x * size + on_x * half, out_y * size + on_y * half, (out_x + on_x) * half, (out_y + on_y) * half];
        for (var k = 0; k < 6; k += 2) array_push(corners, x + arm[k], y + arm[k + 1], x + arm[k], y + arm[k + 1]);
    }
    return NovaPen_Round(corners, true);
}

// A `side` of -1 draws its mirror image. The line is `width` units wide at every size
function NovaPen_Stroke(path, x, y, size, side, width, colour, alpha) {
    draw_set_color(colour);
    draw_set_alpha(alpha * global.NovaUI.alpha);
    NovaPen_Draw(path, x, y, size * side, size, width);
    draw_set_alpha(1);
    draw_set_color(c_white);
}

// A full disc
function NovaPen_Dot(x, y, radius, colour, alpha = 1) { NovaPen_Stroke(NovaPen_Circle(0, 0, radius / 2), x, y, 1, 1, radius, colour, alpha); }
