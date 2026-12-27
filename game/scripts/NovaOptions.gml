// The options, the same pages in the main menu and in the pause menu.

global.NovaSquarePixels = false;
global.NovaIntegerScale = false;
global.NovaHDView = true;
global.NovaHDQuality = 0;  // chosen by the program, or 1 to 4
global.NovaHDBlur = 5;
global.NovaAppList = true;  // the program puts the game into the list of apps, where it can

// The settings of this device. A player's own are in their Prefs and under [Assist].
function NovaOptions_Load() {
    ini_open("options.ini");
    global.NovaVibration = clamp(round(ini_read_real("Audio", "Vibration", 5)), 0, 10);
    global.NovaSquarePixels = ini_read_real("Display", "SquarePixels", 0) == 1;
    global.NovaIntegerScale = ini_read_real("Display", "IntegerScale", 0) == 1;
    global.NovaHDView = ini_read_real("Display", "HD2D", 1) == 1;
    global.NovaHDQuality = clamp(round(ini_read_real("Display", "HD2DQuality", 0)), 0, 4);
    global.NovaHDBlur = clamp(round(ini_read_real("Display", "HD2DBlur", 5)), 0, 10);
    global.NovaFullScreen = ini_read_real("Display", "FullScreen", 1) == 1;
    NovaSmooth_Load();
    NovaHDR_Load();
    NovaPace_Set(clamp(round(ini_read_real("Display", "FrameRate", 0)), 0, 2));
    global.NovaButtonPictures = clamp(round(ini_read_real("Controls", "ButtonPictures", 0)), 0, NovaPadFamily.Steam);
    NovaTouch_Load();
    global.NovaAppList = ini_read_real("Preferences", "AppList", 1) == 1;
    global.NovaLantern = ini_read_real("Preferences", "Lantern", 1) == 1;
    NovaStatistics_Load();
    NovaSeasons_Start();
    NovaFirst_Load();
    ini_close();
    NovaButtons_Apply();
}

// ---- The full screen, on computers

global.NovaFullScreen = true;
global.NovaFullScreenTime = -10000;

// The program begins on the full screen, or in a window if its own option says so. The player's choice only changes the first
function NovaFullScreen_Start() {
    if (NovaWindow_Choice() && !global.NovaFullScreen) window_set_fullscreen(false);
    global.NovaFullScreen = window_get_fullscreen();
}

// In every step: F11 and ALT+ENTER change it anywhere, and this keeps what they did
function NovaFullScreen_Follow() {
    var full = window_get_fullscreen();
    if (full == global.NovaFullScreen) return;
    global.NovaFullScreen = full;
    global.NovaFullScreenTime = current_time;
    NovaOption_Write("Display", "FullScreen", full ? 1 : 0);
}

// The window may lose the focus for a moment while it changes. That is no reason to pause
function NovaFullScreen_Changing() { return current_time - global.NovaFullScreenTime < 1000; }

// What a row shows for each of its values
function NovaOption_Names(info) {
    return info.kind == "toggle" ? ["Off", "On"] : info.names;
}

// The last value of a bar, the one that lies there on it, 0 to 1, and the words for one
function NovaOption_Last(info) { return info[$ "last"] ?? 10; }
function NovaOption_At(info, part) { return clamp(round(part * NovaOption_Last(info)), 0, NovaOption_Last(info)); }
function NovaOption_Says(info, value) { return info[$ "first"] == undefined ? string(value) : string(info.first + value * info.step) + "%"; }

// The value after `value`, or before it with a `step` of -1
function NovaOption_Next(info, value, step) {
    if (info.kind == "volume") return clamp(value + step, 0, NovaOption_Last(info));
    var count = array_length(NovaOption_Names(info));
    return (value + step + count) mod count;
}

function NovaOption_Write(section, key, value) {
    ini_open("options.ini");
    ini_write_real(section, key, value);
    ini_close();
}

function NovaOption_Forget(section, key) {
    ini_open("options.ini");
    ini_key_delete(section, key);
    ini_close();
}

