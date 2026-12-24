// The name of a floor when one enters it, large and quiet over the HD-2D picture. oHUD decides when it comes and goes: its opacity
// rises from -3 by 0.05 in every step, so there is a second before it shows, stays at 1 for two seconds and falls again.
// The flat picture has the letters of the game in its middle (oHUD/Draw_0). A function of oRender, which keeps `PlaceAbove` and `PlaceFloor`.

#macro NovaPlaceSize 19

function NovaPlace_Draw(layout, covered) {
    if (!instance_exists(oHUD) || !oHUD.ShowLevelName) {
        PlaceAbove = undefined;
        PlaceMotion = NovaUI_NewMotion();
        PlaceMotion.part = 1;
        return;
    }
    var shown = oHUD.ShowLevelName_Alpha;
    var free = NovaUI_Move(PlaceMotion, !covered, 6);
    if (shown < -0.9 || free <= 0) return;
    // In the half where the hero is not, once for each floor. He may fall into the next one while this name stands there
    if (PlaceAbove == undefined || PlaceFloor != global.Level.Index) {
        PlaceAbove = !instance_exists(oLink) || NovaHD_Point(oLink.x, oLink.y)[1] > 118;
        PlaceFloor = global.Level.Index;
    }

    var coming = oHUD.ShowLevelName_FadeDir == 1;
    var name = global.DungeonNames[global.Level.Index];
    var scale = layout.world_height / 240;
    NovaUI_Begin(layout.world_left + layout.world_width / 2, layout.world_top, scale);
    var width = NovaUI_HeadingWidth(name, NovaPlaceSize);
    var y = PlaceAbove ? 60 : 163;
    var fade = coming ? 1 : NovaUI_Ease(shown);
    global.NovaUI.alpha = free * fade;
    // The line grows out of its diamond, then the letters come from left to right
    var line = coming ? NovaUI_EaseOut((shown + 0.9) / 1.6) : 1;
    NovaUI_Shade(-width / 2 + 10, y + 4, width - 20, 14, 46, 0.40 * (coming ? NovaUI_Ease((shown + 0.9) / 1.9) : 1));
    if (shown > 0 || !coming) {
        global.NovaUI.written = coming && shown < 1 ? -width / 2 - 4 + (width + 60) * shown : NovaWhole;
        NovaUI_Heading(0, y, name, NovaPlaceSize, 0.5);
        global.NovaUI.written = NovaWhole;
    }
    NovaUI_Line(-width * 0.5 * line, y + 22, width * line, line);
    NovaUI_End();
}
