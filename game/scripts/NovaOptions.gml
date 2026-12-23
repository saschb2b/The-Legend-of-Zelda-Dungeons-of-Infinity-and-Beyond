// The options, the same pages in the main menu and in the pause menu.

global.NovaSquarePixels = false;
global.NovaIntegerScale = false;
global.NovaHDView = true;
global.NovaHDQuality = 0;  // chosen by the program, or 1 to 3
global.NovaHDBlur = 5;

// The settings of this device. A player's own are in their Prefs and under [Assist].
function NovaOptions_Load() {
    ini_open("options.ini");
    global.NovaVibration = clamp(round(ini_read_real("Audio", "Vibration", 5)), 0, 10);
    global.NovaSquarePixels = ini_read_real("Display", "SquarePixels", 0) == 1;
    global.NovaIntegerScale = ini_read_real("Display", "IntegerScale", 0) == 1;
    global.NovaHDView = ini_read_real("Display", "HD2D", 1) == 1;
    global.NovaHDQuality = clamp(round(ini_read_real("Display", "HD2DQuality", 0)), 0, 3);
    global.NovaHDBlur = clamp(round(ini_read_real("Display", "HD2DBlur", 5)), 0, 10);
    ini_close();
}

// What a row shows for each of its values
function NovaOption_Names(info) {
    return info.kind == "toggle" ? ["Off", "On"] : info.names;
}

// The value after `value`, or before it with a `step` of -1
function NovaOption_Next(info, value, step) {
    if (info.kind == "volume") return clamp(value + step, 0, 10);
    var count = array_length(NovaOption_Names(info));
    return (value + step + count) mod count;
}

function NovaOption_Write(section, key, value) {
    ini_open("options.ini");
    ini_write_real(section, key, value);
    ini_close();
}

// context: "title" or "pause". origin: "options", or "controls" when the pause menu opened the buttons directly.
// page: "list", "device" (changing buttons) or "confirm" (a question over one of these)
function NovaOptions_State(context) {
    var tabs = ["Game", "Display", "Audio", "Controls", "Assist"];
    if (context == "title") array_push(tabs, "About");
    return {context: context, origin: "options", tabs: tabs, tab: 0, focus: 0, memory: array_create(array_length(tabs), 0),
        page: "list", confirm: "", confirm_focus: 0,
        device: Input_Index.Gamepad, bind_focus: 1, bind_scroll: 0, capture: false, notice: "", notice_time: 0};
}

// The rows of a tab. Those that would change nothing at the moment are left out, unless `all` is true
function NovaOption_Rows(tab, all = false) {
    switch (tab) {
        case "Game": return ["item_messages", "skip_title"];
        case "Display":
            var rows = ["hd2d"];
            if (global.NovaHDView || all) array_push(rows, "hd2d_quality", "hd2d_blur");
            if (!global.NovaHDView || all) array_push(rows, "crt");
            array_push(rows, "square_pixels", "integer_scale", "gore");
            return rows;
        case "Audio": return ["music", "sfx", "vibration"];
        case "Controls": return ["gamepad", "keyboard"];
        case "Assist": return ["assist_hearts", "assist_rupees"];
        case "About": return ["updates", "credits"];
    }
    return [];
}

