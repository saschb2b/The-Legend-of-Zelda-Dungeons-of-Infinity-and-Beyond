// The options, the same pages in the main menu and in the pause menu.

global.NovaMenuText = NovaLettering.Clear;
global.NovaBetweenRooms = 0;
global.NovaShaking = 10;
global.NovaFlashes = 10;
global.NovaFlickeringFire = true;
global.NovaDarkRooms = 0;
global.NovaDoorLight = true;
global.NovaSquarePixels = false;
global.NovaRunTimer = false;
global.NovaAlwaysSplit = false;
global.NovaShoulder = 0;
global.NovaRotation = -1;  // no choice, 0 automatic, 1 to 4 the direction to keep on Android
global.NovaIntegerScale = false;
global.NovaHDView = true;
global.NovaSlowDriver = false;
global.NovaHDQuality = 0;  // chosen by the program, or 1 to 4
global.NovaHDBlur = 5;
global.NovaExtendedView = 0;  // 0 full, 1 framed, 2 off
global.NovaCheckUpdates = false;
global.NovaInternet = -1; // This device's choice, shared by private invitations and public play. -1 until answered.
global.NovaAppList = true;  // the program puts the game into the list of apps, where it can

// The settings of this device. A player's own are in their Prefs and under [Assist].
function NovaOptions_Load() {
    ini_open("options.ini");
    global.NovaSlowDriver = NovaWindow_SlowDriver();
    NovaFirst_Load();
    // Only the first finding changes the switch. 1 means that nobody had touched it, 2 that somebody had.
    if (global.NovaSlowDriver && ini_read_real("Display", "HD2DSlow", 0) <= 0) {
        ini_write_real("Display", "HD2DSlow", ini_key_exists("Display", "HD2D") ? 2 : 1);
        ini_write_string("Display", "HD2D", "0");
    }
    // The device's first answer does not count as a choice by the player (NovaFirst_HasChosen).
    if (global.NovaFirst) NovaFirst_Calm();
    NovaOptions_ReadDevice();
    NovaStream_Enable(ini_read_real("Preferences", "StreamOverlay", 0) == 1);
    NovaStatistics_Load();
    NovaSeasons_Start();
    ini_close();
    NovaButtons_Apply();
}

// Those of them that no adventure ever notices: how it looks, and what one holds in one's hands. Out of the open file
function NovaOptions_ReadDevice() {
    NovaCustom_Settings();
    var internet = ini_read_real("Together", "Internet", -1);
    global.NovaInternet = internet == 1 || internet == 0 ? internet : -1;
    global.NovaStreamPrivacy = ini_read_real("Privacy", "Streaming", 0) == 1;
    NovaMute_Set(ini_read_real("Audio", "MuteMusic", 0) == 1);
    global.NovaMenuText = ini_read_real("Accessibility", "MenuText", NovaLettering.Clear) == NovaLettering.Classic ? NovaLettering.Classic : NovaLettering.Clear;
    var calm = clamp(round(ini_read_real("Accessibility", "AtFirst", 0)), 0, 3);
    var still = (calm & 1) != 0;
    global.NovaBetweenRooms = clamp(round(ini_read_real("Accessibility", "BetweenRooms", still ? 1 : 0)), 0, 2);
    NovaHD_Between(global.NovaBetweenRooms);
    global.NovaShaking = clamp(round(ini_read_real("Accessibility", "Shaking", still ? 0 : 10)), 0, 10);
    global.NovaFlashes = clamp(round(ini_read_real("Accessibility", "Flashes", calm ? 0 : 10)), 0, 10);
    global.NovaFlickeringFire = ini_read_real("Accessibility", "FlickeringFire", calm ? 0 : 1) == 1;
    global.NovaDoorLight = ini_read_real("Accessibility", "DoorLight", 1) == 1;
    global.NovaDarkRooms = clamp(round(ini_read_real("Accessibility", "DarkRooms", 0)), 0, 10);
    global.NovaVibration = clamp(round(ini_read_real("Audio", "Vibration", 5)), 0, 10);
    global.NovaSquarePixels = ini_read_real("Display", "SquarePixels", 0) == 1;
    global.NovaRunTimer = ini_read_real("Display", "RunTimer", 0) == 1;
    var compact = NovaWindow_CompactHD();
    global.NovaCompanionWanted = ini_read_real("Display", "Companion", compact ? 1 : 0) == 1;
    global.NovaAlwaysSplit = ini_read_real("Display", "AlwaysSplit", 0) == 1;
    global.NovaIntegerScale = ini_read_real("Display", "IntegerScale", 0) == 1;
    // The New 3DS has one room view. Leave any choices from another system in the file.
    if (compact) {
        global.NovaHDView = true;
        global.NovaHDQuality = 1;
    } else {
        var raised = ini_read_real("Display", "HD2D", 1) == 1;
        global.NovaHDView = !NovaWindow_FlatOnly() && raised;
        global.NovaHDQuality = clamp(round(ini_read_real("Display", "HD2DQuality", 0)), 0, 4);
        global.NovaHDBlur = clamp(round(ini_read_real("Display", "HD2DBlur", 5)), 0, 10);
        global.NovaExtendedView = clamp(round(ini_read_real("Display", "ExtendedView", 0)), 0, 2);
    }
    global.NovaCamera = ini_read_real("Display", "Camera", 0) == 1 ? 1 : 0;
    global.NovaShoulder = ini_read_real("Display", "Shoulder", 0) == 1 ? 1 : 0;
    global.NovaLookSpeed = clamp(round(ini_read_real("Controls", "LookSpeed", 5)), 0, 10);
    global.NovaLookInvert = ini_read_real("Controls", "LookInvert", 0) == 1;
    global.NovaRightStick = ini_read_real("Controls", "RightStick", 0) == 1 ? 1 : 0;
    global.NovaFullScreen = ini_read_real("Display", "FullScreen", 1) == 1;
    global.NovaRotation = NovaWindow_SetRotation(ini_read_real("Display", "Rotation", 0));
    NovaSmooth_Load();
    NovaLimit_Load();
    NovaHDR_Load();
    NovaPace_Set(clamp(round(ini_read_real("Display", "FrameRate", 0)), 0, 2));
    global.NovaButtonPictures = clamp(round(ini_read_real("Controls", "ButtonPictures", 0)), 0, NovaPadFamily.Steam);
    NovaTouch_Load();
    global.NovaCheckUpdates = ini_read_real("Updates", "Automatic", 0) == 1;
    global.NovaAppList = ini_read_real("Preferences", "AppList", 1) == 1;
    global.NovaLantern = ini_read_real("Preferences", "Lantern", 1) == 1;
}

