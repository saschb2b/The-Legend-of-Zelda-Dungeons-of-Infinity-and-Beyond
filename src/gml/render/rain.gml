// Each rain type uses one layer and the same lighting within a floor.
// Keep the original particle steps and draw only sprites in this camera.
var rain_type = object_index;
if (id != instance_find(rain_type, 0)) exit;
var camera = view_camera[view_current];
var left = camera_get_view_x(camera) - sprite_width;
var top = camera_get_view_y(camera) - sprite_height;
var right = left + camera_get_view_width(camera) + 2 * sprite_width;
var bottom = top + camera_get_view_height(camera) + 2 * sprite_height;
for (var dim = 0; dim < 2; dim++) {
    var started = false;
    with (rain_type) {
        if (!visible || (FloorLevel == 1) != dim) continue;
        if (x < left || x > right || y < top || y > bottom) continue;
        if (!started) {
            PixelRender_Dim(true, true, false, noone, 0, false, []);
            started = true;
        }
        draw_self();
    }
    if (started) shader_reset();
}