// context: "title" or "pause". origin: "options", or "controls" when the pause menu opened the buttons directly.
// page: "list", "device" (changing buttons), "statistics" (NovaStatistics.gml) or "confirm" (a question over one of the first two)
function NovaOptions_State(context) {
    var tabs = ["Game", "Display", "Audio", "Controls", "Assist"];
    if (context == "title") array_push(tabs, "About");
    return {context: context, origin: "options", tabs: tabs, tab: 0, focus: 0, memory: array_create(array_length(tabs), 0),
        page: "list", list: NovaList_New(), confirm: "", confirm_focus: 0,
        device: Input_Index.Gamepad, bind_focus: 1, bind_key: 0, bind_list: NovaList_New(), capture: false, chosen: false, notice: "", notice_time: 0, statistics: undefined};
}

// The rows of a tab. Those that would change nothing at the moment are left out, unless `complete` is true. `title`: also those that leave the game
function NovaOption_Rows(tab, complete = false, title = false) {
    switch (tab) {
        case "Game":
            var rows = ["item_messages", "skip_title", "seasons", "lantern"];
            if (beyond_app_list()) array_push(rows, "app_list");
            if (beyond_statistics()) array_push(rows, "statistics");
            return rows;
        case "Display":
            var rows = ["hd2d"];
            if (global.NovaHDView || complete) array_push(rows, "hd2d_quality", "hd2d_blur");
            if (!global.NovaHDView || complete) array_push(rows, "crt");
            array_push(rows, "square_pixels", "integer_scale", "gore");
            if (NovaWindow_Choice()) array_push(rows, "full_screen");
            rows = array_concat(rows, NovaSmooth_Rows(complete), NovaHDR_Rows(complete));
            array_push(rows, "frame_rate");
            if (title) array_push(rows, "benchmark");
            return rows;
        case "Audio": return ["music", "sfx", "vibration"];
        case "Controls":
            var rows = ["gamepad", "keyboard", "button_layout", "button_pictures"];
            return NovaTouch_There() || complete ? array_concat(["touch_way", "touch_size", "touch_clear"], rows) : rows;
        case "Assist": return ["assist_hearts", "assist_rupees"];
        case "About": return ["updates", "credits"];
    }
    return [];
}

// Those of the open tab
function NovaOptions_Rows(state) { return NovaOption_Rows(state.tabs[state.tab], false, state.context == "title"); }

