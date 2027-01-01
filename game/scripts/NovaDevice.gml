// What the game runs on and how fast it is: the quiet lines at the foot of Options > About, for a photo or a message to us.
// The program knows all of it (engine/docs/PLATFORMS.md, "What a device says"). We tell it which place a picture shows, so that only
// playing counts and no page, and draw what it says.

#macro NovaDevice_Size 0.8
#macro NovaDevice_Step 11.5 // from one line to the next

// While a picture of the game is drawn
function NovaDevice_ShowPlace() {
    if (!is_struct(global.Level) || NovaBench_Runs()) return;
    var index = global.Level.Index;
    beyond_place((index > 0 ? "Floor " + string(index) + ", " : "") + beyond_in_english(NovaFloor_Name(index)), true); // for the log
}

// A line for what it is and one for how it runs. What belongs together never breaks, so a long name may bring a third one
function NovaDevice_Lines(width) { return NovaDevice_Wrap(beyond_device().lines, width); }

function NovaDevice_Wrap(said, width) {
    if (global.NovaStreamPrivacy) return [Say("options.stream_privacy")];
    var lines = [];
    for (var i = 0; i < array_length(said); i++) {
        var line = "";
        for (var j = 0; j < array_length(said[i]); j++) {
            var longer = line == "" ? said[i][j] : line + "   " + said[i][j];
            if (line == "" || NovaUI_TextWidth(longer, NovaDevice_Size) <= width) line = longer;
            else {
                array_push(lines, line);
                line = said[i][j];
            }
        }
        array_push(lines, line);
    }
    return lines;
}

// So much higher the lower panel has to be for them
function NovaDevice_Height(lines) { return array_length(lines) * NovaDevice_Step - 2; }

// `bottom` is the lower edge of the panel
function NovaDevice_Draw(lines, px, width, bottom) {
    var py = bottom - 7 - array_length(lines) * NovaDevice_Step;
    NovaUI_Fill(px, py - 3, width, 0.5, NovaQuiet, 0.35);
    for (var i = 0; i < array_length(lines); i++) NovaUI_Text(px, py + i * NovaDevice_Step, lines[i], NovaDevice_Size, NovaQuiet);
}

// The same and the log, for a message. If the start before did not end by itself, its log goes with it. `state` is that of the options, whose
// help says it for a moment
function NovaDevice_Copy(state) {
    var device = beyond_device();
    if (!device.copies) return;
    var copied = beyond_copy_device();
    NovaRemap_Notice(state, !copied ? Say("options.device.notice.failed") : (device.log_before ? Say("options.device.notice.with_log") : Say("options.device.notice.copied")));
    audio_play_sound(copied ? Sound_TextDone : Sound_Error, 1, false);
}