// The flat picture shows the blast itself. In HD the effect has its own sparks and light.
function NovaFlash_DrawExplosion() {
    if (global.NovaFlashes == 10 || NovaHD_On()) draw_self();
    else {
        var tint = merge_color(#A88E7A, c_white, global.NovaFlashes / 10);
        draw_sprite_ext(sprite_index, image_index, x, y, image_xscale, image_yscale, image_angle, tint, image_alpha);
    }
}

// A blast casts light in the flat view, too. Only the copy sent to the shader changes.
function NovaFlash_Lights(index, colours) {
    if (global.NovaFlashes == 10 || !instance_exists(oExplosionLight)) return colours;
    var shown = undefined;
    with (oExplosionLight) {
        if (RoomIndex != index || LightIndex < 0) continue;
        if (shown == undefined) shown = array_concat([], colours);
        for (var i = 0; i < 3; i++) shown[LightIndex * 3 + i] *= global.NovaFlashes / 10;
    }
    return shown ?? colours;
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
    return info.kind == "toggle" ? SayAll("options.toggle") : info.names;
}

// The last value of a bar, the one that lies there on it, 0 to 1, and the words for one
function NovaOption_Last(info) { return info[$ "last"] ?? 10; }
function NovaOption_At(info, part) { return clamp(round(part * NovaOption_Last(info)), 0, NovaOption_Last(info)); }
function NovaOption_Says(info, value) { return info[$ "first"] == undefined ? string(value) : Say("system.form.percent", {number: info.first + value * info.step}); }

// The value after `value`, or before it with a `step` of -1
function NovaOption_Next(info, value, step) {
    if (info.kind == "volume") return clamp(value + step, 0, NovaOption_Last(info));
    var count = array_length(NovaOption_Names(info));
    return (value + step + count) mod count;
}

function NovaOption_Write(section, key, value) {
    ini_open("options.ini");
    if (is_string(value)) ini_write_string(section, key, value);
    else ini_write_real(section, key, value);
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
    NovaLanguage_Find();
    var tabs = ["game", "display", "audio", "controls", "accessibility"];
    if (context == "title") array_push(tabs, "about");
    return {context: context, origin: "options", custom: false, tabs: tabs, tab: 0,
        rows: NovaOption_Rows(tabs[0], false, context == "title"), focus: 0, memory: array_create(array_length(tabs), ""),
        page: "list", list: NovaList_New(), roll: undefined, confirm: "", confirm_focus: 0,
        device: Input_Index.Gamepad, bind_focus: 1, bind_key: 0, bind_list: NovaList_New(), capture: false, chosen: false, notice: "", notice_time: 0, statistics: undefined, hdr: undefined};
}

// The rows of a tab. Those that would change nothing at the moment are left out, unless `complete` is true. `title`: also those that leave the game
function NovaOption_Rows(tab, complete = false, title = false) {
    switch (tab) {
        case "game":
            var rows = ["item_messages", "skip_title", "seasons", "lantern"];
            if (array_length(global.NovaLanguages) > 1) array_insert(rows, 0, "language");
            if (beyond_app_list()) array_push(rows, "app_list");
            if (beyond_statistics()) array_push(rows, "statistics");
            array_push(rows, "stream_privacy");
            if (NovaCustom_Mode() == 2) {
                array_push(rows, "stream");
                if (complete || NovaStream_On()) array_push(rows, "stream_open");
            }
            if (title && beyond_update_state().can_replace) array_push(rows, "check_updates");
            if (title && NovaCustom_Mode() > 0) array_push(rows, "custom_files");
            if (title && beyond_net_internet()) array_push(rows, "online_play");
            return rows;
        case "custom":
            var rows = ["custom_reload", "custom_music", "custom_heroes", "custom_online"];
            if (complete || (global.NovaCustom.online && global.NovaCustom.heroes && global.NovaCustom.pictures > 0)) array_push(rows, "custom_outfit");
            if (NovaCustom_Mode() == 2) array_insert(rows, 0, "custom_open");
            return rows;
        case "display":
            var compact = NovaWindow_CompactHD();
            var switchable = !compact && !NovaWindow_FlatOnly();
            var rows = switchable ? ["hd2d"] : [];
            if (complete || (global.NovaHDView && NovaThird_Fits() && !NovaThird_IsForTwo())) array_push(rows, "camera");
            if (complete || (global.NovaHDView && global.NovaCamera == 1 && NovaThird_Fits() && !NovaThird_IsForTwo())) array_push(rows, "shoulder");
            if (!compact && (complete || global.NovaHDView)) array_push(rows, "hd2d_quality", "hd2d_blur", "extended_view");
            if (switchable && (!global.NovaHDView || complete)) array_push(rows, "crt");
            array_push(rows, "square_pixels", "integer_scale", "gore", "run_timer");
            if (complete || NovaWindow_HasCompanion()) array_push(rows, "companion");
            if (global.NovaRotation >= 0) array_push(rows, "rotation");
            if (complete || beyond_couch_can()) array_push(rows, "split_screen");
            if (global.NovaRotation < 0 && NovaWindow_Choice()) array_push(rows, "full_screen");
            rows = array_concat(rows, NovaSmooth_Rows(complete), NovaLimit_Rows(complete), NovaHDR_Rows(complete));
            array_push(rows, "frame_rate");
            if (title && switchable) array_push(rows, "benchmark");
            return rows;
        case "audio":
            var rows = ["music", "sfx", "vibration", "mute_music"];
            if (global.NovaCustom.songs > 0) array_push(rows, "custom_music");
            return rows;
        case "controls":
            var rows = ["gamepad", "keyboard", "button_layout", "button_pictures"];
            if (complete || NovaHands_OptionShown()) array_push(rows, "right_stick");
            if (complete || (global.NovaHDView && global.NovaCamera == 1 && NovaThird_Fits() && !NovaThird_IsForTwo())) array_push(rows, "look_speed", "look_invert");
            return NovaTouch_There() || complete ? array_concat(["touch_way", "touch_size", "touch_clear", "touch_layout"], rows) : rows;
        case "accessibility":
            var rows = ["menu_text", "between", "shaking", "flashes", "fire", "dark"];
            if (complete || global.NovaHDView) array_push(rows, "door_light");
            array_push(rows, "assist_hearts", "assist_rupees");
            return rows;
        case "about": return beyond_update_state().supported ? ["updates", "credits"] : ["credits"];
    }
    return [];
}

// Its names, in their order
function NovaOptions_TabNames(state) {
    var names = SayAll("options.tabs");
    array_resize(names, array_length(state.tabs));
    return names;
}

// Those of the open tab. They come and go with the display, its HDR and the size of the window, and the marker stays on its row, whatever number that has then
function NovaOptions_Rows(state) {
    var rows = NovaOption_Rows(state.custom ? "custom" : state.tabs[state.tab], false, state.context == "title");
    if (!array_equals(rows, state.rows)) {
        var at = array_get_index(rows, state.rows[state.focus]);
        state.focus = at >= 0 ? at : min(state.focus, array_length(rows) - 1);
        state.rows = rows;
    }
    return rows;
}

// kind: "toggle", "choice" between `names`, "volume" for a bar from 0 to 10, or "link" to another page. A bar can end at another number (`last`), say
// something else than that (`first`, `step`), and leave more room for it (`space`). Two words about this device can stand after the label (`note`)
function NovaOption_Info(row) {
    switch (row) {
        // Whoever goes back to the defaults of these rows does not want to read another language
        case "language": return {label: Say("options.language"), kind: "choice", names: NovaLanguage_Names(), fallback: NovaLanguage_Index(), help: Say("options.language.help")};
        case "item_messages": return {label: Say("options.item_messages"), kind: "toggle", fallback: 1, help: Say("options.item_messages.help")};
        case "skip_title": return {label: Say("options.skip_title"), kind: "toggle", fallback: 1, help: Say("options.skip_title.help")};
        case "seasons": return {label: Say("options.seasons"), kind: "toggle", fallback: 1, help: Say("options.seasons.help")};
        case "lantern": return {label: Say("options.lantern"), kind: "toggle", fallback: 1, help: Say("options.lantern.help")};
        case "stream": return {label: Say("options.stream"), kind: "toggle", fallback: 0, help: NovaStream_Failed() ? Say("options.stream_error.help") : Say("options.stream.help")};
        case "stream_open": return {label: Say("options.stream_open"), kind: "link", fallback: 0, help: Say("options.stream_open.help")};
        case "custom_files": return {label: Say("options.custom_files"), kind: "link", fallback: 0, help: Say("options.custom_files.help")};
        case "custom_open": return {label: Say("options.custom_open"), kind: "link", fallback: 0, help: Say("options.custom_open.help")};
        case "custom_reload": return {label: Say("options.custom_reload"), kind: "link", fallback: 0, help: Say("options.custom_reload.help")};
        case "custom_music": return {label: Say("options.custom_music"), kind: "toggle", fallback: 1, help: Say("options.custom_music.help")};
        case "custom_heroes": return {label: Say("options.custom_heroes"), kind: "toggle", fallback: 1, help: Say("options.custom_heroes.help")};
        case "custom_online": return {label: Say("options.custom_online"), kind: "toggle", fallback: 0, help: Say("options.custom_online.help")};
        case "custom_outfit": return {label: Say("options.custom_outfit"), kind: "choice", names: NovaOutfit_Names(), fallback: 0, help: global.NovaCustom.outfit < 0 ? Say("options.custom_none.help") : Say("options.custom_outfit.help")};
        case "check_updates": return {label: Say("options.check_updates"), kind: "toggle", fallback: 0, help: Say("options.check_updates.help")};
        case "app_list": return {label: Say("options.app_list"), kind: "toggle", fallback: 1, help: Say("options.app_list.help")};
        case "online_play": return {label: Say("options.online_play"), kind: "link", fallback: 0, help: Say("options.online_play.help")};
        case "stream_privacy": return {label: Say("options.stream_privacy"), kind: "toggle", fallback: 0, help: Say("options.stream_privacy.help")};
        case "statistics": return {label: Say("options.statistics"), kind: "link", fallback: 0, help: Say("options.statistics.help")};
        case "hd2d": return {label: Say("options.hd2d"), kind: "toggle", fallback: global.NovaSlowDriver ? 0 : 1, help: global.NovaSlowDriver && !global.NovaHDView ? Say("options.hd2d_slow.help") : Say("options.hd2d.help")};
        case "shoulder": return {label: Say("options.shoulder"), kind: "choice", names: SayAll("options.shoulder"), fallback: 0, help: Say("options.shoulder.help")};
        case "camera": return {label: Say("options.camera"), kind: "choice", names: SayAll("options.camera"), fallback: 0, help: Say("options.camera.help"), note: NovaHD_Strains() > 0 ? Say("options.camera.slower") : ""};
        case "hd2d_quality": return {label: Say("options.hd2d_quality"), kind: "choice", names: SayAll("options.hd2d_quality"), fallback: 0, help: Say("options.hd2d_quality.help")};
        case "hd2d_blur": return {label: Say("options.hd2d_blur"), kind: "volume", fallback: 5, help: Say("options.hd2d_blur.help")};
        case "extended_view": return {label: Say("options.extended_view"), kind: "choice", names: SayAll("options.extended_view"), fallback: 0, help: Say("options.extended_view.help")};
        case "crt": return {label: Say("options.crt"), kind: "toggle", fallback: 0, help: Say("options.crt.help")};
        case "square_pixels": return {label: Say("options.square_pixels"), kind: "toggle", fallback: 0, help: Say("options.square_pixels.help")};
        case "run_timer": return {label: Say("options.run_timer"), kind: "toggle", fallback: 0, help: Say("options.run_timer.help")};
        case "split_screen": return {label: Say("options.split_screen"), kind: "choice", names: SayAll("options.split_screen"), fallback: 0, help: Say("options.split_screen.help")};
        case "integer_scale": return {label: Say("options.integer_scale"), kind: "toggle", fallback: 0, help: Say("options.integer_scale.help")};
        case "gore": return {label: Say("options.gore"), kind: "toggle", fallback: 1, help: Say("options.gore.help")};
        case "full_screen": return {label: Say("options.full_screen"), kind: "toggle", fallback: 1, help: Say("options.full_screen.help")};
        case "companion": return {label: Say("options.companion"), kind: "toggle", fallback: NovaWindow_CompactHD() ? 1 : 0, help: NovaWindow_CompactHD() ? Say("options.companion.touch") : Say("options.companion.help")};
        case "rotation": return {label: Say("options.rotation"), kind: "choice", names: SayAll("options.rotation"), fallback: 0, help: Say("options.rotation.help")};
        case "smooth_motion": return {label: Say("options.smooth_motion"), kind: "choice", names: SayAll("options.smooth_motion"), fallback: 0, help: Say("options.smooth_motion.help")};
        case "frame_limit": return {label: Say("options.frame_limit"), kind: "choice", names: NovaLimit_Names(), fallback: 0, help: Say("options.frame_limit.help")};
        case "hdr": return NovaHDR_Info();
        case "hdr_white": return {label: Say("options.hdr_white"), kind: "link", fallback: 0, help: Say("options.hdr_white.help")};
        case "frame_rate": return {label: Say("options.frame_rate"), kind: "choice", names: SayAll("options.frame_rate"), fallback: 0, help: Say("options.frame_rate.help")};
        case "benchmark": return {label: Say("options.benchmark"), kind: "link", fallback: 0, help: Say("options.benchmark.help")};
        case "mute_music": return {label: Say("options.mute_music"), kind: "toggle", fallback: 0, help: Say("options.mute_music.help")};
        case "music": return {label: Say("options.music"), kind: "volume", fallback: 7, help: Say("options.music.help")};
        case "sfx": return {label: Say("options.sfx"), kind: "volume", fallback: 10, help: Say("options.sfx.help")};
        case "vibration": return {label: Say("options.vibration"), kind: "volume", fallback: 5, help: Say("options.vibration.help")};
        case "touch_way": return {label: Say("options.touch_way"), kind: "choice", names: SayAll("options.touch_way"), fallback: 1, help: Say("options.touch_way.help")};
        case "touch_size": return {label: Say("options.touch_size"), kind: "volume", first: 80, step: 5, last: 14, space: 28, fallback: -1, help: Say("options.touch_size.help")};
        case "touch_clear": return {label: Say("options.touch_clear"), kind: "volume", space: 28, fallback: 5, help: Say("options.touch_clear.help")};
        case "touch_layout": return {label: Say("options.touch_layout"), kind: "link", fallback: 0, help: Say("options.touch_layout.help")};
        case "gamepad": return {label: Say("options.gamepad"), kind: "link", fallback: 0, help: NovaPad_Locked() ? NovaPadHelp_Text() : Say("options.gamepad.help")};
        case "keyboard": return {label: Say("options.keyboard"), kind: "link", fallback: 0, help: Say("options.keyboard.help")};
        case "button_layout": return {label: Say("options.button_layout"), kind: "choice", names: SayAll("options.button_layout"), fallback: 0, help: Say("options.button_layout.help")};
        case "button_pictures": return {label: Say("options.button_pictures"), kind: "choice", names: SayAll("options.button_pictures"), fallback: 0, help: Say("options.button_pictures.help")};
        case "right_stick": return {label: Say("options.right_stick"), kind: "choice", names: SayAll("options.right_stick"), fallback: 0, help: Say("options.right_stick.help")};
        case "look_speed": return {label: Say("options.look_speed"), kind: "volume", fallback: 5, help: Say("options.look_speed.help")};
        case "look_invert": return {label: Say("options.look_invert"), kind: "toggle", fallback: 0, help: Say("options.look_invert.help")};
        case "menu_text": return {label: Say("options.menu_text"), kind: "choice", names: SayAll("options.menu_text"), fallback: NovaLettering.Clear, help: Say("options.menu_text.help")};
        case "between": return {label: Say("options.between"), kind: "choice", names: SayAll("options.between"), fallback: 0, help: Say("options.between.help")};
        case "shaking": return {label: Say("options.shaking"), kind: "volume", fallback: 10, help: Say("options.shaking.help")};
        case "flashes": return {label: Say("options.flashes"), kind: "volume", fallback: 10, help: Say("options.flashes.help")};
        case "fire": return {label: Say("options.fire"), kind: "toggle", fallback: 1, help: Say("options.fire.help")};
        case "dark": return {label: Say("options.dark"), kind: "volume", fallback: 0, help: Say("options.dark.help")};
        case "door_light": return {label: Say("options.door_light"), kind: "toggle", fallback: 1, help: Say("options.door_light.help")};
        case "assist_hearts": return {label: Say("options.assist_hearts"), kind: "toggle", fallback: 0, help: Say("options.assist_hearts.help")};
        case "assist_rupees": return {label: Say("options.assist_rupees"), kind: "toggle", fallback: 0, help: Say("options.assist_rupees.help")};
        case "updates": return {label: Say("options.updates"), kind: "link", fallback: 0, help: Say("options.updates.help")};
        case "credits": return {label: Say("options.credits"), kind: "link", fallback: 0, help: Say("options.credits.help")};
    }
}

function NovaOption_Get(row) {
    var prefs = global.Users[global.UserIndex].Prefs;
    switch (row) {
        case "language": return NovaLanguage_Index();
        case "item_messages": return prefs[Pref.ItemMsg] ? 1 : 0;
        case "skip_title": return global.CanSkipTitle ? 1 : 0;
        case "crt": return prefs[Pref.CRT] ? 1 : 0;
        case "seasons": return global.NovaSeasons ? 1 : 0;
        case "lantern": return global.NovaLantern ? 1 : 0;
        case "stream": return NovaStream_On() ? 1 : 0;
        case "custom_music": return global.NovaCustom.music ? 1 : 0;
        case "custom_heroes": return global.NovaCustom.heroes ? 1 : 0;
        case "custom_online": return global.NovaCustom.online ? 1 : 0;
        case "custom_outfit": return max(0, array_get_index(NovaOutfit_Choices(), global.NovaCustom.outfit));
        case "check_updates": return global.NovaCheckUpdates ? 1 : 0;
        case "stream_privacy": return global.NovaStreamPrivacy ? 1 : 0;
        case "app_list": return global.NovaAppList ? 1 : 0;
        case "gore": return global.Gore ? 1 : 0;
        case "hd2d": return global.NovaHDView ? 1 : 0;
        case "camera": return global.NovaCamera;
        case "shoulder": return global.NovaShoulder;
        case "hd2d_quality": return global.NovaHDQuality;
        case "hd2d_blur": return global.NovaHDBlur;
        case "extended_view": return global.NovaExtendedView;
        case "square_pixels": return global.NovaSquarePixels ? 1 : 0;
        case "run_timer": return global.NovaRunTimer ? 1 : 0;
        case "split_screen": return global.NovaAlwaysSplit ? 1 : 0;
        case "integer_scale": return global.NovaIntegerScale ? 1 : 0;
        case "full_screen": return window_get_fullscreen() ? 1 : 0;
        case "companion": return global.NovaCompanionWanted ? 1 : 0;
        case "rotation": return global.NovaRotation > 0 ? 1 : 0;
        case "smooth_motion": return global.NovaSmooth.wish;
        case "frame_limit": return NovaLimit_Place();
        case "hdr": return NovaHDR_Get();
        case "frame_rate": return global.NovaFrameRate;
        // Muted music keeps its volume for later
        case "music": return prefs[Pref.Music] ? round(global.MusicVol * 10) : 0;
        case "sfx": return prefs[Pref.SFX] ? round(global.SFXVol * 10) : 0;
        case "vibration": return global.NovaVibration;
        case "mute_music": return global.NovaMuteMusic ? 1 : 0;
        case "touch_way": return global.NovaTouchWish.way;
        case "touch_size": return NovaTouch_SizeStep(NovaTouch_Size());
        case "touch_clear": return global.NovaTouchWish.clear;
        case "button_layout": return global.NovaButtonsByPlace ? 1 : 0;
        case "button_pictures": return global.NovaButtonPictures;
        case "right_stick": return global.NovaRightStick;
        case "look_speed": return global.NovaLookSpeed;
        case "look_invert": return global.NovaLookInvert ? 1 : 0;
        case "menu_text": return global.NovaMenuText;
        case "between": return global.NovaBetweenRooms;
        case "shaking": return global.NovaShaking;
        case "flashes": return global.NovaFlashes;
        case "fire": return global.NovaFlickeringFire ? 1 : 0;
        case "dark": return global.NovaDarkRooms;
        case "door_light": return global.NovaDoorLight ? 1 : 0;
        case "assist_hearts": return NovaAssist_On(NovaAssist.Hearts) ? 1 : 0;
        case "assist_rupees": return NovaAssist_On(NovaAssist.Rupees) ? 1 : 0;
    }
    return 0;
}

function NovaOption_Set(row, value) {
    if (NovaWindow_CompactHD() && (row == "hd2d" || row == "hd2d_quality" || row == "hd2d_blur" || row == "extended_view")) return;
    var prefs = global.Users[global.UserIndex].Prefs;
    switch (row) {
        case "language": NovaLanguage_Choose(value); break;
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
        case "stream":
            NovaStream_Enable(value == 1);
            NovaOption_Write("Preferences", "StreamOverlay", NovaStream_On() ? 1 : 0);
            if (instance_exists(oGame)) NovaStream_Step();
            break;
        case "custom_music":
            global.NovaCustom.music = value == 1;
            NovaOption_Write("Custom", "Music", value);
            break;
        case "custom_heroes":
            global.NovaCustom.heroes = value == 1;
            NovaOption_Write("Custom", "Characters", value);
            if (!global.NovaCustom.heroes) NovaOutfit_Choose(-1);
            LinkSprites_Load();
            break;
        case "custom_online":
            global.NovaCustom.online = value == 1;
            NovaOption_Write("Custom", "Online", value);
            NovaOutfit_Choose(-1);
            break;
        case "custom_outfit":
            var choices = NovaOutfit_Choices();
            NovaOutfit_Choose(choices[value]);
            break;
        case "check_updates":
            global.NovaCheckUpdates = value == 1;
            NovaOption_Write("Updates", "Automatic", value);
            if (!global.NovaCheckUpdates) NovaOption_Forget("Updates", "Unread");
            break;
        case "stream_privacy":
            global.NovaStreamPrivacy = value == 1;
            NovaOption_Write("Privacy", "Streaming", value);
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
            global.NovaHDView = !NovaWindow_FlatOnly() && value == 1;
            NovaOption_Write("Display", "HD2D", value);
            if (global.NovaSlowDriver) NovaOption_Write("Display", "HD2DSlow", 2);
            break;
        case "camera":
            global.NovaCamera = value;
            NovaOption_Write("Display", "Camera", value);
            break;
        case "shoulder":
            global.NovaShoulder = value;
            NovaOption_Write("Display", "Shoulder", value);
            break;
        case "hd2d_quality":
            global.NovaHDQuality = value;
            NovaOption_Write("Display", "HD2DQuality", value);
            break;
        case "hd2d_blur":
            global.NovaHDBlur = value;
            NovaOption_Write("Display", "HD2DBlur", value);
            break;
        case "extended_view":
            global.NovaExtendedView = value;
            NovaOption_Write("Display", "ExtendedView", value);
            break;
        case "square_pixels":
            global.NovaSquarePixels = value == 1;
            NovaOption_Write("Display", "SquarePixels", value);
            break;
        case "run_timer":
            global.NovaRunTimer = value == 1;
            NovaOption_Write("Display", "RunTimer", value);
            break;
        case "split_screen":
            global.NovaAlwaysSplit = value == 1;
            NovaOption_Write("Display", "AlwaysSplit", value);
            break;
        case "integer_scale":
            global.NovaIntegerScale = value == 1;
            NovaOption_Write("Display", "IntegerScale", value);
            break;
        case "full_screen":
            window_set_fullscreen(value == 1);
            NovaFullScreen_Follow();
            break;
        case "companion":
            global.NovaCompanionWanted = value == 1;
            if (!global.NovaCompanionWanted) NovaCompanion_Close();
            NovaOption_Write("Display", "Companion", value);
            break;
        case "rotation":
            global.NovaRotation = value == 1 ? NovaWindow_SetRotation() : NovaWindow_SetRotation(0);
            if (global.NovaRotation >= 0) NovaOption_Write("Display", "Rotation", global.NovaRotation);
            break;
        case "smooth_motion": NovaSmooth_Choose(value); break;
        case "frame_limit": NovaLimit_Choose(value); break;
        case "hdr": NovaHDR_Set(value); break;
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
        case "mute_music":
            NovaMute_Set(value == 1);
            NovaOption_Write("Audio", "MuteMusic", value);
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
        case "right_stick":
            global.NovaRightStick = value;
            NovaOption_Write("Controls", "RightStick", value);
            break;
        case "look_speed":
            global.NovaLookSpeed = value;
            NovaOption_Write("Controls", "LookSpeed", value);
            break;
        case "look_invert":
            global.NovaLookInvert = value == 1;
            NovaOption_Write("Controls", "LookInvert", value);
            break;
        case "menu_text":
            global.NovaMenuText = value;
            NovaOption_Write("Accessibility", "MenuText", value);
            break;
        case "between":
            global.NovaBetweenRooms = value;
            NovaHD_Between(value);
            NovaOption_Write("Accessibility", "BetweenRooms", value);
            break;
        case "shaking":
            global.NovaShaking = value;
            NovaOption_Write("Accessibility", "Shaking", value);
            break;
        case "flashes":
            global.NovaFlashes = value;
            NovaOption_Write("Accessibility", "Flashes", value);
            break;
        case "fire":
            global.NovaFlickeringFire = value == 1;
            NovaOption_Write("Accessibility", "FlickeringFire", value);
            break;
        case "dark":
            global.NovaDarkRooms = value;
            NovaOption_Write("Accessibility", "DarkRooms", value);
            break;
        case "door_light":
            global.NovaDoorLight = value == 1;
            NovaOption_Write("Accessibility", "DoorLight", value);
            break;
        case "assist_hearts": NovaAssist_Set(NovaAssist.Hearts, value == 1); break;
        case "assist_rupees": NovaAssist_Set(NovaAssist.Rupees, value == 1); break;
    }
}

// Opens the question whether to restore the defaults of the open tab ("tab") or of the open device ("device"), or whether HDR can stay ("hdr")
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
        NovaRemap_Notice(state, Say("options.device.restored"));
        return;
    }
    var tab = state.custom ? "custom" : state.tabs[state.tab];
    if (tab == "controls") {
        NovaRemap_Reset(Input_Index.Gamepad);
        NovaRemap_Reset(Input_Index.Keyboard);
        NovaTouch_ForgetLayouts();
    }
    if (tab == "display") NovaHDRPage_Defaults();
    var rows = NovaOption_Rows(tab, true, tab == "game" && state.context == "title");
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
// (NovaOptions_DrawLooked), and they are as they will be. A finger on the bar asks for it in each picture, and so does the page of their layout, which leaves no row
global.NovaOptionsLook = {row: "", until: 0, motion: undefined};