// kind: "toggle", "choice" between `names`, "volume" from 0 to 10, or "link" to another page
function NovaOption_Info(row) {
    switch (row) {
        case "item_messages": return {label: "Item messages", kind: "toggle", fallback: 1, help: "Show a message when you pick up an item."};
        case "skip_title": return {label: "Skip title intro", kind: "toggle", fallback: 1, help: "Press Start or confirm to skip the opening title animation."};
        case "hd2d": return {label: "HD-2D view", kind: "toggle", fallback: 1, help: "Raised rooms under a tilted camera, with upright figures, light and shadows. Off shows the flat picture of the original."};
        case "hd2d_quality": return {label: "HD-2D quality", kind: "choice", names: ["Automatic", "Low", "Medium", "High"], fallback: 0, help: "How much light and shadow the HD-2D view has. Automatic fits it to your device. Low needs the least power."};
        case "hd2d_blur": return {label: "HD-2D blur", kind: "volume", fallback: 5, help: "How far the near and far ends of a room blur in the HD-2D view. Set to zero to keep all of it sharp."};
        case "crt": return {label: "CRT effect", kind: "toggle", fallback: 0, help: "Scanlines, a phosphor grille and soft bloom on the playfield. The HUD stays sharp. Saved for this player."};
        case "square_pixels": return {label: "Square pixels", kind: "toggle", fallback: 0, help: "Show game pixels square instead of the slightly wide SNES shape. Narrows the playfield."};
        case "integer_scale": return {label: "Integer scaling", kind: "toggle", fallback: 0, help: "Scale the playfield by whole numbers so all pixel rows match. Adds wider borders."};
        case "gore": return {label: "Blood and remains", kind: "toggle", fallback: 1, help: "Show blood and remains in dungeons. Takes effect on the next floor."};
        case "music": return {label: "Music", kind: "volume", fallback: 7, help: "Volume of the background music."};
        case "sfx": return {label: "Sound effects", kind: "volume", fallback: 10, help: "Volume of combat, item and menu sounds."};
        case "vibration": return {label: "Vibration", kind: "volume", fallback: 5, help: "Feel hits, shield blocks and big rewards. Set to zero to turn off."};
        case "gamepad": return {label: "Gamepad", kind: "link", fallback: 0, help: "Remap controller buttons. Saved for this player."};
        case "keyboard": return {label: "Keyboard", kind: "link", fallback: 0, help: "Remap keyboard keys. Saved for this player."};
        case "assist_hearts": return {label: "Infinite hearts", kind: "toggle", fallback: 0, help: "Hearts never drop, so you cannot be defeated. Hits still knock you back. Saved for this player."};
        case "assist_rupees": return {label: "Infinite rupees", kind: "toggle", fallback: 0, help: "Your wallet stays full. Turning this off keeps the rupees. Saved for this player."};
        case "updates": return {label: "Updates", kind: "link", fallback: 0, help: "Check for a newer version and read what changed."};
        case "credits": return {label: "Credits", kind: "link", fallback: 0, help: "The people behind Dungeons of Infinity."};
    }
}

function NovaOption_Get(row) {
    var prefs = global.Users[global.UserIndex].Prefs;
    switch (row) {
        case "item_messages": return prefs[Pref.ItemMsg] ? 1 : 0;
        case "skip_title": return global.CanSkipTitle ? 1 : 0;
        case "crt": return prefs[Pref.CRT] ? 1 : 0;
        case "gore": return global.Gore ? 1 : 0;
        case "hd2d": return global.NovaHDView ? 1 : 0;
        case "hd2d_quality": return global.NovaHDQuality;
        case "hd2d_blur": return global.NovaHDBlur;
        case "square_pixels": return global.NovaSquarePixels ? 1 : 0;
        case "integer_scale": return global.NovaIntegerScale ? 1 : 0;
        // Muted music keeps its volume for later
        case "music": return prefs[Pref.Music] ? round(global.MusicVol * 10) : 0;
        case "sfx": return prefs[Pref.SFX] ? round(global.SFXVol * 10) : 0;
        case "vibration": return global.NovaVibration;
        case "assist_hearts": return NovaAssist_On(NovaAssist.Hearts) ? 1 : 0;
        case "assist_rupees": return NovaAssist_On(NovaAssist.Rupees) ? 1 : 0;
    }
    return 0;
}

function NovaOption_Set(row, value) {
    var prefs = global.Users[global.UserIndex].Prefs;
    switch (row) {
        case "item_messages": prefs[Pref.ItemMsg] = value == 1; break;
        case "crt": prefs[Pref.CRT] = value == 1; break;
        case "skip_title":
            global.CanSkipTitle = value == 1;
            NovaOption_Write("Preferences", "CanSkipTitle", value);
            break;
        case "gore":
            global.Gore = value == 1;
            NovaOption_Write("Preferences", "Gore", value);
            break;
        case "hd2d":
            global.NovaHDView = value == 1;
            NovaOption_Write("Display", "HD2D", value);
            break;
        case "hd2d_quality":
            global.NovaHDQuality = value;
            NovaOption_Write("Display", "HD2DQuality", value);
            break;
        case "hd2d_blur":
            global.NovaHDBlur = value;
            NovaOption_Write("Display", "HD2DBlur", value);
            break;
        case "square_pixels":
            global.NovaSquarePixels = value == 1;
            NovaOption_Write("Display", "SquarePixels", value);
            break;
        case "integer_scale":
            global.NovaIntegerScale = value == 1;
            NovaOption_Write("Display", "IntegerScale", value);
            break;
        case "music":
            prefs[Pref.Music] = value > 0;
            if (value > 0) {
                global.MusicVol = value / 10;
                NovaOption_Write("Audio", "MusicVol", global.MusicVol);
            }
            User_UpdateMusicSFX();
            break;
        case "sfx":
            prefs[Pref.SFX] = value > 0;
            if (value > 0) {
                global.SFXVol = value / 10;
                NovaOption_Write("Audio", "SFXVol", global.SFXVol);
            }
            User_UpdateMusicSFX();
            break;
        case "vibration":
            NovaPulseStop();
            global.NovaVibration = value;
            NovaOption_Write("Audio", "Vibration", value);
            break;
        case "assist_hearts": NovaAssist_Set(NovaAssist.Hearts, value == 1); break;
        case "assist_rupees": NovaAssist_Set(NovaAssist.Rupees, value == 1); break;
    }
}

