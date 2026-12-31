// The panels where they lie below the HD-2D picture: in a window that is higher than it is wide, and between the buttons of a phone that is held upright.
// They show the same things as those beside it (NovaSides.gml), in rows instead of columns, so one sees everything at once there as well.
// Functions of oRender.

#macro NovaSidesLow 58         // how high they are
#macro NovaSidesLowThings 153  // and how wide: what the hero wears and has found,
#macro NovaSidesLowWay 209     // and the small map with the floors,
#macro NovaSidesLowApart 8     // so far beside it
#macro NovaSidesLowBelow 7     // from the picture down to them
#macro NovaSidesLowAir 5       // at least, down to the edge of the window or to a button

// Where there is room for them: their upper edge in pixels, and how large they are compared to those beside the picture. Or undefined. On an upright phone that is
// below all buttons, never between two rows of them: there everybody looks for a button and for nothing else. They get smaller before they go, but not so small
// that nobody could read them
function NovaSidesLow_Find(layout) {
    var unit = NovaStatus_Scale(layout), picture = layout.stage_top + layout.stage_height, first = picture;
    if (layout.touch) for (var button = NovaTouch.A; button <= NovaTouch.Pad; button++) {
        var place = NovaTouch_Place(button, NovaTouchUse.Play);
        if (place != undefined) first = max(first, place[1] + place[3]);
    }
    var free = (picture + layout.below - first) / unit, above = first == picture ? NovaSidesLowBelow : NovaSidesLowAir;
    var wide = (layout.stage_width / unit - 16) / (NovaSidesLowThings + NovaSidesLowApart + NovaSidesLowWay);
    var fits = min(1, wide, (free - above - NovaSidesLowAir) / NovaSidesLow);
    if (fits < max(0.75, 1.5 / unit)) return undefined;
    var space = free - NovaSidesLow * fits;
    var offset = first != picture ? space / 2 : (layout.full ? space - NovaSidesLowAir : above);
    return {y: first + unit * offset, fits: fits};
}

// As NovaSides_FindPlace. Both together stand in the middle
function NovaSidesLow_Place(layout) {
    if (layout.low == undefined) return undefined;
    var scale = NovaStatus_Scale(layout) * layout.low.fits;
    var x = (layout.stage_width / scale - NovaSidesLowThings - NovaSidesLowApart - NovaSidesLowWay) / 2;
    return {scale: scale, from: layout.stage_left, x: x, right: x + NovaSidesLowThings + NovaSidesLowApart, y: layout.low.y / scale};
}

// Of NovaSides_Things: what he wears, the pendants beside that, and the crystals above them
function NovaSidesLow_ThingAt(index) {
    if (index < 9) return [3.5 + (index mod 3) * 17.5, 3 + (index div 3) * 17.5, 17];
    if (index < 17) return [63 + ((index - 9) mod 4) * 21.5, 21.5 + ((index - 9) div 4) * 17, 21.5, 16];
    return [113 + (index - 17) * 12, 3, 12, 14];
}

function NovaSidesLow_PaintThings() {
    NovaUI_Panel(0, 0, NovaSidesLowThings, NovaSidesLow);
    NovaUI_LineDown(59.5, 5, 48, 0.55, NovaGold);
    NovaUI_Sprite(sHUD_Icon_Attack, 0, 64, 5);
    NovaUI_Text(75, 2.6, string(oLink.AttackPoints), 1, oHUD.AttackColor);
    NovaUI_Sprite(sHUD_Icon_Defense, 0, 88, 5);
    NovaUI_Text(99.5, 2.6, string(oLink.DefensePoints), 1, oHUD.DefenseColor);
    NovaUI_Line(64, 19.5, 84, 0.55, NovaGold);
    NovaSides_PaintEach();
}

function NovaSidesLow_PaintWay() {
    NovaUI_Panel(0, 0, NovaSidesLowWay, NovaSidesLow);
    NovaSides_PaintMap(NovaSidesMapX, 5);
    NovaUI_LineDown(57.5, 5, 48, 0.55, NovaGold);
    NovaSidesLow_PaintFloors(61.5);
}

// The thread goes from left to right here. The hero is above his floor, and below lies what waits on it
function NovaSidesLow_PaintFloors(x) {
    var step = 8.8, thread = 28, here = max(global.Level.Index, 1), end_x = x + 12 * step;
    NovaUI_Fill(x + step / 2, thread - 0.3, 11.5 * step, 0.6, NovaGold, 0.32);
    var here_x = here >= 13 ? end_x + 18.5 : x + (here - 0.5) * step + (global.SaveLevel ? step / 2 : 0), wide = here >= 13 ? 38 : 10;
    NovaUI_Glass(NovaGlass.Chosen, here_x - wide / 2, 3, wide, global.SaveLevel ? 52 : 39); // down to the shelters, or with one of them
    for (var i = 1; i <= 12; i++) {
        var at_x = x + (i - 0.5) * step, at = i == here && !global.SaveLevel;
        NovaSides_PaintFloor(i, here, at, at_x, thread);
        NovaUI_Text(at_x, thread - 13, string(i), 0.65, at ? c_white : NovaQuiet, 0.5, i <= here ? 1 : 0.75);
    }
    for (var i = 0; i < array_length(NovaSidesSigns); i++) {
        var sign = NovaSidesSigns[i];
        if (i >= oHUD.BossesDefeated) NovaUI_Sprite(sHUD_DungeonIcons, sign[1], x + (sign[0] - 0.5) * step - 4, thread + 5);
    }
    for (var i = 3; i <= 11; i += 2) NovaUI_Sprite(sHUD_DungeonIcons, 3, x + i * step - 4, thread + 15);
    NovaSides_PaintAgahnim(end_x + 1.5, thread - 7.5);
    NovaUI_Sprite(NovaOutfit_Pose(beyond_party_now(), global.LinkSpr_DungeonIcon), 0, here_x, 15.5, 0.75);
}
