//Dims the room. The menu itself lies over the finished picture, see NovaPause_DrawOver.
draw_set_alpha(Alpha / 2.2);
draw_set_color(#000000);
draw_rectangle(oCamera.X, oCamera.Y, oCamera.X + CAM_W - 1, oCamera.Y + CAM_H - 1, false);
draw_set_alpha(1);
draw_set_color(#FFFFFF);