// kind: "toggle", "choice" between `names`, "volume" for a bar from 0 to 10, or "link" to another page. A bar can end at another number (`last`), say
// something else than that (`first`, `step`), and leave more room for it (`space`)
function NovaOption_Info(row) {
    switch (row) {
        case "item_messages": return {label: "Item messages", kind: "toggle", fallback: 1, help: "Show a message when you pick up an item."};
        case "skip_title": return {label: "Skip title intro", kind: "toggle", fallback: 1, help: "Lets you skip the opening of the title with a press."};
        case "seasons": return {label: "Seasonal look", kind: "toggle", fallback: 1, help: "Snow in the village in winter, fireworks at New Year, and snow globes, parcels and a red cap on 25 December. Takes effect on the next floor."};
        case "lantern": return {label: "Lantern on belt", kind: "toggle", fallback: 1, help: "Link's lantern hangs on his belt while he carries it. His light stays the same either way."};
        case "app_list": return {label: "App list", kind: "toggle", fallback: 1, help: "Show the game among the apps of your desktop."};
        case "statistics": return {label: "Statistics", kind: "link", fallback: 0, help: "Whether the game may send anonymous statistics, and all that is in them."};
        case "hd2d": return {label: "HD-2D view", kind: "toggle", fallback: 1, help: "Raised rooms under a tilted camera, with upright figures, light and shadows. Off shows the flat picture of the original."};
        case "hd2d_quality": return {label: "HD-2D quality", kind: "choice", names: ["Automatic", "Low", "Medium", "High", "Best"], fallback: 0, help: "How much light and shadow the HD-2D view has. Automatic fits it to your device. Low needs the least power, Best is for fast computers."};
        case "hd2d_blur": return {label: "HD-2D blur", kind: "volume", fallback: 5, help: "How much the near and far ends of a room blur in the HD-2D view. Set to zero to keep all of it sharp."};
        case "crt": return {label: "CRT effect", kind: "toggle", fallback: 0, help: "The look of an old television: fine lines, a grille and a soft glow. Hearts and numbers stay sharp. Saved for this player."};
        case "square_pixels": return {label: "Square pixels", kind: "toggle", fallback: 0, help: "Square pixels instead of the slightly wide ones of the SNES. Makes the picture narrower."};
        case "integer_scale": return {label: "Integer scaling", kind: "toggle", fallback: 0, help: "Enlarges the picture by whole numbers only, so that all pixels have the same size. Leaves wider borders."};
        case "gore": return {label: "Blood and remains", kind: "toggle", fallback: 1, help: "Show blood and remains in dungeons. Takes effect on the next floor."};
        case "full_screen": return {label: "Full screen", kind: "toggle", fallback: 1, help: "Fill the whole screen or play in a window. F11 and Alt+Enter switch as well."};
        case "smooth_motion": return {label: "Smooth motion", kind: "choice", names: ["Automatic", "On", "Off"], fallback: 0, help: "All movement is smoother on your fast display, which takes more power, so Automatic only does it while your device is plugged in."};
        case "hdr": return {label: "HDR", kind: "choice", names: ["Automatic", "Off"], fallback: 0, help: "Flames, lamps and lightning are brighter than white. Automatic does that whenever your display is switched to HDR."};
        case "hdr_white": return {label: "HDR brightness", kind: "choice", names: NovaHDR_WhiteNames(), fallback: 0, help: "How bright white is. All that shines goes above it. Automatic takes the brightness of your other games. In a dark room less is easier on the eyes."};
        case "frame_rate": return {label: "Frame rate", kind: "choice", names: ["Off", "On", "Details"], fallback: 0, help: "How many pictures a second the game shows you, in the upper left corner. Details adds the longest wait for one of them, and the quality."};
        case "benchmark": return {label: "Benchmark", kind: "link", fallback: 0, help: "A journey of about a minute through the game that shows how fast it runs on this device."};
        case "music": return {label: "Music", kind: "volume", fallback: 7, help: "Volume of the background music."};
        case "sfx": return {label: "Sound effects", kind: "volume", fallback: 10, help: "Volume of combat, item and menu sounds."};
        case "vibration": return {label: "Vibration", kind: "volume", fallback: 5, help: "Feel hits, shield blocks and big rewards. Set to zero to turn off."};
        case "touch_way": return {label: "Move with", kind: "choice", names: ["D-pad", "Stick"], fallback: 1, help: "The D-pad has its place. The stick is wherever your thumb touches the lower left of the screen."};
        case "touch_size": return {label: "Button size", kind: "volume", first: 80, step: 5, last: 14, space: 28, fallback: -1, help: "How large the buttons under your thumbs are while you play."};
        case "touch_clear": return {label: "Button opacity", kind: "volume", space: 28, fallback: 5, help: "How well you see the buttons on the screen while you play, from hardly there to solid."};
        case "gamepad": return {label: "Controller", kind: "link", fallback: 0, help: NovaPad_Locked() ? NovaPadHelp_Text() : "Remap controller buttons. Saved for this player."};
        case "keyboard": return {label: "Keyboard", kind: "link", fallback: 0, help: "Remap keyboard keys. Saved for this player."};
        case "button_layout": return {label: "Buttons go by", kind: "choice", names: ["Letters", "Places"], fallback: 0, help: "What a button does goes by its letter on your controller, or by its place as on the SNES. Saved for this player."};
        case "button_pictures": return {label: "Button hints", kind: "choice", names: ["Automatic", "Nintendo", "Xbox", "PlayStation", "Steam"], fallback: 0, help: "Whose buttons the hints show. Automatic knows most controllers by itself. Choose one if yours has other letters."};
        case "assist_hearts": return {label: "Infinite hearts", kind: "toggle", fallback: 0, help: "You lose no hearts, so you cannot be defeated. Hits still knock you back. Saved for this player."};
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
        case "seasons": return global.NovaSeasons ? 1 : 0;
        case "lantern": return global.NovaLantern ? 1 : 0;
        case "app_list": return global.NovaAppList ? 1 : 0;
        case "gore": return global.Gore ? 1 : 0;
        case "hd2d": return global.NovaHDView ? 1 : 0;
        case "hd2d_quality": return global.NovaHDQuality;
        case "hd2d_blur": return global.NovaHDBlur;
        case "square_pixels": return global.NovaSquarePixels ? 1 : 0;
        case "integer_scale": return global.NovaIntegerScale ? 1 : 0;
        case "full_screen": return window_get_fullscreen() ? 1 : 0;
        case "smooth_motion": return global.NovaSmooth.wish;
        case "hdr": return global.NovaHDR.wanted ? 0 : 1;
        case "hdr_white": return array_get_index(NovaHDR_Whites(), global.NovaHDR.white);
        case "frame_rate": return global.NovaFrameRate;
        // Muted music keeps its volume for later
        case "music": return prefs[Pref.Music] ? round(global.MusicVol * 10) : 0;
        case "sfx": return prefs[Pref.SFX] ? round(global.SFXVol * 10) : 0;
        case "vibration": return global.NovaVibration;
        case "touch_way": return global.NovaTouchWish.way;
        case "touch_size": return NovaTouch_SizeStep(NovaTouch_Size());
        case "touch_clear": return global.NovaTouchWish.clear;
        case "button_layout": return global.NovaButtonsByPlace ? 1 : 0;
        case "button_pictures": return global.NovaButtonPictures;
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
        case "seasons":
            global.NovaSeasons = value == 1;
            NovaOption_Write("Preferences", "Seasons", value);
            if (!instance_exists(oGame)) NovaSeasons_Apply();
            break;
        case "lantern":
            global.NovaLantern = value == 1;
            NovaOption_Write("Preferences", "Lantern", value);
            break;
        case "app_list":
            global.NovaAppList = value == 1;
            NovaOption_Write("Preferences", "AppList", value);
            beyond_app_list_choose(value == 1);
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
        case "full_screen":
            window_set_fullscreen(value == 1);
            NovaFullScreen_Follow();
            break;
        case "smooth_motion": NovaSmooth_Choose(value); break;
        case "hdr": NovaHDR_Choose(value == 0, global.NovaHDR.white); break;
        case "hdr_white": NovaHDR_Choose(global.NovaHDR.wanted, NovaHDR_Whites()[value]); break;
        case "frame_rate":
            NovaPace_Set(value);
            NovaOption_Write("Display", "FrameRate", value);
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
        case "touch_way": NovaTouch_SetWish("way", value); break;
        case "touch_size": NovaTouch_SetWish("size", value); break;
        case "touch_clear": NovaTouch_SetWish("clear", value); break;
        case "button_layout": NovaButtons_SetByPlace(value == 1); break;
        case "button_pictures": NovaButtons_SetPictures(value); break;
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
    }
    var rows = NovaOption_Rows(tab, true);
    for (var i = 0; i < array_length(rows); i++) {
        var info = NovaOption_Info(rows[i]);
        if (info.kind != "link") NovaOption_Set(rows[i], info.fallback);
    }
    User_Save();
}

