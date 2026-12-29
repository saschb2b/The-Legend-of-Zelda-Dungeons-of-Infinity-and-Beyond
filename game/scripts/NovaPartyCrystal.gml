// Whoever has fallen floats in a crystal of his colour, with his stones over it. It lies over the finished picture, so everybody sees it from across the room and in
// the dark. While somebody helps him a light grows in it from the middle, a heart flies into it from there, and with that it opens. Then two rings go out from him.
// The light that falls from him on floors and walls is one of the picture (NovaPartyLight_Shine).
// Functions of oRender, in his moment.

#macro NovaPartyCrystalWide 28  // units
#macro NovaPartyCrystalHigh 39
#macro NovaPartyCrystalCut 11.5 // of its corners
#macro NovaPartyCrystalHeart 15 // the heart that flies into it
#macro NovaPartyCrystalOver 15  // pixels of the game from the ground to its middle
#macro NovaPartyRings 1000      // milliseconds that the rings are there

// What the word for helping stands over: the crystal with its stones (NovaThing_Stand)
function NovaPartyCrystal_Stand(hero) { return {x: hero.x, foot: hero.y, wide: NovaPartyCrystalWide, high: NovaPartyCrystalOver + NovaPartyCrystalHigh * 0.65, looks: UP, carried: false, at_feet: false}; }

// It goes when the picture gets dark for him or for the friend whom he follows, as on a stair
function NovaPartyCrystal_IsThere() {
    if (!instance_exists(oLink) || !NovaPartyLight_IsOne(oLink.id) || !oLink.NovaFallen || oLink.NovaLeaves != 0 || NovaPartyCrystal_GetsDark()) return false;
    var before = beyond_party_turn(oLink.NovaLed), dark = NovaPartyCrystal_GetsDark();
    beyond_party_turn(before);
    return !dark;
}
function NovaPartyCrystal_GetsDark() { return global.FadeOut || global.RoomFadeBlackOut || (instance_exists(oLink) && oLink.State == LinkState.Descending); }

// Where the picture shows somebody, and while a heart is on its way to him, where that has set off
function NovaPartyCrystal_Point(hero) {
    var place = NovaHD_Point(hero.x, hero.y);
    if (hero.NovaHeart == undefined) return [place[0], place[1]];
    var from = NovaHD_Point(hero.NovaHeart.x, hero.NovaHeart.y);
    return [place[0], place[1], from[0], from[1]];
}

// In the picture of one of them: his own, and those of his friends who float in the same room
function NovaPartyCrystal_DrawHere(layout) {
    var me = beyond_party_now(), here = global.CurrentRoomIndex;
    for (var i = 0; i >= 0; i = beyond_party_next(i)) {
        var hero = global.NovaParty.heroes[i];
        if (!instance_exists(hero)) continue;
        var place = NovaPartyCrystal_Point(hero); // as this half sees him: in his own moment the camera is his
        beyond_party_turn(i);
        if (global.CurrentRoomIndex == here) NovaPartyCrystal_Draw(layout, i, place);
        beyond_party_turn(me);
    }
}

