// Fill the empty tiles around a room. The original called itself for every tile
// and went past gmRunner's 512-call limit on the first castle floor. Keep the
// pending tiles in an array so the size of a room never matters.
function Dungeon_Draw_Ceiling(tile, start_x, start_y, left, top, right, bottom) {
    var steps = [[1, 0], [-1, 0], [0, 1], [0, -1]];
    var pending = [[start_x, start_y]];
    while (array_length(pending) > 0) {
        var cell = array_pop(pending);
        var px = cell[0] * 8;
        var py = cell[1] * 8;
        tilemap_set_at_pixel(global.TMID_Tiles_Ceiling, tile, px, py);
        tilemap_set_at_pixel(global.TMID_Walls_Lower, 0, px, py);
        tilemap_set_at_pixel(global.TMID_Walls_Upper, 0, px, py);
        for (var i = 0; i < 4; i++) {
            var tx = cell[0] + steps[i][0];
            var ty = cell[1] + steps[i][1];
            // The original never steps back onto the first row or column.
            if (tx >= right || ty >= bottom || (steps[i][0] < 0 && tx <= left) || (steps[i][1] < 0 && ty <= top)) continue;
            if (tilemap_get_at_pixel(global.TMID_Walls_Upper, tx * 8, ty * 8) != 0) continue;
            if (tilemap_get_at_pixel(global.TMID_Tiles_Ceiling, tx * 8, ty * 8) != 0) continue;
            array_push(pending, [tx, ty]);
        }
    }
}
