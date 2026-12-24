// A wall is seen further out than its picture
var left = x - sprite_xoffset, top = y - sprite_yoffset, more = Floor.IsFlat ? 0 : 60;
if (left > Floor.NearRight + more || left + sprite_width < Floor.NearLeft - more || top > Floor.NearEnd + more || top + sprite_height < Floor.NearTop - more) exit;
// Gas does not go out at once: every picture is still seen while the next one begins to glow
var pictures = sprite_get_number(sprite_index);
var step = Timer / Pace;
draw_sprite(sprite_index, floor(step) mod pictures, x, y);
if (pictures > 1) draw_sprite_ext(sprite_index, floor(step + 1) mod pictures, x, y, 1, 1, 0, c_white, frac(step));