function NovaOptions_OpenDevice(state, device) {
    state.device = device;
    state.page = "device";
    state.bind_focus = 1;
    state.bind_key = 0;
    state.notice = "";
    NovaList_Begin(state.bind_list);
}

function NovaOptions_Change(row, value) {
    if (value != NovaOption_Get(row)) {
        NovaOption_Set(row, value);
        if (row == "vibration") NovaPulse(0.65, 0.35);
        NovaOptions_Look(row, 700);
    }
    // With the new volume, so the player hears it
    audio_play_sound(Sound_Text, 1, false);
}

// Whoever changes how the buttons on the glass look wants to see them in the game: for so many milliseconds the page goes out of the way, only that row stays
// (NovaOptions_DrawLooked), and they are as they will be. A finger on the bar asks for it in each picture
global.NovaOptionsLook = {row: "", until: 0, motion: undefined};

function NovaOptions_Look(row, time) {
    if (row != "touch_size" && row != "touch_clear") return;
    var look = global.NovaOptionsLook;
    look.row = row;
    look.until = current_time + time;
    if (look.motion == undefined) look.motion = NovaUI_NewMotion();
}

// How far it is out of the way, 0 to 1
function NovaOptions_Away() { return global.NovaOptionsLook.motion == undefined ? 0 : NovaUI_Ease(global.NovaOptionsLook.motion.part); }