// Opens the question whether to restore the defaults of the open tab ("tab") or of the open device ("device")
function NovaOptions_Ask(state, about) {
    state.confirm = about;
    state.confirm_focus = 0;
    state.page = "confirm";
    audio_play_sound(Sound_TextDone, 1, false);
    input_clear_momentary(true);
}

function NovaOptions_Reset(state) {
    if (state.confirm == "device") {
        NovaRemap_Reset(state.device);
        NovaRemap_Notice(state, "Every action uses its default again.");
        return;
    }
    var tab = state.tabs[state.tab];
    if (tab == "Controls") {
        NovaRemap_Reset(Input_Index.Gamepad);
        NovaRemap_Reset(Input_Index.Keyboard);
        return;
    }
    var rows = NovaOption_Rows(tab, true);
    for (var i = 0; i < array_length(rows); i++) NovaOption_Set(rows[i], NovaOption_Info(rows[i]).fallback);
    User_Save();
}

function NovaOptions_OpenDevice(state, device) {
    state.device = device;
    state.page = "device";
    state.bind_focus = 1;
    state.bind_scroll = 0;
    state.notice = "";
}

// Answers "close" when the player leaves the options, the name of a row that opens a page of the main menu, or ""
function NovaOptions_Step(state, close) {
    var confirm = NovaConfirmPressed();
    var vertical = input_check_pressed("down") - input_check_pressed("up");
    var horizontal = input_check_pressed("right") - input_check_pressed("left");
    var defaults = input_check_pressed("item");

    if (state.page == "confirm") {
        var answer = NovaMenu_DialogStep(state.confirm_focus, close);
        state.confirm_focus = answer.focus;
        if (answer.result == "confirm") NovaOptions_Reset(state);
        if (answer.result != "") state.page = state.confirm == "device" ? "device" : "list";
        return "";
    }
    if (state.page == "device") {
        if (!NovaRemap_Step(state, close, confirm, vertical, defaults)) return "";
        state.page = "list";
        return state.origin == "controls" ? "close" : "";
    }
    if (close) {
        audio_play_sound(Sound_Throw, 1, false);
        input_clear_momentary(true);
        return "close";
    }

    var tab_delta = input_check_pressed("nova_bag_next") - input_check_pressed("nova_bag_previous");
    if (tab_delta != 0) {
        var tabs = array_length(state.tabs);
        state.memory[state.tab] = state.focus;
        state.tab = (state.tab + tab_delta + tabs) mod tabs;
        state.focus = state.memory[state.tab];
        audio_play_sound(Sound_Text, 1, false);
        return "";
    }
    var rows = NovaOption_Rows(state.tabs[state.tab]);
    var count = array_length(rows);
    if (vertical != 0) {
        state.focus = (state.focus + vertical + count) mod count;
        audio_play_sound(Sound_Text, 1, false);
    }
    var row = rows[state.focus];
    var info = NovaOption_Info(row);
    if (horizontal != 0 && info.kind != "link") {
        var value = NovaOption_Get(row);
        var next = NovaOption_Next(info, value, horizontal);
        if (next != value) {
            NovaOption_Set(row, next);
            if (row == "vibration") NovaPulse(0.65, 0.35);
        }
        // With the new volume, so the player hears it
        audio_play_sound(Sound_Text, 1, false);
    }
    if (defaults && state.tabs[state.tab] != "About") {
        NovaOptions_Ask(state, "tab");
        return "";
    }
    if (!confirm) return "";

    audio_play_sound(Sound_TextDone, 1, false);
    input_clear_momentary(true);
    if (info.kind == "toggle" || info.kind == "choice") NovaOption_Set(row, NovaOption_Next(info, NovaOption_Get(row), 1));
    else if (row == "gamepad") NovaOptions_OpenDevice(state, Input_Index.Gamepad);
    else if (row == "keyboard") NovaOptions_OpenDevice(state, Input_Index.Keyboard);
    else if (info.kind == "link") return row;
    return "";
}

