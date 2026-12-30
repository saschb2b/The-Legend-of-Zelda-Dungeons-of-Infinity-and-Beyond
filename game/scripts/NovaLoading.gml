// While the game loads: the dark in which the title begins, and at the place of its first spark a small light that waits. The program shows it before there
// is a game (app/waiting_light.cpp), and the title goes on with it. In between it looks just as it did there, so that nobody sees who draws it.
//
// If it takes longer than a second a word says what goes on, and a line grows out of the light to both sides, as one lies between two parts of a page
// (NovaUI_Line). When it is as wide as its faint track all is there, and it draws back into the light before the spark leaves that.

function NovaLoading_Draw() {
    display_set_gui_maximise();
    var width = display_get_gui_width(), height = display_get_gui_height(), waits = beyond_waited(), says = NovaTitle_Smooth(60, 120, waits);
    var calm = (NovaWindow_Calm() & 1) != 0;
    NovaUI_Begin(width / 2, height / 2, min(width / 400, height / 300));
    NovaLoading_DrawLight(0, 0, calm ? 1 : 0.75 + 0.25 * cos(waits * 2 * pi / 170), says);
    NovaLoading_DrawWord(0, 0, says);
    NovaUI_End();
}

// The two floors meet in black. As at the title, after a second the light says what it waits for.
function NovaLoading_LongStairs() { NovaLoading_Stairs(1); }
function NovaLoading_Stairs(says = 0) {
    var width = window_get_width(), height = window_get_height(), calm = (NovaWindow_Calm() & 1) != 0;
    NovaUI_Begin(width / 2, height / 2, min(width / 400, height / 300));
    NovaLoading_DrawLight(0, 0, calm ? 1 : 0.75 + 0.25 * cos(get_timer() * 2 * pi / 2800000), says);
    NovaLoading_DrawWord(0, 0, says, says > 0 ? "preparing" : "");
    NovaUI_End();
}

// Over whatever there is: the player has chosen another look of the rooms in the options, and the program gets that ready first. The game stands still
function NovaLoading_Over() {
    var width = window_get_width(), height = window_get_height(), calm = (NovaWindow_Calm() & 1) != 0;
    NovaUI_Begin(width / 2, height / 2, min(width / 400, height / 300));
    draw_set_color(c_black);
    draw_set_alpha(0.76);
    draw_rectangle(-width, -height, width, height, false);
    draw_set_alpha(1);
    draw_set_color(c_white);
    NovaLoading_DrawLight(0, 0, calm ? 1 : 0.75 + 0.25 * cos(get_timer() * 2 * pi / 2800000), 1);
    NovaLoading_DrawWord(0, 0, 1, "view");
    NovaUI_End();
}

// How long the line is, from 0 to 1, how much of it and its track is there, and when it was last seen
global.NovaLoading_Line = {part: 0, there: 0, at: 0, began: get_timer()};

// Once for every picture. The program counts in jumps (beyond_loaded), and the line follows softly, just as fast where a driver holds the pictures up. It only
// goes back where something else is waited for. The page of the program has none, so it comes softly even if the word is there already
function NovaLoading_Follow(says) {
    var line = global.NovaLoading_Line, loaded = beyond_loaded(), now = get_timer(), steps = line.there > 0 ? clamp((now - line.at) / 16667, 1, 30) : 1;
    if (line.there <= 0) line.part = 0;
    line.at = now;
    line.part = lerp(loaded, min(line.part, loaded), power(loaded < 1 ? 0.92 : 0.75, steps));
    line.there = min(says, line.there + steps / 30);
    return line;
}

// It still waits in the first steps of the title, until the spark comes out of it. `says` from 0 to 1 is how much of the word is there, and with that the line,
// which gets this long to both sides
function NovaLoading_DrawLight(x, y, alpha, says = 0, long = 72) {
    var grown = 0;
    if (says > 0) {
        var line = NovaLoading_Follow(says), wide = long * line.there;
        grown = wide * line.part;
        NovaUI_DrawLight(x - wide, y - 0.4, 2 * wide, 0.8, 0, 0.45, NovaQuiet, NovaQuiet, 0, 0.30 * line.there);
    }
    NovaUI_DrawLight(x - 3 - grown, y - 3, 6 + 2 * grown, 6, 0, grown > 0 ? 0.7 : 0, NovaGold, NovaGold, 0.6, alpha);
    if (grown > 8 && global.NovaLoading_Line.part < 0.995 && (NovaWindow_Calm() & 1) == 0) {
        var cycle = frac(get_timer() / 2400000);
        var sweep = 3 + grown * cycle;
        var reach = min(14, grown * 0.28);
        var glint = sin(cycle * pi) * 0.45 * alpha;
        NovaUI_DrawLight(x + sweep - reach * 0.5, y - 0.9, reach, 1.8, 0, 0.9, NovaCream, NovaGold, 0.5, glint);
        NovaUI_DrawLight(x - sweep - reach * 0.5, y - 0.9, reach, 1.8, 0, 0.9, NovaCream, NovaGold, 0.5, glint);
    }
}
function NovaLoading_DrawWord(x, y, alpha, kind = "") {
    if (alpha <= 0) return;
    var longStart = room == Room_Title && get_timer() - global.NovaLoading_Line.began >= 2000000;
    if (kind == "" && !longStart) {
        var waitWord = Say("start.wait");
        NovaUI_Text(x, y + 14, waitWord, NovaUI_Fitting(waitWord, 350, 0.95), NovaQuiet, 0.5, 0.8 * alpha);
        return;
    }
    var state = beyond_loaded_state();
    var pct = clamp(round(max(state.part, global.NovaLoading_Line.part) * 100), 0, 99);
    var done = round(state.done), total = round(state.total);
    var headline = "";
    if (total > 0) {
        if (kind == "view") headline = Say("start.preparing.view_progress", {percent: pct, done: min(done, total), all: total});
        else if (state.stage == "warming") headline = Say("start.preparing.warming", {percent: pct, done: min(done, total), all: total});
        else headline = Say("start.preparing.progress", {percent: pct, done: min(done, total), all: total});
    } else {
        headline = kind == "view" ? Say("start.preparing.view") : Say("start.preparing");
    }
    var help = kind == "view" ? Say("start.preparing.view.help") : Say("start.prepares.help");
    NovaUI_Text(x, y + 14, headline, NovaUI_Fitting(headline, 350, 0.95), NovaCream, 0.5, 0.92 * alpha);
    if (total > 0) NovaUI_Text(x, y + 29, help, NovaUI_Fitting(help, 350, 0.85), NovaQuiet, 0.5, 0.78 * alpha);
}
