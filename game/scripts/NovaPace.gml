// The frame rate in the corner: Options > Display. It belongs to the device and lies over everything, the title, the game, its pages and the black
// in between. The program calls it after every picture and lets it draw right onto the window (world/overlay.h), so no postcard has it.
//
// It has the left end of a strip along the upper edge of the game's picture that nothing else uses. The status of the game, the hints of a phone and
// the headings of pages begin below that, and on a phone that is held across it ends where the button STATUS begins.
//
//   On        how many pictures came to the display in the last second
//   Details   also the longest wait for one of them, the last two seconds as a line, and what is drawn now: the quality and its pixels
//
// The numbers change twice a second. Their digits have cells of one width, so nothing beside them moves. In between it is one picture and that line.

#macro NovaPaceSize 0.65  // no letters over the game are smaller
#macro NovaPaceLeft 14    // the status is as far from the edge
#macro NovaPaceTop 1.8
#macro NovaPaceHigh 7.15  // of a capital
#macro NovaPaceApart 6

global.NovaFrameRate = 0;  // 0 off, 1 on, 2 with details
global.NovaPace = {surface: -1, rate: -1, wait: 0, looks: "", scale: 0, line: 0, line_width: 0};  // what stands there, and how large

function NovaPace_Set(value) {
    global.NovaFrameRate = value;
    beyond_over(value > 0 ? NovaPace_Draw : undefined);
    if (value == 0 && surface_exists(global.NovaPace.surface)) surface_free(global.NovaPace.surface);
}

// Units are those of the game's status (NovaStatus_Scale), in the 4:3 picture that every window has room for, on a phone in the game's part
function NovaPace_Draw() {
    var rate = beyond_frame_rate();
    if (rate < 0) return;
    var pace = global.NovaPace, details = global.NovaFrameRate == 2, part = NovaTouch_Part();
    var width = part[2], height = part[3], high = min(height, width * 3 / 4), fit = high / 224, scale = max(min(fit, 2), fit * 0.75);
    var wait = details ? beyond_longest_frame() : 0, looks = details ? beyond_looks() : "";
    // Between two rooms there is no picture of one
    if (details && global.NovaSmallHD) looks = Say("options.hd2d");
    if (details && looks == "") looks = global.NovaHDView ? pace.looks : Say("options.frame_rate.flat");
    if (rate != pace.rate || wait != pace.wait || looks != pace.looks || scale != pace.scale || !surface_exists(pace.surface)) {
        pace.rate = rate;
        pace.wait = wait;
        pace.looks = looks;
        pace.scale = scale;
        NovaPace_Make(pace, details);
    }
    var full = NovaLayout_IsFull(), lost = full ? NovaWindow_Edges() : [0, 0, 0, 0];
    NovaUI_Begin(full ? part[0] + lost[0] : part[0] + (width - high * 4 / 3) / 2, full ? part[1] + lost[1] : part[1] + (height - high) / 2, scale);
    NovaUI_DrawSurface(pace.surface, 0, 0, 1);
    if (details) {
        draw_set_alpha(0.8);
        beyond_draw_frames(NovaUI_SnapX(pace.line), NovaUI_SnapY(NovaPaceTop), pace.line_width, NovaPaceHigh, NovaCream, NovaKeyWord);
        draw_set_alpha(1);
    }
    NovaUI_End();
}

function NovaPace_Make(pace, details) {
    NovaUI_Init();
    var cell = NovaPace_Cell(NovaPaceSize), right = NovaPaceLeft + 2 * cell;
    if (details) {
        pace.line = right + NovaPace_WaitWidth(cell) + 2 * NovaPaceApart;
        pace.line_width = 120 * max(1, round(pace.scale * 0.5)) / pace.scale;  // whole pixels for each of its places
        right = pace.line + pace.line_width + (pace.looks == "" ? 0 : NovaPaceApart + NovaUI_TextWidth(pace.looks, NovaPaceSize));
    }
    pace.surface = NovaUI_BeginSurface(pace.surface, ceil((right + 9) * pace.scale), ceil(17 * pace.scale), 0, 0, pace.scale);
    NovaUI_Shade(NovaPaceLeft, NovaPaceTop + 1, right - NovaPaceLeft, NovaPaceHigh - 2, 8, 0.42);
    NovaPace_DrawDigits(NovaPaceLeft + 2 * cell, NovaPaceTop, string(pace.rate), cell);
    if (details) {
        NovaPace_DrawWait(NovaPaceLeft + 2 * cell + NovaPaceApart, NovaPaceTop, pace.wait, cell);
        NovaUI_Text(right, NovaPaceTop - 2 * NovaPaceSize, pace.looks, NovaPaceSize, NovaCream, 1);
    }
    NovaUI_EndSurface();
}

// The widest digit
function NovaPace_Cell(size) {
    static widest = 0;
    if (widest == 0) {
        for (var digit = 0; digit < 10; digit++) widest = max(widest, NovaUI_TextWidth(string(digit)));
    }
    return widest * size;
}

// Their right end is at x, y is the upper edge
function NovaPace_DrawDigits(x, y, digits, cell, size = NovaPaceSize, colour = NovaCream) {
    var count = string_length(digits);
    for (var i = 1; i <= count; i++) NovaUI_Text(x - (count - i + 0.5) * cell, y - 2 * size, string_char_at(digits, i), size, colour, 0.5);
}

function NovaPace_WaitWidth(cell, size = NovaPaceSize) { return 3 * cell + NovaUI_TextWidth(" ms", size); }

// "17 ms", or "1.4 s" where somebody had to wait that long
function NovaPace_DrawWait(x, y, wait, cell, size = NovaPaceSize) {
    var is_long = wait >= 999.5;
    if (!is_long) NovaPace_DrawDigits(x + 3 * cell, y, string(round(wait)), cell, size);
    NovaUI_Text(x + NovaPace_WaitWidth(cell, size), y - 2 * size, is_long ? NovaWords_Decimal(wait / 1000) + " s" : " ms", size, NovaCream, 1);
}

// Beside the option: the same in large, over the small room
function NovaPace_DrawSample(x, y, width, height) {
    NovaOptions_DrawModel("frame_rate", x, y, width, height);
    var rate = beyond_frame_rate();
    if (global.NovaFrameRate == 0 || rate < 0) return;
    var details = global.NovaFrameRate == 2, cell = NovaPace_Cell(1), wait_x = x + 8 + 2 * cell + NovaPaceApart;
    NovaUI_Shade(x + 8, y + 9, (details ? wait_x + NovaPace_WaitWidth(cell, 1) : x + 8 + 2 * cell) - x - 8, details ? 26 : 11, 9, 0.5);
    NovaPace_DrawDigits(x + 8 + 2 * cell, y + 9, string(rate), cell, 1);
    if (!details) return;
    NovaPace_DrawWait(wait_x, y + 9, beyond_longest_frame(), cell, 1);
    draw_set_alpha(0.8);
    beyond_draw_frames(NovaUI_SnapX(x + 8), NovaUI_SnapY(y + 26), 120 * max(1, floor(global.NovaUI.pixels * 0.8)) / global.NovaUI.pixels, 9, NovaCream, NovaKeyWord);
    draw_set_alpha(1);
}