function NovaOptions_Look(row, time) {
    if (row != "touch_size" && row != "touch_clear" && row != "touch_layout") return;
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
        if (state.confirm == "hdr") {
            if (NovaHDR_SecondsLeft() == 0) answer.result = "cancel";
            if (answer.result != "") NovaHDR_Answer(answer.result == "confirm");
        } else if (answer.result == "confirm") NovaOptions_Reset(state);
        if (answer.result != "") state.page = state.confirm == "device" ? "device" : "list";
        return "";
    }
    if (state.page == "statistics") {
        if (NovaStatistics_Step(state.statistics, close)) state.page = "list";
        return "";
    }
    if (state.page == "layout") {
        if (NovaTouchPage_Step(close)) state.page = "list";
        return "";
    }
    if (state.page == "hdr") {
        if (NovaHDRPage_Step(state.hdr, close, way, defaults)) state.page = "list";
        return "";
    }
    if (state.page == "device") {
        if (!NovaRemap_Step(state, close, confirm, way, defaults)) return "";
        state.page = "list";
        return state.origin == "controls" ? "close" : "";
    }
    if (close && state.custom) {
        NovaOptions_Custom(state, false);
        audio_play_sound(Sound_Throw, 1, false);
        input_clear_momentary(true);
        return "";
    }
    if (close) {
        NovaHDR_Leave();
        global.NovaOptionsLook = {row: "", until: 0, motion: undefined};
        audio_play_sound(Sound_Throw, 1, false);
        input_clear_momentary(true);
        return "close";
    }

    var tab_delta = NovaPage_Turned();
    if (!state.custom && tab_delta != 0) {
        var tabs = array_length(state.tabs);
        state.memory[state.tab] = state.rows[state.focus];
        state.tab = (state.tab + tab_delta + tabs) mod tabs;
        if (state.tabs[state.tab] == "about") state.roll = undefined;
        state.focus = max(0, array_get_index(NovaOptions_Rows(state), state.memory[state.tab]));
        NovaList_Begin(state.list);
        audio_play_sound(Sound_Text, 1, false);
        return "";
    }
    NovaSmooth_Look();
    NovaLimit_Look();
    NovaHDR_Look();
    if (NovaHDR_Asks()) {
        NovaOptions_Ask(state, "hdr");
        return "";
    }
    if (NovaHDR_Comes()) return "";
    var rows = NovaOptions_Rows(state);
    var count = array_length(rows);
    if (way.y != 0) {
        state.focus = (state.focus + way.y + count) mod count;
        audio_play_sound(Sound_Text, 1, false);
    }
    if (state.custom && (way.x != 0 || way.y != 0)) state.notice = "";
    var row = rows[state.focus];
    var info = NovaOption_Info(row);
    if (way.x != 0 || way.y != 0 || confirm) NovaList_Return(state.list);
    if (way.x != 0 && info.kind != "link") {
        NovaOptions_Change(row, NovaOption_Next(info, NovaOption_Get(row), way.x));
    }
    if (defaults) {
        if (state.tabs[state.tab] == "about") NovaDevice_Copy(state);
        else NovaOptions_Ask(state, "tab");
        return "";
    }
    if (!confirm) return "";

    audio_play_sound(Sound_TextDone, 1, false);
    input_clear_momentary(true);
    if (info.kind == "toggle" || info.kind == "choice") NovaOption_Set(row, NovaOption_Next(info, NovaOption_Get(row), 1));
    else if (row == "custom_files") NovaOptions_Custom(state, true);
    else if (row == "stream_open") {
        if (!NovaStream_Open()) NovaRemap_Notice(state, Say("options.custom_failed"));
    } else if (row == "custom_open") {
        if (!NovaCustom_Open()) NovaRemap_Notice(state, Say("options.custom_failed"));
    } else if (row == "custom_reload") {
        NovaCustom_Reload(true);
        var files = global.NovaCustom;
        NovaRemap_Notice(state, files.skipped > 0 ? Say("options.custom_skipped", {count: files.skipped}) : Say("options.custom_ready"));
    } else if (row == "gamepad") NovaOptions_OpenDevice(state, Input_Index.Gamepad);
    else if (row == "keyboard") NovaOptions_OpenDevice(state, Input_Index.Keyboard);
    else if (row == "statistics") {
        state.statistics = NovaStatistics_New(false);
        state.page = "statistics";
    } else if (row == "hdr_white") {
        state.hdr = NovaHDRPage_New();
        state.page = "hdr";
    } else if (row == "touch_layout") {
        NovaTouchPage_Open();
        state.page = "layout";
    } else if (info.kind == "link") return row;
    return "";
}

