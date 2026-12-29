// Displays with HDR: two rows in Options > Display. What shines is brighter than white there (engine/view/brighter.h).
//
// The program finds out by itself whether the display has HDR and whether that is switched on, also in the middle of a game, so the rows can come and
// go. White is as bright as the system shows other programs, until the player chooses for this one. On a phone the player's brightness bar decides on it
// alone, so there is one row, and it is off until the player wants it (engine/system/hdr_display.h). The second row opens a page with both numbers
// (NovaHDRPage.gml).
//
// Nobody can try every phone and every PC, and on a black picture nobody finds the switch again. So there (NovaWindow_HdrAsks) whoever switches it on is asked
// whether it can stay. Without an answer it goes off by itself, and before a yes nothing is kept, so that the next start is without it, too. On Windows
// it comes by itself, without a question. The program waits there until somebody plays on with it, and hears of that here (NovaHDR_Step).

#macro NovaHDRAnswer 12000  // milliseconds for the answer
#macro NovaHDRComes 600     // so many steps until there has to be a picture to ask about

// there: what NovaWindow_Hdr said last. 1 the display has it, 2 the game is shown with it, 3 the same on a phone. tries: above 0 until the player has answered
global.NovaHDR = {wanted: NovaWindow_HdrAtFirst(), white: 0, light: 0, there: 0, tries: 0, until: 0};

// In candelas for a square metre, which players call nits. 0 for that of other programs
function NovaHDR_Whites() {
    static whites = [0, 100, 125, 150, 175, 200, 225, 250, 300, 350, 400, 500];
    return whites;
}

function NovaHDR_Load() {
    var white = ini_read_real("Display", "HDRWhite", 0), light = ini_read_real("Display", "HDRLight", 0);
    global.NovaHDR.wanted = ini_read_real("Display", "HDR", NovaWindow_HdrAtFirst()) == 1;
    global.NovaHDR.white = array_contains(NovaHDR_Whites(), white) ? white : 0;
    global.NovaHDR.light = array_contains(NovaHDR_Lights(), light) ? light : 0;
    NovaWindow_SetHdr(global.NovaHDR.wanted, global.NovaHDR.white, global.NovaHDR.light);
}

function NovaHDR_Choose(wanted, white = global.NovaHDR.white, light = global.NovaHDR.light) {
    global.NovaHDR.wanted = wanted;
    global.NovaHDR.white = white;
    global.NovaHDR.light = light;
    NovaWindow_SetHdr(wanted, white, light);
    if (global.NovaHDR.tries > 0) return;
    NovaOption_Write("Display", "HDR", wanted ? 1 : 0);
    NovaOption_Write("Display", "HDRWhite", white);
    NovaOption_Write("Display", "HDRLight", light);
}

// Whether the player has a number of his own in place of what the system says
function NovaHDR_HasNumbers() { return global.NovaHDR.white > 0 || global.NovaHDR.light > 0; }

// Which of the two rows there are. They change between two steps only, or a page would have others than its cursor knows of
function NovaHDR_Look() { global.NovaHDR.there = NovaWindow_Hdr(); }

function NovaHDR_Rows(complete) {
    var there = complete ? 2 : global.NovaHDR.there;
    return there == 2 ? ["hdr", "hdr_white"] : there > 0 ? ["hdr"] : [];
}

// Automatic or Off, and on a phone a switch
function NovaHDR_Info() {
    static automatic = {label: Say("options.hdr"), kind: "choice", names: SayAll("options.hdr"), fallback: NovaWindow_HdrAtFirst() ? 0 : 1, help: Say("options.hdr.help")};
    static on_phone = {label: Say("options.hdr"), kind: "toggle", fallback: 0, help: Say("options.hdr_phone.help")};
    return NovaWindow_HdrOnPhone() ? on_phone : automatic;
}

function NovaHDR_Get() { return global.NovaHDR.wanted == NovaWindow_HdrOnPhone() ? 1 : 0; }
function NovaHDR_Set(value) {
    var hdr = global.NovaHDR, wanted = (value == 1) == NovaWindow_HdrOnPhone();
    // "Defaults" may find it on already, or a display that has none
    hdr.tries = wanted && !hdr.wanted && hdr.there > 0 && NovaWindow_HdrAsks() ? NovaHDRComes : 0;
    NovaHDR_Choose(wanted);
}