function NovaOptions_Layout() {
    return {tabs_y: 21, tabs_left: 72, tabs_right: 328, rule_y: 42, rows_y: 56, row_height: 28,
        label_x: 60, value_center: 285, arrow_left: 236, arrow_right: 334, bar_x: 246, bar_segment: 8};
}

// Long tabs move their rows closer together to stay above the help
function NovaOptions_RowHeight(count) {
    var layout = NovaOptions_Layout();
    return min(layout.row_height, floor((NovaMenu_Layout().rule_y - layout.rows_y) / max(1, count)));
}

function NovaOptions_Trail(state) {
    if (state.page == "device" || (state.page == "confirm" && state.confirm == "device"))
        return [state.origin == "controls" ? "Paused" : "Options", "Controls", state.device == Input_Index.Gamepad ? "Gamepad" : "Keyboard"];
    return state.context == "pause" ? ["Paused", "Options"] : ["Options"];
}

function NovaOptions_Footer(state) {
    var prompts = [];
    if (state.page == "list") {
        var tab = state.tabs[state.tab];
        var info = NovaOption_Info(NovaOption_Rows(tab)[state.focus]);
        if (info.kind != "link") array_push(prompts, NovaHint_Change());
        if (tab != "About") array_push(prompts, {binding: NovaBinding("item"), label: "Defaults"});
        if (info.kind == "link") array_push(prompts, NovaHint_Select());
        return NovaMenu_FooterRow(prompts, state.context == "title" ? "Close" : "Back");
    }
    if (state.page == "device") {
        if (state.capture) {
            var layout = NovaMenu_Layout();
            draw_set_font(global.MenuFont_Innactive);
            return NovaHintRow([{binding: NovaBinding("menu_access"), label: "Cancel"}], layout.footer_right, layout.footer_y, 0.75, 0.75, 16, 12, layout.footer_right - layout.footer_left);
        }
        var item = NovaRemap_Items(state.device)[state.bind_focus];
        if (item.kind == "action" && NovaRemap_Changed(item.verb, state.device)) array_push(prompts, {binding: NovaBinding("item"), label: "Reset"});
        array_push(prompts, NovaHint_Select(item.kind == "reset" ? "Select" : "Remap"));
    } else array_push(prompts, NovaHint_Select());
    return NovaMenu_FooterRow(prompts, "Back");
}

function NovaOptions_Tabs(state) {
    var layout = NovaOptions_Layout();
    var tabs = [];
    var total = 0;
    for (var i = 0; i < array_length(state.tabs); i++) {
        array_push(tabs, {label: state.tabs[i], x: 0, width: NovaMenu_TextWidth(state.tabs[i]) * 0.75});
        total += tabs[i].width;
    }
    var gap = (layout.tabs_right - layout.tabs_left - total) / max(1, array_length(tabs) - 1);
    var cursor = layout.tabs_left;
    for (var i = 0; i < array_length(tabs); i++) {
        tabs[i].x = cursor;
        cursor += tabs[i].width + gap;
    }
    return tabs;
}

// The names of the tabs stay where they are on pages inside a tab, only the list below them changes.
// The challenges of a new adventure have tabs as well: `state` needs tabs, tab and page.
function NovaOptions_DrawTabs(state) {
    var layout = NovaOptions_Layout();
    var tabs = NovaOptions_Tabs(state);
    var browsing = state.page == "list";
    for (var i = 0; i < array_length(tabs); i++) {
        var active = i == state.tab;
        draw_set_alpha(active ? 1 : (browsing ? 0.6 : 0.3));
        NovaMenu_Text(tabs[i].label, tabs[i].x, layout.tabs_y, active, 0.75);
        if (active) draw_rectangle(tabs[i].x, layout.tabs_y + 13, tabs[i].x + tabs[i].width - 1, layout.tabs_y + 14, false);
    }
    draw_set_alpha(1);
    if (browsing) NovaMenu_Pager(44, 340, layout.tabs_y + 6);
    NovaMenu_Rule(layout.rule_y);
}