// On the glass of a phone rows are as high as a finger. Fewer of them have room then, so the list gets all of the height of the page, and the help, which
// has a panel of its own below it otherwise, stands below the picture. There it may be so high: `low`. The same in a high window, whose rows get more room
function NovaOptions_Layout(low = 106, beside = false) {
    var layout = {tabs_y: 5, list_x: 25, list_y: 28, list_w: 214, list_h: 134, row_x: 33, row_w: 198, picture_x: 247, picture_w: 128, picture_h: 134,
        help_y: 170, help_h: 48, tall: beside || NovaTouch_There() || global.NovaUI.more > 0, value_right: 220, value_center: 184};
    if (!NovaTouch_There()) layout.tabs_y = 3;
    if (!layout.tall) return layout;
    var bottom = NovaMenu_Bottom();
    // With no touch buttons, Accessibility can use the space up to the hints for all nine rows.
    layout.list_y = 26;
    if (beside && !NovaTouch_There() && global.NovaUI.more == 0) {
        layout.list_y = 23;
        bottom = 228;
    }
    layout.list_h = bottom - layout.list_y;
    layout.picture_h = layout.list_h - 6 - low;
    layout.help_y = bottom - low;
    layout.help_h = low;
    return layout;
}

function NovaOptions_Custom(state, opened) {
    state.custom = opened;
    state.notice = "";
    var rows = NovaOptions_Rows(state);
    state.focus = opened ? 0 : max(0, array_get_index(rows, "custom_files"));
    NovaList_Begin(state.list);
}

