// The one line of words on the title: what to press, for whatever the player has in the hand. It is the quietest thing of the picture. It comes when the
// name has stood there for a second, breathes with the music, and lights up once when somebody has pressed something. In the main menu it goes out.
// Where the name waits for the place, at the very first start, it says that something is loading if that takes longer than a second, and how far that is.
//
// The letters are those of the logo, as small capitals, on the axis of the logo below the hero: name, wall, hero and words read as one line. On an upright
// phone 22 of them are as wide as the name. A longer line gets smaller letters there.
//   global.NovaTitleWords   says  which line is seen, `part` of it while it changes for another device
//                           lit   how strong it was when it was answered, and `gone` the steps since then

enum NovaTitleSays { Loading, Touch, Button, Key }

#macro NovaTitleWords_Comes 60      // steps from the first that is seen of them until they are there
// The brightest moment of a breath lies on the first beat of two bars of the main theme, so long after that has begun
#macro NovaTitleWords_Beat 299.8
#macro NovaTitleWords_Breath 212.56
#macro NovaTitleWords_Change 10     // steps in which one line goes, and then the other one comes
#macro NovaTitleWords_Gone 20       // steps after the answer

global.NovaTitleWords = {says: NovaTitleSays.Key, part: 1, lit: 0, gone: 0};

function NovaTitleWords_Wanted() {
    if (Time < global.NovaTitle_Course.opens) return NovaTitleSays.Loading;
    if (NovaTouch_There()) return NovaTitleSays.Touch;
    return NovaPad_Expected() ? NovaTitleSays.Button : NovaTitleSays.Key;
}

function NovaTitleWords_Text(says) {
    switch (says) {
        case NovaTitleSays.Loading: return Say("menus.title.loading");
        case NovaTitleSays.Touch: return Say("menus.title.touch");
        case NovaTitleSays.Button: return Say("menus.title.button");
    }
    return Say("menus.title.key");
}

function NovaTitleWords_Begin() { global.NovaTitleWords = {says: NovaTitleWords_Wanted(), part: 1, lit: 0, gone: 0}; }

function NovaTitleWords_Step() {
    var words = global.NovaTitleWords, wanted = NovaTitleWords_Wanted();
    words.part = clamp(words.part + (words.says == wanted ? 1 : -1) / NovaTitleWords_Change, 0, 1);
    if (words.part == 0) words.says = wanted;
}

function NovaTitleWords_Strength(time) {
    var breath = 0.5 + 0.5 * cos((time - global.NovaTitle_Course.theme - NovaTitleWords_Beat) * 2 * pi / NovaTitleWords_Breath);
    var from = global.NovaTitle_Course.words;
    return NovaTitle_Smooth(from, from + NovaTitleWords_Comes, time) * lerp(0.4, 0.8, breath) * global.NovaTitleWords.part;
}

// Whoever was faster than the words does not see them any more
function NovaTitleWords_Answer(time) {
    global.NovaTitleWords.lit = NovaTitleWords_Strength(time);
    global.NovaTitleWords.gone = 0;
}

function NovaTitleWords_Draw(time, waits) {
    var words = global.NovaTitleWords;
    if (words.says != NovaTitleSays.Loading) {
        NovaTitleWords_DrawLine(NovaTitleWords_Strength(time), 0);
        return;
    }
    // While the place is coming the light in the middle already speaks for it. The words can still be fading when it is there.
    if (time < NovaTitle_Spark + 11 || !NovaTitle_Waiting(time)) return;
    var says = NovaTitle_Smooth(60, 120, waits) * words.part;
    NovaTitleWords_DrawLine(0.5 * says, 0);
    if (says <= 0) return;
    // Over the word stands how far it is
    var seen = global.NovaScreen;
    NovaUI_BeginMenu();
    gpu_set_colorwriteenable(true, true, true, false);
    NovaLoading_DrawLight((seen.left + seen.right) / 2, lerp(seen.top, seen.bottom, 0.94) - 2.4 * NovaTitleWords_High(), 0.8 * says, says);
    gpu_set_colorwriteenable(true, true, true, true);
    NovaUI_End();
}

function NovaTitleWords_DrawAnswer() {
    var words = global.NovaTitleWords, time = words.gone;
    if (words.lit <= 0 || time >= NovaTitleWords_Gone) return;
    var light = NovaTitle_Smooth(0, 4, time) * (1 - NovaTitle_Smooth(5, NovaTitleWords_Gone, time)) * min(1, 3 * words.lit);
    NovaTitleWords_DrawLine(max(light, words.lit * (1 - NovaTitle_Smooth(0, 6, time))), light);
}

// How high the letters are, in units: always less than the smallest ones of the logo, and never less than 14 pixels
function NovaTitleWords_High() { return max(0.0335 * NovaTitle_LogoPlace().width, 14 / global.NovaScreen.scale); }

// `lit` from 0 to 1 is how much of the gold of the logo is on it, and of its light around it
function NovaTitleWords_DrawLine(strength, lit) {
    if (strength <= 0) return;
    NovaUI_BeginMenu();
    gpu_set_colorwriteenable(true, true, true, false); // the picture stays opaque, or it would be darker wherever something lies on it
    var ui = global.NovaUI, seen = global.NovaScreen, text = NovaTitleWords_Text(global.NovaTitleWords.says);
    // Small capitals are 34.5 pixels high in the picture of the letters, and their feet stand 50 below its upper edge
    var high = NovaTitleWords_High(), scale = high / 34.5, between = 0.34 * high, length = string_length(text);
    draw_set_font(ui.serif);
    draw_set_halign(fa_left);
    draw_set_valign(fa_top);
    var width = -between, steps = [];
    for (var i = 1; i <= length; i++) {
        var step = (string_width(string_char_at(text, i)) - (ui.kerning[$ string_copy(text, i, 2)] ?? 0)) * scale + between;
        array_push(steps, step);
        width += step;
    }
    var fit = min(1, 0.86 * (seen.right - seen.left) / width);
    high *= fit;
    scale *= fit;
    width *= fit;
    var left = NovaUI_SnapX((seen.left + seen.right - width) / 2), foot = NovaUI_SnapY(lerp(seen.top, seen.bottom, 0.94));

    var presence = min(1, 3 * strength);
    NovaUI_Shade(left + high, foot - 0.6 * high, width - 2 * high, 0.2 * high, 3.4 * high, 0.5 * presence * (1 - lit));
    if (lit > 0) NovaUI_Shade(left + high, foot - 0.6 * high, width - 2 * high, 0.2 * high, 2.6 * high, 0.20 * lit, #FFC060);
    shader_set(shd_NovaSerif);
    shader_set_uniform_f(ui.serif_edge, 14 * scale * ui.pixels, 0.16);
    shader_set_uniform_f(ui.serif_written, NovaWhole, 1);
    for (var pass = 0; pass < 2; pass++) {
        draw_set_color(pass == 0 ? NovaShade : merge_color(#E2C48C, #FFECC0, lit));
        draw_set_alpha(pass == 0 ? 0.75 * presence : strength);
        var pen = left - 10 * scale;
        for (var i = 0; i < length; i++) {
            draw_text_transformed(pen, foot - 50 * scale, string_char_at(text, i + 1), scale, scale, 0);
            pen += steps[i] * fit;
        }
    }
    shader_reset();
    gpu_set_colorwriteenable(true, true, true, true);
    NovaUI_End();
}
