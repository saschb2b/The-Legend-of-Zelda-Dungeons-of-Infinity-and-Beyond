if(NovaHD_On()) exit; //NovaAlert_Draw

if(oLink.State == LinkState.TreasureOpening) exit;

NovaHD_Shift(oLink.x, oLink.y);

draw_set_font(global.Font_Small);
var _Lines = NovaAlert_FlatLines(beyond_capitals(MaxedOut ? Say("play.alert.maxed_out") : Say("play.alert.full")));
var _Question = beyond_capitals(CanConsume ? Say("play.alert.consume") : Say("play.alert.pick_up"));
var _W = max(W, string_width(_Lines[0]) + 4, string_width(_Lines[1]) + 4, CanConsume || CanPickup ? string_width(_Question) + 6 : 0);
draw_sprite_stretched(sWindow_InventoryFull, 0, X - (_W - W) div 2, Y, _W, H);
draw_set_halign(fa_center);
draw_set_color(#FFFFFF);

draw_text(oLink.x, Y + 4, _Lines[0]);
draw_text(oLink.x, Y + 11, _Lines[1]);
if(CanConsume || CanPickup) draw_text(oLink.x + 1, Y + 20, _Question);

draw_set_halign(fa_left);

NovaHD_Unshift();