function NovaOptions_Trail(state) {
    if (state.custom) return [Say("menus.options"), Say("options.custom_files")];
    if (state.page == "device" || (state.page == "confirm" && state.confirm == "device"))
        return [state.origin == "controls" ? Say("menus.paused") : Say("menus.options"), state.device == Input_Index.Gamepad ? Say("options.gamepad") : Say("options.keyboard")];
    if (state.page == "hdr") return [Say("menus.options"), Say("options.hdr_white")];
    return state.context == "pause" ? [Say("menus.paused"), Say("menus.options")] : [Say("menus.options")];
}

function NovaOptions_DrawHints(state) {
    var prompts = [];
    if (state.page == "list") {
        var tab = state.tabs[state.tab];
        var info = NovaOption_Info(NovaOptions_Rows(state)[state.focus]);
        if (tab != "about") array_push(prompts, NovaHint_Item(Say("options.hint.defaults")));
        else if (beyond_device().copies) array_push(prompts, NovaHint_Item(Say("options.hint.copy")));
        if (info.kind == "link") array_push(prompts, NovaHint_Select());
        NovaMenu_Hints(prompts);
        return;
    }
    if (state.page == "hdr") {
        NovaMenu_Hints([NovaHint_Item(Say("options.hint.defaults"))]);
        return;
    }
    if (state.page == "device") {
        if (state.capture) {
            NovaMenu_Hints([{binding: state.device == Input_Index.Keyboard ? input_binding_key(vk_escape) : NovaBinding("menu_access"), label: Say("menus.hint.cancel")}], "");
            return;
        }
        var item = NovaRemap_Items(state.device)[state.bind_focus];
        if (NovaRemap_HasKeys(item) && NovaRemap_Changed(item.verb, state.device)) array_push(prompts, NovaHint_Item(Say("options.hint.reset")));
        array_push(prompts, NovaHint_Select(item.kind == "reset" ? undefined : Say("options.hint.remap")));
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
    NovaUI_Text(right - width - 6, middle - 7.5, on ? Say("options.toggle.2") : Say("options.toggle.1"), 1, focused ? (on ? NovaGold : c_white) : NovaQuiet, 1);
}

// Its longer word
function NovaOptions_SwitchWidth() { return max(NovaUI_TextWidth(Say("options.toggle.2")), NovaUI_TextWidth(Say("options.toggle.1"))); }

// Where the bar of such a row is, from its left end on. The number stands after it
function NovaOptions_Bar(info) {
    var right = NovaOptions_Layout().value_right;
    // A long label can borrow the near end of the bar. Taps and drags use the same ends.
    var clear = global.NovaUI.lettering == NovaLettering.Clear;
    var span = clear ? clamp(172 - NovaUI_TextWidth(info.label, 0.95), 74, 90) : 90;
    return {left: right - span, width: span - (info[$ "space"] ?? (clear ? 22 : 18))};
}

function NovaOptions_DrawSlider(right, middle, info, value, focused) {
    var bar = NovaOptions_Bar(info), part = value / NovaOption_Last(info);
    NovaUI_Bar(bar.left, middle - 2.5, bar.width, 5, part, focused ? NovaGold : #A89060);
    NovaUI_Fill(bar.left - 2 + (bar.width - 2) * part, middle - 5, 6, 10, focused ? #FFF4C8 : NovaQuiet, 1, 1.4, 0.1);
    NovaUI_Text(right, middle - 7.5, NovaOption_Says(info, value), 1, focused ? c_white : NovaQuiet, 1);
}

// How much room a row has for its name, before the switch, the bar, the arrow or what stands before the triangle
function NovaOptions_NameWidth(info) {
    var layout = NovaOptions_Layout(), left = layout.row_x + 7;
    switch (info.kind) {
        case "toggle": return layout.value_right - (beyond_line_words(info.label) == undefined ? 30 : 35) - max(24, NovaOptions_SwitchWidth()) - left;
        case "volume": return NovaOptions_Bar(info).left - 5 - left;
        case "choice": return layout.value_center - 38 - left;
        default: return layout.value_right - 78 - left;
    }
}

function NovaOptions_DrawValue(row, info, middle, focused) {
    var layout = NovaOptions_Layout();
    var right = layout.value_right;
    var value = NovaOption_Get(row);
    switch (info.kind) {
        case "toggle": NovaOptions_DrawSwitch(right, middle, value == 1, focused); break;
        case "volume": NovaOptions_DrawSlider(right, middle, info, value, focused); break;
        case "choice":
            var name = info.names[value], size = NovaUI_Fitting(name, 57);
            NovaUI_Text(layout.value_center, middle - 7.5 * size, name, size, focused ? NovaGold : NovaQuiet, 0.5);
            if (focused) NovaMenu_Arrows(layout.value_center - 33, right - 2, middle);
            break;
        case "link":
            var said = "";
            var custom = false;
            if (row == "updates") said = global.NovaVersion;
            if (row == "hdr_white") {
                custom = NovaHDR_HasNumbers();
                said = custom ? Say("options.hdr_white.custom") : Say("options.hdr_white.automatic");
            }
            if (row == "online_play") said = global.NovaInternet == 1 ? Say("options.toggle.2") : Say("options.toggle.1");
            if (row == "statistics") said = global.NovaStatistics == true ? Say("options.toggle.2") : Say("options.toggle.1");
            if (row == "gamepad" || row == "keyboard" || row == "touch_layout") {
                custom = row == "touch_layout" ? NovaTouch_HasLayouts() : NovaRemap_Custom(row == "gamepad" ? Input_Index.Gamepad : Input_Index.Keyboard);
                said = custom ? Say("options.device.custom") : Say("options.device.default");
            }
            var letters = NovaUI_Fitting(said, 64);
            NovaUI_Text(right - 10, middle - 7.5 * letters, said, letters, custom || focused ? NovaGold : NovaQuiet, 1);
            NovaMenu_Arrow(right - 2, middle, 1, focused ? 1 : 0.5, focused ? NovaGold : NovaQuiet);
            break;
    }
}

function NovaOptions_DrawList(state) {
    var layout = NovaOptions_Layout(106, state.tabs[state.tab] == "accessibility");
    if (state.tabs[state.tab] == "about") return NovaOptions_DrawAbout(state, layout);
    NovaUI_Panel(layout.list_x, layout.list_y, layout.list_w, layout.list_h);
    NovaOptions_DrawRows(state, layout);
    var row = NovaOptions_Rows(state)[state.focus];
    NovaOptions_Picture(state, row, layout);
    var says = NovaOption_Info(row);
    if (row == "stream_open" && NovaRemap_HasNotice(state)) says = {label: Say("options.stream_open"), help: state.notice};
    if (state.custom && NovaRemap_HasNotice(state)) says = {label: Say("options.custom_files"), help: state.notice};
    if (layout.tall) NovaMenu_HelpBeside(says.label, says.help, layout.picture_x, layout.help_y, layout.picture_w, layout.help_h);
    else NovaMenu_HelpPanel(says.label, says.help, layout.help_y, layout.help_h);
}

function NovaOptions_Picture(state, row, layout, caption = undefined) {
    NovaUI_Panel(layout.picture_x, layout.list_y, layout.picture_w, layout.picture_h);
    var room = layout.picture_h - 10;
    if (caption != undefined) {
        room -= caption.height + 5;
        NovaMenu_DrawBlock(caption, layout.picture_x + layout.picture_w / 2, layout.list_y + room + 7, NovaCream, 0.5);
    }
    // The sample of a message, the controls and the pictures of the room keep the lettering of the game.
    NovaUI_Keep();
    if (row != "menu_text") global.NovaUI.lettering = NovaLettering.Classic;
    NovaOptions_DrawPicture(state, row, layout.picture_x + 5, layout.list_y + 5, layout.picture_w - 10, room);
    NovaUI_End();
}

// Keep the explanation by its row, leaving the full width for the names and the device report.
function NovaOptions_DrawAbout(state, layout) {
    var menu = NovaMenu_Layout(), bottom = NovaMenu_Bottom(), width = menu.width - 28;
    var device = NovaDevice_Lines(width), foot = NovaDevice_Height(device) + 12;
    var rows = NovaOptions_Rows(state), row = rows[state.focus], info = NovaOption_Info(row);
    var room = bottom - layout.list_y - foot - 7;
    // Both choices must stay in sight even on a phone. Put the explanation under the stage
    // if two full finger targets would otherwise push it off the panel.
    var choices = max(18, ceil(NovaMenu_Finger())) * array_length(rows) + 8;
    var height = min(room - 50, max(choices, round(room * 0.59)));
    var beside = choices + 36 > height;
    layout.list_h = beside ? height : height - 36;
    layout.picture_h = height;
    NovaUI_Panel(layout.list_x, layout.list_y, layout.list_w, height);
    NovaOptions_DrawRows(state, layout);
    var caption = beside ? NovaMenu_Block(info.help, layout.picture_w - 16, height - 50, 0.85) : undefined;
    NovaOptions_Picture(state, row, layout, caption);
    if (!beside) {
        var after = layout.list_y + min(layout.list_h, state.list.total + 8);
        var detail = layout.list_y + height - after;
        var help = NovaMenu_Block(info.help, layout.list_w - 28, detail - 10, 0.88);
        NovaUI_Line(layout.list_x + 16, after + 1, layout.list_w - 32, 0.6, NovaGold);
        NovaMenu_DrawBlock(help, layout.list_x + layout.list_w / 2, after + (detail - help.height) / 2, NovaCream, 0.5);
    }

    var top = layout.list_y + height + 7;
    NovaUI_Panel(menu.left, top, menu.width, bottom - top);
    NovaUI_Heart(193, top - 8, 14, 1, 1, 0, 0.4);
    var space = bottom - foot - top;
    if (NovaRemap_HasNotice(state)) NovaMenu_Help(Say("options.about.device"), state.notice, menu.left + 14, top + 6, width, space - 8, 0.88);
    else NovaCredits_Thanks(state, top + 5, space - 6, width);
    NovaDevice_Draw(device, menu.left + 14, width, bottom);
}

// Group headings take space in the list, but never a tap or a turn of the cursor.
function NovaOptions_Group(row) {
    switch (row) {
        case "between": return Say("options.motion");
        case "flashes": return Say("options.light");
        case "assist_hearts": return Say("options.play");
    }
    return "";
}

function NovaOptions_DrawRows(state, layout) {
    var ui = global.NovaUI, before = ui.alpha, list = state.list;
    var rows = NovaOptions_Rows(state), count = array_length(rows);
    // On a small screen the group headings give way first. A finger always has a full row.
    var groups = 0, above = 0;
    for (var i = 0; i < count; i++) {
        if (NovaOptions_Group(rows[i]) != "") groups++;
        if (i == state.focus) above = groups;
    }
    var inset = groups > 0 && !NovaTouch_There() ? 2 : 4, room = layout.list_h - inset * 2;
    var heading = groups > 0 ? clamp(floor((room - count * 18) / groups), 13, 18) : 0;
    var height = NovaList_RowHeight(count, room - groups * heading), focus = state.focus * height + above * heading;
    NovaList_Move(list, layout.list_x, layout.list_y + inset, layout.list_w, room, count * height + groups * heading, focus, height);
    var top = list.y - list.shown;
    for (var i = 0; i < count; i++) {
        var py = top + i * height, group = NovaOptions_Group(rows[i]);
        if (group != "") {
            ui.alpha = before * NovaList_Seen(list, py, heading);
            if (ui.alpha > 0) {
                var after = NovaUI_Text(layout.row_x + 2, py + heading / 2 - 7, group, 0.82, NovaGold);
                NovaUI_Line(after + 6, py + heading / 2, layout.value_right - after - 6, 0.38, NovaGold);
            }
            ui.alpha = before;
            top += heading;
            py += heading;
        }
        var seen = NovaList_Seen(list, py, height);
        if (seen <= 0) continue;
        var info = NovaOption_Info(rows[i]);
        ui.alpha = before * seen;
        var width = NovaOptions_NameWidth(info), rtl = beyond_right_to_left(info.label);
        // Leave a full space between the last ink of a Hebrew label and the selector arrow.
        if (rtl) width = min(width, layout.value_center - 50 - layout.row_x);
        var letters = NovaUI_Fitting(info.label, width, ui.lettering == NovaLettering.Clear ? 1 : 1.05);
        NovaUI_Row(layout.row_x + 7, py, width, height, info.label, i == state.focus, "", letters);
        if (info[$ "note"] != undefined) {
            var edge = layout.row_x + 7 + (rtl ? width : 0), offset = 6 + NovaUI_TextWidth(info.label, letters);
            NovaUI_Text(rtl ? edge - offset : edge + offset, py + height / 2 - 5.7, info.note, 0.85, NovaQuiet, rtl ? 1 : 0);
        }
        NovaOptions_DrawValue(rows[i], info, py + height / 2, i == state.focus);
        ui.alpha = before;
        if (list.hears) NovaTap_Option(state, i, rows[i], py, height);
        else if (info.kind == "volume") NovaTap_Bar(state, list, i, rows[i], py, height);
    }
    NovaList_DrawMore(list, layout.list_x + layout.list_w / 2, 1);
    NovaList_Cursor(list, layout.row_x, focus + 1, layout.row_w, height - 2, state.page == "list" ? 1 : 0.4);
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
    NovaUI_Row(layout.row_x + 7, 0, NovaOptions_NameWidth(info), high, info.label, true, "", NovaUI_Fitting(info.label, NovaOptions_NameWidth(info), 1.05));
    NovaOptions_DrawValue(row, info, high / 2, true);
    NovaUI_End();
}

function NovaOptions_DrawQuestion(state) {
    if (state.confirm == "hdr") return NovaHDR_DrawQuestion(state.confirm_focus);
    var question, detail = Say("options.restore.others_stay");
    switch (state.confirm == "device" ? (state.device == Input_Index.Gamepad ? "buttons" : "keys") : state.tabs[state.tab]) {
        case "buttons":
            question = Say("options.restore.buttons");
            detail = Say("options.restore.buttons.detail");
            break;
        case "keys":
            question = Say("options.restore.keys");
            detail = Say("options.restore.keys.detail");
            break;
        case "controls":
            question = Say("options.restore.controls");
            detail = NovaTouch_There() ? Say("options.restore.controls.touch") : Say("options.restore.controls.detail");
            break;
        case "game": question = state.custom ? Say("options.restore.custom") : Say("options.restore.game"); break;
        case "display": question = Say("options.restore.display"); break;
        case "audio": question = Say("options.restore.audio"); break;
        case "accessibility": question = Say("options.restore.accessibility"); break;
    }
    NovaMenu_Dialog(question, detail, state.confirm_focus);
}

// What is seen of them: another text means another page
function NovaOptions_Shown(state) { return "options " + (state.page == "layout" ? "list" : state.page) + string(state.tab) + (state.custom ? " custom" : "") + (state.page == "statistics" ? NovaStatistics_Shown(state.statistics) : ""); }

function NovaOptions_Draw(state, alpha = 1) {
    NovaTouch_SetUse(NovaTouchUse.Page); // also over the room behind the page that moves the buttons
    if (state.page == "statistics") {
        NovaMenu_Appear("statistics", alpha);
        NovaStatistics_Draw(state.statistics);
        return;
    }
    NovaUI_Keep();
    NovaMenu_Grow(NovaMenuList);
    var device = state.page == "device" || (state.page == "confirm" && state.confirm == "device");
    NovaMenu_Appear(device ? "options device" : state.page == "hdr" ? "options hdr" : "options", alpha);
    var moves = state.page == "layout", look = global.NovaOptionsLook, whole = global.NovaUI.alpha;
    if (moves) NovaOptions_Look("touch_layout", 100);
    var looks = moves || (state.page == "list" && current_time < look.until);
    if (look.motion != undefined && NovaUI_Move(look.motion, looks, 7) <= 0 && !looks) look.motion = undefined;
    global.NovaUI.alpha = whole * (1 - NovaOptions_Away());
    NovaMenu_Heading(NovaOptions_Trail(state));
    if (device) NovaRemap_Draw(state);
    else if (state.page == "hdr") NovaHDRPage_Draw(state.hdr);
    else {
        if (state.custom) {
            var files = global.NovaCustom;
            var found = Say("options.custom_found", {looks: files.pictures, songs: files.songs});
            NovaUI_Text(200, NovaOptions_Layout().tabs_y, found, NovaUI_Fitting(found, 315, 0.95), NovaGold, 0.5);
        } else NovaMenu_Tabs(NovaOptions_TabNames(state), state.tab, NovaOptions_Layout().tabs_y);
        NovaOptions_DrawList(state);
    }
    if (state.page == "confirm") NovaOptions_DrawQuestion(state);
    else if (NovaHDR_Comes()) NovaHDR_DrawComing();
    NovaOptions_DrawHints(state);
    if (moves) NovaTouchPage_Draw(whole * NovaOptions_Away());
    else {
        if (look.motion != undefined && NovaOption_Info(look.row).kind != "link") NovaOptions_DrawLooked(whole * NovaOptions_Away());
        if (looks) {
            // Whoever goes on tapping where L was must not press PAUSE there, if the player has put it to that place
            NovaTouch_SetUse(NovaTouchUse.Show);
            NovaTouch_Need([]);
        }
    }
    NovaUI_End();
}