// Answers "close" when the player leaves the options, the name of a row that opens a page of the main menu, or ""
function NovaOptions_Step(state, close) {
    var confirm = NovaConfirmPressed();
    var way = NovaWay();
    var defaults = NovaPage_Pressed("item");

    if (state.page == "confirm") {
        var answer = NovaMenu_DialogStep(state.confirm_focus, close);
        state.confirm_focus = answer.focus;
        if (answer.result == "confirm") NovaOptions_Reset(state);
        if (answer.result != "") state.page = state.confirm == "device" ? "device" : "list";
        return "";
    }
    if (state.page == "statistics") {
        if (NovaStatistics_Step(state.statistics, close)) state.page = "list";
        return "";
    }
    if (state.page == "device") {
        if (!NovaRemap_Step(state, close, confirm, way, defaults)) return "";
        state.page = "list";
        return state.origin == "controls" ? "close" : "";
    }
    if (close) {
        global.NovaOptionsLook = {row: "", until: 0, motion: undefined};
        audio_play_sound(Sound_Throw, 1, false);
        input_clear_momentary(true);
        return "close";
    }

    var tab_delta = NovaPage_Turned();
    if (tab_delta != 0) {
        var tabs = array_length(state.tabs);
        state.memory[state.tab] = state.focus;
        state.tab = (state.tab + tab_delta + tabs) mod tabs;
        state.focus = min(state.memory[state.tab], array_length(NovaOptions_Rows(state)) - 1);
        NovaList_Begin(state.list);
        audio_play_sound(Sound_Text, 1, false);
        return "";
    }
    NovaSmooth_Look();
    NovaHDR_Look();
    var rows = NovaOptions_Rows(state);
    var count = array_length(rows);
    state.focus = min(state.focus, count - 1);
    if (way.y != 0) {
        state.focus = (state.focus + way.y + count) mod count;
        audio_play_sound(Sound_Text, 1, false);
    }
    var row = rows[state.focus];
    var info = NovaOption_Info(row);
    if (way.x != 0 || way.y != 0 || confirm) NovaList_Return(state.list);
    if (way.x != 0 && info.kind != "link") {
        NovaOptions_Change(row, NovaOption_Next(info, NovaOption_Get(row), way.x));
    }
    if (defaults) {
        if (state.tabs[state.tab] == "About") NovaDevice_Copy(state);
        else NovaOptions_Ask(state, "tab");
        return "";
    }
    if (!confirm) return "";

    audio_play_sound(Sound_TextDone, 1, false);
    input_clear_momentary(true);
    if (info.kind == "toggle" || info.kind == "choice") NovaOption_Set(row, NovaOption_Next(info, NovaOption_Get(row), 1));
    else if (row == "gamepad") NovaOptions_OpenDevice(state, Input_Index.Gamepad);
    else if (row == "keyboard") NovaOptions_OpenDevice(state, Input_Index.Keyboard);
    else if (row == "statistics") {
        state.statistics = NovaStatistics_New(false);
        state.page = "statistics";
    } else if (info.kind == "link") return row;
    return "";
}

