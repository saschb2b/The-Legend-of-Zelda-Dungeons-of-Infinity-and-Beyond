if(global.NovaFlashes == 10 || NovaHD_On()) draw_self();
else draw_sprite_ext(sprite_index, image_index, x, y, image_xscale, image_yscale, image_angle, merge_color(#A88E7A, c_white, global.NovaFlashes / 10), image_alpha);
