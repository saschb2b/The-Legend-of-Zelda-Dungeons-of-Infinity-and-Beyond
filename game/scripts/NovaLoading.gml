// While the game loads: the dark in which the title begins, and at the place of its first spark a small light that waits.
// One picture stands there for the whole time, so nothing moves.

function NovaLoading_Draw() {
    display_set_gui_maximise();
    var width = display_get_gui_width();
    var height = display_get_gui_height();
    NovaUI_Begin(width / 2, height / 2, min(width / 400, height / 300));
    NovaLoading_DrawLight(0, 0, 1);
    NovaLoading_DrawWord(0, 0, 1);
    NovaUI_End();
}

// It still waits in the first steps of the title, until the spark comes out of it
function NovaLoading_DrawLight(x, y, alpha) { NovaUI_DrawLight(x - 3, y - 3, 6, 6, 0, 0, NovaGold, NovaGold, 0.6, alpha); }
function NovaLoading_DrawWord(x, y, alpha) { if (alpha > 0) NovaUI_Text(x, y + 14, "Loading", 0.95, NovaQuiet, 0.5, 0.8 * alpha); }