// On the glass of a phone rows are as high as a finger. Fewer of them have room then, so the list gets all of the height of the page, and the help, which
// has a panel of its own below it otherwise, stands below the picture. There it may be so high: `low`. The same in a high window, whose rows get more room
function NovaOptions_Layout(low = 106) {
    var layout = {tabs_y: 5, list_x: 25, list_y: 28, list_w: 214, list_h: 134, row_x: 33, row_w: 198, picture_x: 247, picture_w: 128, picture_h: 134,
        help_y: 170, help_h: 48, tall: NovaTouch_There() || global.NovaUI.more > 0, value_right: 220, value_center: 184};
    if (!layout.tall) return layout;
    var bottom = NovaMenu_Bottom();
    layout.list_y = 26;
    layout.list_h = bottom - layout.list_y;
    layout.picture_h = layout.list_h - 6 - low;
    layout.help_y = bottom - low;
    layout.help_h = low;
    return layout;
}

function NovaOptions_Trail(state) {
    if (state.page == "device" || (state.page == "confirm" && state.confirm == "device"))
        return [state.origin == "controls" ? "Paused" : "Options", state.device == Input_Index.Gamepad ? "Controller" : "Keyboard"];
    return state.context == "pause" ? ["Paused", "Options"] : ["Options"];
}

function NovaOptions_DrawHints(state) {
    var prompts = [];
    if (state.page == "list") {
        var tab = state.tabs[state.tab];
        var info = NovaOption_Info(NovaOptions_Rows(state)[state.focus]);
        if (tab != "About") array_push(prompts, NovaHint_Item("Defaults"));
        else if (beyond_device().copies) array_push(prompts, NovaHint_Item("Copy"));
        if (info.kind == "link") array_push(prompts, NovaHint_Select());
        NovaMenu_Hints(prompts);
        return;
    }
    if (state.page == "device") {
        if (state.capture) {
            NovaMenu_Hints([{binding: NovaBinding("menu_access"), label: "Cancel"}], "");
            return;
        }
        var item = NovaRemap_Items(state.device)[state.bind_focus];
        if (item.kind == "action" && NovaRemap_Changed(item.verb, state.device)) array_push(prompts, NovaHint_Item("Reset"));
        array_push(prompts, NovaHint_Select(item.kind == "reset" ? "Select" : "Remap"));
    } else array_push(prompts, NovaHint_Select());
    NovaMenu_Hints(prompts);
}

