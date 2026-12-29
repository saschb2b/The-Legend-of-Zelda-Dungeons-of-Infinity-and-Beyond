// Short words that the game shows for a moment, over the HD-2D picture: nothing more fits into the inventory, a secret door is near.
// The flat picture has those of the game (oInventoryFull/Draw_0, oPendantAlert/Draw_0). Functions of oRender.

function NovaAlert_New() { return {full: NovaUI_NewMotion(), words: "", spot: NovaThing_NewSpot()}; }

function NovaAlert_Draw(layout, there) {
    var alert = Alerts, scale = NovaStatus_Scale(layout);
    var full = there && instance_exists(oInventoryFull) && oLink.State != LinkState.TreasureOpening;
    if (full) alert.words = oInventoryFull.MaxedOut ? Say("play.alert.maxed_out") : Say("play.alert.full");
    if (alert.full.part <= 0) alert.spot = NovaThing_NewSpot();
    var part = NovaUI_Move(alert.full, full, full ? NovaThingComes : NovaThingGoes);
    if (part <= 0 && !instance_exists(oPendantAlert)) return;
    NovaUI_BeginWorld(layout.world_left, layout.world_top, scale);
    if (part > 0 && instance_exists(oLink)) NovaAlert_DrawBeside(alert.words, alert.spot, 1, layout, scale, part);
    with (oPendantAlert) NovaAlert_DrawPendant(layout, scale);
    NovaUI_End();
}

// Above his head, or beside his feet if somebody is there
// Words at Link, where there is room for them. `which` tells them from others that stand there at the same time
function NovaAlert_DrawBeside(words, spot, which, layout, scale, part) {
    var letters = NovaHint_LetterSize(), wide = NovaUI_TextWidth(words, letters) + 6, high = 15 * letters, across = layout.world_x / scale, down = layout.world_y / scale;
    var feet = NovaHD_Point(oLink.x, oLink.y), x = feet[0] * across, y = feet[1] * down, low = y - high / 2;
    var places = [[x - wide / 2, y - 27 * down - high, wide, high], [x + 11 * across, low, wide, high], [x - 11 * across - wide, low, wide, high], [x - wide / 2, y + 5 * down, wide, high]];
    part *= NovaThing_FollowSpot(spot, places, layout, scale, noone, PromptBox == undefined ? [] : [PromptBox]);
    var box = places[spot.place], middle = box[1] + box[3] / 2;
    NovaUI_BeginSign(id, which, box[0], box[1], box[2], box[3]);
    NovaUI_Breath(box[0] + 3, middle, box[2] - 6, letters, part);
    NovaUI_Text(box[0] + 3, middle - 7.5 * letters, words, letters, NovaCream, 0, part);
    NovaUI_EndSign();
}

// A function of oPendantAlert: a secret door is near
function NovaAlert_DrawPendant(layout, scale) {
    var letters = NovaHint_LetterSize(), words = Str, icon = 22 * letters, width = icon + 3 + NovaUI_TextWidth(words, letters);
    var x = 128 * layout.world_x / scale - width / 2, middle = 80 * layout.world_y / scale;
    NovaUI_Breath(x, middle, width, letters, Alpha);
    NovaUI_Icon(sprite_index, image_index, x, middle - icon / 2, icon, Alpha);
    NovaUI_Text(x + icon + 3, middle - 7.5 * letters, words, letters, NovaCream, 0, Alpha);
}

// The flat window has two short lines: the words are parted so that the longer one is as short as it can be
function NovaAlert_FlatLines(words) {
    var best = [words, ""];
    for (var at = string_pos(" ", words); at > 0; at = string_pos_ext(" ", words, at + 1)) {
        var lines = [string_copy(words, 1, at - 1), string_delete(words, 1, at)];
        if (max(string_width(lines[0]), string_width(lines[1])) < max(string_width(best[0]), string_width(best[1]))) best = lines;
    }
    return best;
}
