draw_self();
if (NovaHD_On()) exit;
if (instance_exists(oNovaIce)) {
    with (oNovaIce) NovaIce_DrawPlay(x, y - 10, 1);
} else {
    draw_set_color(#251D35);
    draw_circle(x, y - 10, 2.7, false);
    draw_set_color(#FAD476);
    draw_circle(x, y - 10, 1, false);
    draw_set_color(c_white);
}
