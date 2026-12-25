// Displays with HDR: two rows in Options > Display. What shines is brighter than white there (engine/view/brighter.h).
//
// The program finds out by itself whether the display has HDR and whether that is switched on, also in the middle of a game, so the rows can come and
// go. White is as bright as the system shows other programs, until the player chooses for this one.

global.NovaHDR = {wanted: true, white: 0, there: 0};  // there: what NovaWindow_Hdr said last. 1 the display has it, 2 the game is shown with it

// In candelas for a square metre, which players call nits. 0 for that of other programs
function NovaHDR_Whites() {
    static whites = [0, 100, 125, 150, 175, 200, 250, 300, 350, 400];
    return whites;
}

function NovaHDR_Load() {
    var white = ini_read_real("Display", "HDRWhite", 0);
    global.NovaHDR.wanted = ini_read_real("Display", "HDR", 1) == 1;
    global.NovaHDR.white = array_contains(NovaHDR_Whites(), white) ? white : 0;
    NovaWindow_SetHdr(global.NovaHDR.wanted, global.NovaHDR.white);
}

function NovaHDR_Choose(wanted, white) {
    global.NovaHDR.wanted = wanted;
    global.NovaHDR.white = white;
    NovaWindow_SetHdr(wanted, white);
    NovaOption_Write("Display", "HDR", wanted ? 1 : 0);
    NovaOption_Write("Display", "HDRWhite", white);
}

// Which of the two rows there are. They change between two steps only, or a page would have others than its cursor knows of
function NovaHDR_Look() { global.NovaHDR.there = NovaWindow_Hdr(); }

function NovaHDR_Rows(complete) {
    var there = complete ? 2 : global.NovaHDR.there;
    return there == 2 ? ["hdr", "hdr_white"] : there == 1 ? ["hdr"] : [];
}

function NovaHDR_WhiteNames() {
    static names = array_map(NovaHDR_Whites(), function(white) { return white == 0 ? "Automatic" : string(white) + " nits"; });
    return names;
}

// ---- The picture beside them: a word as white as any other, and a flame that goes as far above it as one in a room

function NovaHDR_DrawSample(x, y, width, height) {
    var stage = NovaOptions_DrawStage(x, y, width, height);
    var scale = 2.6, left = stage.x - 8 * scale, top = stage.y + 5 - 16 * scale, flame = top + 7.6 * scale;
    var flicker = 0.92 + 0.05 * sin(current_time / 170) + 0.03 * sin(current_time / 61);
    NovaStage_Shade(stage.x, stage.y + 1, 44, 0.7);
    NovaUI_Sprite(sTorch_Lit, (current_time div 130) mod 4, left, top, scale, 1, c_white, 0.3);
    gpu_set_blendmode(bm_add);
    NovaSoft_Draw(NovaSoft.Pool, stage.x - 46, flame - 40, 92, 84, #C86828, 0.26 * flicker);
    NovaSoft_Draw(NovaSoft.Pool, stage.x - 14, flame - 14, 28, 26, #FFB860, 0.30 * flicker);
    NovaSoft_Draw(NovaSoft.Pool, stage.x - 8, flame - 7, 16, 16, #FFF0D0, 0.30 * flicker);
    gpu_set_blendmode(bm_normal);
    NovaUI_Text(stage.x, y + 5, "White", 1.4, c_white, 0.5);
}
