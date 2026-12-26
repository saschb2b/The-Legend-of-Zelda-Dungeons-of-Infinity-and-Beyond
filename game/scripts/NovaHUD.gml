// The strip over the picture: magic, the item in hand, counters and hearts. The side panels (oHUD's own drawing) hold the rest.

// After the menu the picture opens around the hero alone. What he has comes when the menu's page is gone and the forest is there. The game
// counts from -3 while its black goes, which takes 14 steps of 0.05, and the name of the place follows from -0.9 on.
function NovaHUD_Opens() {
    if (oIntro.DarkScreenAlpha > 0) return 0;
    return ShowLevelName && ShowLevelName_FadeDir == 1 ? NovaUI_Ease((ShowLevelName_Alpha + 2.3) / 1.2) : 1;
}

// Draws the strip into the current surface, one pixel of it is one pixel of the HUD.
function NovaHUD_Draw(layout) { with (oHUD) {

    draw_set_color(c_white);
    draw_set_alpha(MainAlpha);
    draw_set_halign(fa_left);
    draw_set_valign(fa_top);

    var meter_x = 16;
    var item_x = meter_x + 17;
    var item_y = 20;
    var heart_x = layout.width - 95;

    // The item in hand
    draw_set_color(c_black);
    draw_rectangle(item_x + 1, item_y + 1, item_x + 20, item_y + 20, false);
    draw_set_color(c_white);
    draw_sprite_part(sHUD_Items, 0, 0, 0, 22, 24, item_x, item_y);
    if (Inventory_ItemIsEquiped) {
        var item = Inventory_EquipedItem;
        var object = ObjIndexFromItemClass(item.ItemClass);
        if (object != -1) {
            var picture = object_get_sprite(object);
            var offset = Inventory_GetPosOffset(picture, item.ItemIndex);
            draw_sprite(picture, item.ItemIndex, item_x + offset[0] + 3, item_y + offset[1] + 2);
            var bomb_bag = item.ItemClass == ItemClass.Bombs && global.Inventory.ItemData[ItemClass.BombBag].Owns[0];
            if (item.Amount > 1 || bomb_bag || global.ItemData[item.ItemClass].Type == ItemType.Inv_Chrg) {
                draw_set_font(global.Font_ItemValues);
                draw_set_halign(fa_right);
                draw_text(item_x + 19, item_y + 12, string(item.Amount));
                draw_set_halign(fa_left);
            }
        }
    }

    // Rupees, bombs, arrows, keys
    draw_set_font(global.FontNumbers);
    draw_sprite(sHUD_Icon_Rupees, 0, 72, 14);
    draw_sprite(sHUD_Icon_Bombs, 0, 100, 14);
    draw_sprite(sHUD_Icon_Arrows, 0, 121, 14);
    draw_sprite(sHUD_Icon_Keys, 0, 144, 14);
    var values = [RupeesStr, ScoreText(global.Inventory.ItemData[ItemClass.Bombs].Amount[0], 2),
        ScoreText(global.Inventory.ItemData[ItemClass.Arrows].Amount[0], 2), ScoreText(global.Inventory.ItemData[ItemClass.Key].Amount, 2)];
    var centers = [76, 104, 128, 148];
    var colors = [c_white, BombsColor, ArrowsColor, c_white];
    for (var counter = 0; counter < 4; counter++) {
        draw_set_color(colors[counter]);
        if (counter == 3 && global.Inventory.ItemData[ItemClass.MasterKey].Owns[0]) {
            draw_sprite(sHUD_Infinite, 0, 148 - sprite_get_width(sHUD_Infinite) / 2, 25);
            continue;
        }
        var digits = string_length(values[counter]);
        var number_x = centers[counter] - digits * 4 + 1;
        for (var digit = 0; digit < digits; digit++) draw_text(number_x + digit * 8, 24, string_char_at(values[counter], digit + 1));
    }

    // Magic. The original meter has stepped caps and an inset 8x32 fill
    draw_set_color(c_black);
    draw_rectangle(meter_x + 4, 17, meter_x + 11, 59, false);
    draw_rectangle(meter_x + 2, 18, meter_x + 13, 58, false);
    draw_rectangle(meter_x + 1, 20, meter_x + 14, 57, false);
    draw_rectangle(meter_x, 21, meter_x + 15, 54, false);
    draw_set_color(make_color_rgb(248, 248, 248));
    draw_rectangle(meter_x + 4, 18, meter_x + 11, 58, false);
    draw_rectangle(meter_x + 2, 19, meter_x + 13, 57, false);
    draw_rectangle(meter_x + 1, 21, meter_x + 14, 54, false);
    draw_set_color(NovaStatus_MagicBlink(oRender.Status) > 0.5 ? make_color_rgb(24, 112, 32) : c_black);
    draw_rectangle(meter_x + 4, 21, meter_x + 11, 54, false);
    draw_rectangle(meter_x + 3, 22, meter_x + 12, 53, false);
    draw_set_color(c_white);
    var magic = ceil(clamp(MagicW, 0, MAGICAMOUNT_MAX) / 2);
    if (magic > 0) {
        draw_set_color(make_color_rgb(32, 192, 40));
        draw_rectangle(meter_x + 4, 55 - magic, meter_x + 11, 54, false);
        draw_set_color(make_color_rgb(248, 248, 248));
        draw_line(meter_x + 5, 55 - magic, meter_x + 10, 55 - magic);
    }

    // Hearts
    draw_sprite_ext(sHUD_Life, 0, heart_x + 18, 14, 1, 1, 0, HealthLowPulseColor, MainAlpha);
    var capacity = global.Inventory.ItemData[ItemClass.HeartPiece].Amount;
    var health = clamp(LinkHealth - AddHealth, 0, capacity);
    for (var heart = 0; heart < capacity; heart++) {
        var value = clamp(health - heart, 0, 1);
        var frame = value >= 1 ? 4 : (value > 0 ? max(1, floor(value * 4)) : 0);
        draw_sprite_ext(sHUD_Heart, frame, heart_x + (heart mod 10) * 8, 24 + (heart div 10) * 8, 1, 1, 0, HealthLowPulseColor, MainAlpha);
    }

    draw_set_color(c_white);
    draw_set_alpha(1);

} }