// In every step of a room: whether Link walks. Nobody makes him do that for long on a picture that is black (engine/app/hdr_trial.h)
function NovaHDR_Step() {
    if (instance_exists(oHUD) && !NovaContextBlocked() && oLink.State == LinkState.Walking) NovaWindow_HdrWalks();
}

// Whether the player has just switched it on, and no picture has it yet
function NovaHDR_Comes() { return global.NovaHDR.tries > 0 && global.NovaHDR.there < 2; }

// In every step of the options: whether it is time for the question
function NovaHDR_Asks() {
    var hdr = global.NovaHDR;
    if (hdr.tries == 0) return false;
    hdr.until = current_time + NovaHDRAnswer;
    if (hdr.there >= 2) return true;
    if (--hdr.tries == 0) NovaHDR_Answer(false);
    return false;
}

function NovaHDR_Answer(stays) {
    global.NovaHDR.tries = 0;
    if (stays) NovaWindow_HdrStays();
    NovaHDR_Choose(stays);
}

// Whoever leaves the options before that has given none
function NovaHDR_Leave() {
    if (global.NovaHDR.tries > 0) NovaHDR_Answer(false);
}

function NovaHDR_SecondsLeft() { return max(0, ceil((global.NovaHDR.until - current_time) / 1000)); }

function NovaHDR_DrawQuestion(focus) {
    NovaMenu_Dialog(Say("options.hdr_keep"), Say("options.hdr_keep.wait", {count: NovaHDR_SecondsLeft()}), focus, Say("options.hdr_keep.yes"), Say("options.hdr_keep.no"));
}

// The window of that question while no picture has HDR yet
function NovaHDR_DrawComing() { NovaMenu_DialogWaits(Say("start.hdr"), Say("options.hdr_keep.wait", {count: NovaHDRAnswer div 1000})); }

// HDR needs another OpenGL, and this is the last picture before the game stands still for that (app/new_context.cpp). Whoever has just switched it on sees the
// window over the options already, and is asked in it. Otherwise the game has come to a display with HDR, and nobody is asked
function NovaHDR_Over() {
    if (NovaHDR_Comes()) return;
    NovaUI_BeginPage(0, 0, window_get_width(), window_get_height());
    NovaMenu_DialogWaits(Say("start.hdr"), "");
    NovaUI_End();
}

// ---- The picture beside them: a word as white as any other, and a flame that goes as far above it as one in a room

function NovaHDR_DrawSample(x, y, width, height) {
    var stage = NovaOptions_DrawStage(x, y, width, height);
    // The word stands above it, also in the low pictures of a phone
    var scale = min(2.6, (stage.y - y - 22) / 16), part = scale / 2.6;
    var left = stage.x - 8 * scale, top = stage.y + 5 - 16 * scale, flame = top + 7.6 * scale;
    var flicker = 0.92 + 0.05 * sin(current_time / 170) + 0.03 * sin(current_time / 61);
    NovaStage_Shade(stage.x, stage.y + 1, 44, 0.7);
    NovaUI_Sprite(sTorch_Lit, (current_time div 130) mod 4, left, top, scale, 1, c_white, 0.3);
    gpu_set_blendmode(bm_add);
    NovaSoft_Draw(NovaSoft.Pool, stage.x - 46 * part, flame - 40 * part, 92 * part, 84 * part, #C86828, 0.26 * flicker);
    NovaSoft_Draw(NovaSoft.Pool, stage.x - 14 * part, flame - 14 * part, 28 * part, 26 * part, #FFB860, 0.30 * flicker);
    NovaSoft_Draw(NovaSoft.Pool, stage.x - 8 * part, flame - 7 * part, 16 * part, 16 * part, #FFF0D0, 0.30 * flicker);
    gpu_set_blendmode(bm_normal);
    NovaUI_Text(stage.x, y + 5, Say("options.hdr_white.sample"), 1.4, c_white, 0.5);
}