function NovaOptions_DrawList(state) {
    var layout = NovaOptions_Layout();
    var tab = state.tabs[state.tab];
    var rows = NovaOption_Rows(tab);
    var row_height = NovaOptions_RowHeight(array_length(rows));
    for (var i = 0; i < array_length(rows); i++) {
        var info = NovaOption_Info(rows[i]);
        var py = layout.rows_y + i * row_height;
        var cy = py + 7;
        var focused = i == state.focus;
        NovaMenu_Text(info.label, layout.label_x, py, focused, 0.9);
        if (focused && state.page == "list") NovaMenu_Selector(layout.label_x - 22, py);
        if (info.kind == "toggle" || info.kind == "choice") {
            var shown = NovaOption_Get(rows[i]);
            draw_set_alpha(shown > 0 || info.kind == "choice" || focused ? 1 : 0.6);
            NovaMenu_Text(NovaOption_Names(info)[shown], layout.value_center, py + 1, focused, 0.85, fa_center);
        } else if (info.kind == "volume") {
            var value = NovaOption_Get(rows[i]);
            for (var s = 0; s < 10; s++) {
                var sx = layout.bar_x + s * layout.bar_segment;
                draw_set_alpha(s < value ? 1 : 0.22);
                draw_rectangle(sx, cy - 4, sx + layout.bar_segment - 3, cy + 4, false);
            }
            draw_set_alpha(focused ? 1 : 0.7);
            NovaMenu_Text(string(value), 356, py + 1, false, 0.75, fa_right);
        }
        draw_set_alpha(focused ? 1 : 0.7);
        if (rows[i] == "updates") NovaMenu_Text(global.NovaVersion, layout.value_center, py + 1, false, 0.85, fa_center);
        if (rows[i] == "gamepad" || rows[i] == "keyboard") {
            var custom = NovaRemap_Custom(rows[i] == "gamepad" ? Input_Index.Gamepad : Input_Index.Keyboard);
            NovaMenu_Text(custom ? "Custom" : "Default", layout.value_center, py + 1, false, 0.85, fa_center, custom ? NovaGold : c_white);
        }
        draw_set_alpha(focused ? 1 : 0.45);
        if (info.kind == "link") NovaMenu_Arrow(layout.arrow_right, cy, 1);
        else if (focused) {
            NovaMenu_Arrow(layout.arrow_left, cy, -1);
            NovaMenu_Arrow(layout.arrow_right, cy, 1);
        }
        draw_set_alpha(1);
    }
    if (tab == "About") {
        draw_set_alpha(0.6);
        NovaMenu_Text("Based on Dungeons of Infinity " + VERSION + " by Justin Bohemier", layout.label_x, layout.rows_y + array_length(rows) * row_height + 8, false, 0.7);
        draw_set_alpha(1);
    }
    NovaMenu_Help(NovaOption_Info(rows[state.focus]).help);
}

function NovaOptions_DrawQuestion(state) {
    var subject, detail;
    if (state.confirm == "device") {
        subject = state.device == Input_Index.Gamepad ? "gamepad controls" : "keyboard controls";
        detail = "Your custom mapping will be replaced.";
    } else if (state.tabs[state.tab] == "Controls") {
        subject = "controls";
        detail = "Gamepad and keyboard mappings are both replaced.";
    } else {
        subject = string_lower(state.tabs[state.tab]) + " settings";
        detail = "Other tabs keep their settings.";
    }
    NovaMenu_Dialog("Restore default " + subject + "?", detail, state.confirm_focus);
}

function NovaOptions_Draw(state) {
    NovaMenu_Frame(NovaOptions_Trail(state));
    NovaOptions_DrawTabs(state);
    if (state.page == "device" || (state.page == "confirm" && state.confirm == "device")) NovaRemap_Draw(state);
    else NovaOptions_DrawList(state);
    if (state.page == "confirm") NovaOptions_DrawQuestion(state);
    NovaMenu_Footer(NovaOptions_Footer(state));
}
