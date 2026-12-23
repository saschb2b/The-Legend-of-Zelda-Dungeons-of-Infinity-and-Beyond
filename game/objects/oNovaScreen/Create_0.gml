// Start screens widen with the display, from 4:3 up to the 16:9 scene of the title, and are drawn at four times their size.
// This lies behind everything else and holds the finished picture.
depth = 1000000;
var aspect = clamp(window_get_width() / max(1, window_get_height()), 4 / 3, 16 / 9);
var title = room == Room_Title;
var view_w = title ? clamp(round(225 * aspect), 300, 400) : round(300 * aspect);
var view_h = title ? 225 : 300;
global.NovaMenuInset = title ? 0 : (view_w - 400) / 2;
camera_set_view_size(view_camera[0], view_w, view_h);
camera_set_view_pos(view_camera[0], 200 - view_w / 2, title ? 0 : -38);
NovaWidth = view_w * 4;
NovaHeight = view_h * 4;
view_set_wport(0, NovaWidth);
view_set_hport(0, NovaHeight);
surface_resize(application_surface, NovaWidth, NovaHeight);
application_surface_draw_enable(false);
display_set_gui_maximise(window_get_width() / NovaWidth, window_get_height() / NovaHeight);