// A switch, with its state in words as well
function NovaOptions_DrawSwitch(right, middle, on, focused) {
    var width = 21;
    var height = 10;
    NovaUI_Glass(NovaGlass.Track, right - width, middle - height / 2, width, height);
    if (on) NovaUI_Fill(right - width + 0.8, middle - height / 2 + 0.8, width - 1.6, height - 1.6, #C89838, 1, 1, 0.1);
    NovaUI_Fill(on ? right - 10 : right - width + 1, middle - height / 2 + 1, 9, height - 2, on ? #FFF4C8 : #8A8098, 1, 1.6, 0.15);
    NovaUI_Text(right - width - 6, middle - 7.5, on ? "On" : "Off", 1, focused ? (on ? NovaGold : c_white) : NovaQuiet, 1);
}

// Where the bar of such a row is, from its left end on. The number stands after it
function NovaOptions_Bar(info) {
    var right = NovaOptions_Layout().value_right;
    return {left: right - 90, width: 90 - (info[$ "space"] ?? 18)};
}

function NovaOptions_DrawSlider(right, middle, info, value, focused) {
    var bar = NovaOptions_Bar(info), part = value / NovaOption_Last(info);
    NovaUI_Bar(bar.left, middle - 2.5, bar.width, 5, part, focused ? NovaGold : #A89060);
    NovaUI_Fill(bar.left - 2 + (bar.width - 2) * part, middle - 5, 6, 10, focused ? #FFF4C8 : NovaQuiet, 1, 1.4, 0.1);
    NovaUI_Text(right, middle - 7.5, NovaOption_Says(info, value), 1, focused ? c_white : NovaQuiet, 1);
}

function NovaOptions_DrawValue(row, info, middle, focused) {
    var layout = NovaOptions_Layout();
    var right = layout.value_right;
    var value = NovaOption_Get(row);
    switch (info.kind) {
        case "toggle": NovaOptions_DrawSwitch(right, middle, value == 1, focused); break;
        case "volume": NovaOptions_DrawSlider(right, middle, info, value, focused); break;
        case "choice":
            NovaUI_Text(layout.value_center, middle - 7.5, info.names[value], 1, focused ? NovaGold : NovaQuiet, 0.5);
            if (focused) NovaMenu_Arrows(layout.value_center - 33, right - 2, middle);
            break;
        case "link":
            var said = "";
            var custom = false;
            if (row == "updates") said = global.NovaVersion;
            if (row == "statistics") said = global.NovaStatistics == true ? "On" : "Off";
            if (row == "gamepad" || row == "keyboard") {
                custom = NovaRemap_Custom(row == "gamepad" ? Input_Index.Gamepad : Input_Index.Keyboard);
                said = custom ? "Custom" : "Default";
            }
            NovaUI_Text(right - 10, middle - 7.5, said, 1, custom || focused ? NovaGold : NovaQuiet, 1);
            NovaMenu_Arrow(right - 2, middle, 1, focused ? 1 : 0.5, focused ? NovaGold : NovaQuiet);
            break;
    }
}

function NovaOptions_DrawList(state) {
    var layout = NovaOptions_Layout();
    // The last tab has something to say about the device, at the foot of the page
    var about = state.tabs[state.tab] == "About";
    var foot_w = layout.tall ? layout.list_w - 28 : 322;
    var device = about ? NovaDevice_Lines(foot_w) : [];
    if (about && !layout.tall) {
        var higher = NovaDevice_Height(device);
        layout.list_h -= higher;
        layout.picture_h -= higher;
        layout.help_y -= higher;
        layout.help_h += higher;
    }
    NovaUI_Panel(layout.list_x, layout.list_y, layout.list_w, layout.list_h);
    NovaOptions_DrawRows(state, layout);
    if (about) {
        var below = layout.list_y + 18 + state.list.total;
        NovaUI_Paragraph(layout.row_x + 7, layout.tall ? below : min(below, layout.list_y + layout.list_h - 31), "Based on Dungeons of Infinity " + VERSION + "\nby Justin Bohemier", 180, 0.9, NovaQuiet, 0, 1, 14);
    }
    var row = NovaOptions_Rows(state)[state.focus];
    NovaUI_Panel(layout.picture_x, layout.list_y, layout.picture_w, layout.picture_h);
    NovaOptions_DrawPicture(state, row, layout.picture_x + 5, layout.list_y + 5, layout.picture_w - 10, layout.picture_h - 10);
    var says = about && NovaRemap_HasNotice(state) ? {label: "This device", help: state.notice} : NovaOption_Info(row);
    if (layout.tall) NovaMenu_HelpBeside(says.label, says.help, layout.picture_x, layout.help_y, layout.picture_w, layout.help_h);
    else NovaMenu_HelpPanel(says.label, says.help, layout.help_y, layout.help_h);
    if (about) NovaDevice_Draw(device, layout.list_x + 14, foot_w, layout.tall ? layout.list_y + layout.list_h : 218);
}

function NovaOptions_DrawRows(state, layout) {
    var ui = global.NovaUI, before = ui.alpha, list = state.list;
    var rows = NovaOptions_Rows(state), count = array_length(rows), height = NovaList_RowHeight(count, layout.list_h - 8);
    NovaList_Move(list, layout.list_x, layout.list_y + 4, layout.list_w, layout.list_h - 8, count * height, state.focus * height, height);
    for (var i = 0; i < count; i++) {
        var py = list.y + i * height - list.shown, seen = NovaList_Seen(list, py, height);
        if (seen <= 0) continue;
        var info = NovaOption_Info(rows[i]);
        ui.alpha = before * seen;
        NovaUI_Row(layout.row_x + 7, py, 100, height, info.label, i == state.focus, "", 1.05);
        NovaOptions_DrawValue(rows[i], info, py + height / 2, i == state.focus);
        ui.alpha = before;
        if (list.hears) NovaTap_Option(state, i, rows[i], py, height);
        else if (info.kind == "volume") NovaTap_Bar(state, list, i, rows[i], py, height);
    }
    NovaList_DrawMore(list, layout.list_x + layout.list_w / 2, 1);
    NovaList_Cursor(list, layout.row_x, state.focus * height + 1, layout.row_w, height - 2, state.page == "list" ? 1 : 0.4);
}

// The row that stays while the page is out of the way, on a small panel in the middle of the picture: no button lies on it there, however large they are, and one
// sees the hero below it or above it. A finger that drags its bar stays where that was
function NovaOptions_DrawLooked(alpha) {
    var ui = global.NovaUI, row = global.NovaOptionsLook.row, info = NovaOption_Info(row), layout = NovaOptions_Layout(), picture = NovaLayout_Stage(), high = 36, part = 0.5;
    if (instance_exists(oLink) && instance_exists(oCamera)) part = oLink.y - oCamera.Y < CAM_H * 0.4 ? 0.68 : 0.32;
    NovaUI_Keep();
    NovaUI_Shrink((picture.x + picture.w / 2 - ui.x) / ui.pixels - layout.row_x - layout.row_w / 2, (picture.y + picture.h * part - ui.y) / ui.pixels - high / 2, 1);
    ui.alpha = alpha;
    NovaUI_Panel(layout.row_x - 3, 0, layout.row_w + 6, high);
    NovaUI_Row(layout.row_x + 7, 0, 100, high, info.label, true, "", 1.05);
    NovaOptions_DrawValue(row, info, high / 2, true);
    NovaUI_End();
}

function NovaOptions_DrawQuestion(state) {
    var subject, detail;
    if (state.confirm == "device") {
        subject = NovaRemap_Noun(state.device) + "s";
        detail = "Your own " + subject + " are replaced.";
    } else if (state.tabs[state.tab] == "Controls") {
        subject = "controls";
        detail = NovaTouch_There() ? "Your own buttons and keys are replaced. Size, opacity and stick are reset, too." : "Your own buttons and keys are both replaced.";
    } else {
        subject = string_lower(state.tabs[state.tab]) + " settings";
        detail = "Other tabs keep their settings.";
    }
    NovaMenu_Dialog("Restore default " + subject + "?", detail, state.confirm_focus);
}

// What is seen of them: another text means another page
function NovaOptions_Shown(state) { return "options " + state.page + string(state.tab) + (state.page == "statistics" ? NovaStatistics_Shown(state.statistics) : ""); }

function NovaOptions_Draw(state, alpha = 1) {
    if (state.page == "statistics") {
        NovaMenu_Appear("statistics", alpha);
        NovaStatistics_Draw(state.statistics);
        return;
    }
    NovaUI_Keep();
    NovaMenu_Grow(NovaMenuList);
    var device = state.page == "device" || (state.page == "confirm" && state.confirm == "device");
    NovaMenu_Appear(device ? "options device" : "options", alpha);
    var look = global.NovaOptionsLook, looks = state.page == "list" && current_time < look.until, whole = global.NovaUI.alpha;
    if (look.motion != undefined && NovaUI_Move(look.motion, looks, 7) <= 0 && !looks) look.motion = undefined;
    NovaTouch_SetUse(NovaTouchUse.Page);
    global.NovaUI.alpha = whole * (1 - NovaOptions_Away());
    NovaMenu_Heading(NovaOptions_Trail(state));
    if (device) NovaRemap_Draw(state);
    else {
        NovaMenu_Tabs(state.tabs, state.tab, NovaOptions_Layout().tabs_y);
        NovaOptions_DrawList(state);
    }
    if (state.page == "confirm") NovaOptions_DrawQuestion(state);
    NovaOptions_DrawHints(state);
    if (look.motion != undefined) NovaOptions_DrawLooked(whole * NovaOptions_Away());
    if (looks) NovaTouch_SetUse(NovaTouchUse.Show);
    NovaUI_End();
}
