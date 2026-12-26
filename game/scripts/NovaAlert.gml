// Short words that the game shows for a moment, over the HD-2D picture: nothing more fits into the inventory, a secret door is near.
// The flat picture has those of the game (oInventoryFull/Draw_0, oPendantAlert/Draw_0). Functions of oRender.

function NovaAlert_New() { return {full: NovaUI_NewMotion(), words: "", place: [0, 0]}; }

function NovaAlert_Draw(layout, there) {
    var alert = Alerts;
    var full = there && instance_exists(oInventoryFull) && oLink.State != LinkState.TreasureOpening;
    if (full) {
        alert.words = oInventoryFull.MaxedOut ? "Maxed out" : "Inventory full";
        alert.place = NovaHD_Point(oLink.x, oLink.y);
    }
    var part = NovaUI_Move(alert.full, full, 6);
    if (part <= 0 && !instance_exists(oPendantAlert)) return;
    NovaUI_Begin(layout.world_left, layout.world_top, NovaStatus_Scale(layout));
    var wide = layout.world_x / global.NovaUI.scale;
    var high = layout.world_y / global.NovaUI.scale;
    // Above his head. What the button does with the thing stands below him
    if (part > 0) {
        var width = NovaUI_TextWidth(alert.words, 0.8) + 12;
        var x = clamp(alert.place[0] * wide - width / 2, 6, 256 * wide - width - 6);
        var y = max(alert.place[1] * high - 38 * high, 4) + 3 * (1 - part);
        NovaUI_BeginSign(id, 1, x, y, width, 16);
        NovaUI_Glass(NovaGlass.Tag, x, y, width, 16, part);
        NovaUI_Text(x + 6, y + 2, alert.words, 0.8, NovaCream, 0, part);
        NovaUI_EndSign();
    }
    with (oPendantAlert) {
        var words = NovaPrompt_Word(Str);
        var width = NovaUI_TextWidth(words) + 34;
        var x = 128 * wide - width / 2;
        var y = 80 * high - 11;
        NovaUI_Glass(NovaGlass.Panel, x, y, width, 22, Alpha);
        NovaUI_Icon(sprite_index, image_index, x + 6, y + 3, 16, Alpha);
        NovaUI_Text(x + 26, y + 3.5, words, 1, NovaCream, 0, Alpha);
    }
    NovaUI_End();
}