// `place`: what NovaPartyCrystal_Point says. `there`: how much of the picture is there. `stays`: he shares this picture. Between two who stand far apart in it a light can float out of it, and
// then the crystal waits at its edge
function NovaPartyCrystal_Draw(layout, who, place, there = 1, stays = false) {
    if (global.NovaSight == undefined || !instance_exists(oLink)) return;
    var is_there = NovaPartyCrystal_IsThere(), part = NovaUI_Move(global.NovaSight.crystals[who], is_there, 9) * there, scale = NovaStatus_Scale(layout);
    var x = place[0] * layout.world_x / scale, y = (place[1] - NovaPartyCrystalOver) * layout.world_y / scale;
    if (stays) {
        var side = NovaPartyCrystalWide / 2 + 4, half = NovaPartyCrystalHigh / 2 + 4;
        x = clamp(x, side, layout.world_width / scale - side);
        y = clamp(y, half + 13, layout.world_height / scale - half); // up to two rows of stones stand over it
    }
    if (!is_there) NovaPartyCrystal_DrawRings(layout, scale, who, x, y, there);
    if (part <= 0) return;
    var opens = !is_there && !NovaPartyLight_IsOne(oLink.id); // around him who stands there again
    var size = lerp(opens ? 1.4 : 0.6, 1, part);
    y += sin(current_time / 340 + who);
    var wide = NovaPartyCrystalWide * size, high = NovaPartyCrystalHigh * size, cut = NovaPartyCrystalCut * size, left = x - wide / 2, top = y - high / 2;
    var helped = opens || oLink.NovaHeart != undefined ? 1 : oLink.NovaGlow, breath = 0.5 + 0.5 * sin(current_time / 420);
    var colour = NovaPartyLook_Colour(who), light = merge_color(colour, c_white, 0.35 + 0.4 * helped), glass = NovaPartyCrystal_Part(colour, 0.2, 0.7), line = NovaPartyCrystal_Part(light, 1, 1);
    NovaUI_Begin(layout.world_left, layout.world_top, scale);
    if (!opens) NovaPartyStatus_MakeFigure(Status);
    NovaUI_BeginSign(oLink.id, 4 + who, x - 44, y - 50, 88, 100);
    global.NovaUI.alpha = part;
    gpu_set_blendmode(bm_add);
    NovaUI_Shade(x - 5, y - 10, 10, 20, 30, 0.34 + 0.1 * breath + 0.3 * helped, colour);
    gpu_set_blendmode(bm_normal);
    NovaUI_DrawGlass({glass: glass, line: line, shape: [cut, 0.75, 1.3, 5], shade: [0.5, 0, 0, 0.7], sheen: 0.1}, left, top, wide, high, 1);
    if (helped > 0) NovaUI_Fill(x - wide * helped / 2, y - high * helped / 2, wide * helped, high * helped, light, 0.85, cut * helped, 0.2);
    if (!opens) NovaPartyStatus_Figure(Status, x, y + 12.5, 1);
    NovaUI_DrawGlass({glass: NovaPartyCrystal_Part(light, 1, 0.16), line: [0, 0, 0, 0], shape: [cut, -9, 0, 0], shade: [0, 0, 0, 0], sheen: 0.5}, left, top, wide, high, 1);
    NovaPartyStatus_Stones(x, top - 5, who, part);
    NovaUI_EndSign();
    if (array_length(place) > 2) {
        var way = NovaPartyLight_HeartWay(oLink.NovaHeart), heart = NovaPartyCrystalHeart * (1 + 0.35 * way[1]);
        var heart_x = lerp(place[2] * layout.world_x / scale, x, way[0]), heart_y = lerp((place[3] - 22) * layout.world_y / scale, y, way[0]) - 30 * way[1];
        NovaUI_BeginHearts(heart);
        NovaUI_DrawHeart(heart_x - heart / 2, heart_y - heart / 2, heart, oLink.NovaHeart.gift, there, 0, 0.5 * way[1]);
        shader_reset();
    }
    NovaUI_End();
}

// They have the shape of the crystal and his colour, and slow down on their way
function NovaPartyCrystal_DrawRings(layout, scale, who, x, y, there) {
    var age = (current_time - oLink.NovaRose) / NovaPartyRings;
    if (age >= 1 || there <= 0 || NovaPartyLight_IsOne(oLink.id)) return;
    var light = NovaPartyCrystal_Part(merge_color(NovaPartyLook_Colour(who), c_white, 0.35), 1, 1);
    NovaUI_Begin(layout.world_left, layout.world_top, scale);
    for (var i = 0; i < 2; i++) {
        var part = clamp(age * 1.5 - i * 0.4, 0, 1), size = 1.2 + 2.3 * (1 - sqr(1 - part));
        if (part <= 0 || part >= 1) continue;
        var wide = NovaPartyCrystalWide * size, high = NovaPartyCrystalHigh * size;
        NovaUI_DrawGlass({glass: [0, 0, 0, 0], line: light, shape: [NovaPartyCrystalCut * size, 0.75, 1.3, 5], shade: [0, 0, 0, 0], sheen: 0}, x - wide / 2, y - high / 2, wide, high, (1 - part) * there);
    }
    NovaUI_End();
}

function NovaPartyCrystal_Part(colour, share, alpha) {
    return [color_get_red(colour) / 255 * share, color_get_green(colour) / 255 * share, color_get_blue(colour) / 255 * share, alpha];
}
