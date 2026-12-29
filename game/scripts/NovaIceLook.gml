function NovaIce_DrawLarge() {
    draw_set_color(#50B5CF);
    draw_rectangle(38, 65, 218, 159, false);
    draw_set_color(#241835);
    draw_circle(128 + DiscX * 3, 112 + DiscY * 3, 8, false);
    for (var i = 0; i < array_length(Blocks); i++) {
        var block = Blocks[i];
        draw_set_color(block.Side < 0 ? #119242 : #D43838);
        draw_circle(128 + block.X * 3, 112 + block.Y * 3, 9, false);
    }
    draw_set_color(c_white);
}
