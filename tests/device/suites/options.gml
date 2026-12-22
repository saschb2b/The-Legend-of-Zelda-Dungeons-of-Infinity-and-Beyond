// The shared Options screen from the adventure menu: tabs, settings, Defaults, remapping and layout.
function OptionsPress(verb) {
    PressEvent(oMenu, verb, oMenu, ev_step, ev_step_normal);
}
function OptionsOpenTab(name, focus = 0) {
    var state = oMenu.NovaOptions;
    state.page = "list";
    state.tab = array_get_index(state.tabs, name);
    state.focus = focus;
    return state;
}
function OptionsIni(section, key) {
    ini_open("options.ini");
    var value = ini_read_real(section, key, -1);
    ini_close();
    return value;
}

// The tests run in order through one visit to Options on a fixture player.
Suite("Options", "menu", function() {
    BeforeAll(function() {
        OptionsUsers = global.Users;
        OptionsUserIndex = global.UserIndex;
        OptionsInput = input_profile_get();
        OptionsAudio = [global.MusicVol, global.SFXVol, global.Gore, global.CanSkipTitle, global.NovaVibration];
        global.Users = [ProfileFixture("LINK", 0, 4, 3.5, 5), new User_Create(), new User_Create(), new User_Create(), new User_Create()];
        global.UserIndex = 0;
        input_profile_set("gamepad");
        with (oMenu) { NovaGo("home", 0); NovaOptions = global.NovaOptionsState("title"); }
    });
    Test("home opens Options on its first tab", function() {
        var rows = oMenu.NovaHomeRows();
        oMenu.NovaFocus = array_get_index(rows, "Options");
        OptionsPress("menu_input");
        var state = oMenu.NovaOptions;
        Check("home opens the Options list", oMenu.NovaPage == "options" && state.page == "list" && state.tab == 0);
        Check("title Options ends with Assist and About", array_length(state.tabs) == 6 && state.tabs[4] == "Assist" && state.tabs[5] == "About");
    });
    Test("the shoulders wrap between tabs and each tab keeps its row", function() {
        var state = oMenu.NovaOptions;
        OptionsPress("nova_bag_previous");
        Check("left shoulder wraps to the last tab", state.tab == 5);
        OptionsPress("nova_bag_next");
        Check("right shoulder wraps to the first tab", state.tab == 0);
        OptionsOpenTab("Audio", 1);
        OptionsPress("nova_bag_next");
        OptionsPress("nova_bag_previous");
        Check("tabs remember their highlighted row", state.tab == 2 && state.focus == 1);
    });
    Test("rows wrap in both directions", function() {
        var state = OptionsOpenTab("Audio", 2);
        OptionsPress("down");
        Check("rows wrap downward", state.focus == 0);
        OptionsPress("up");
        Check("rows wrap upward", state.focus == 2);
    });
    Test("right and confirm change a toggle", function() {
        OptionsOpenTab("Game", 0);
        global.Users[0].Prefs[4] = true;
        OptionsPress("right");
        Check("right changes a toggle", !global.Users[0].Prefs[4]);
        OptionsPress("menu_input");
        Check("confirm changes a toggle", global.Users[0].Prefs[4]);
    });
    Test("Display settings apply at once and are stored for the device", function() {
        OptionsOpenTab("Display", 0);
        var rows = global.NovaOptionRows("Display");
        Check("the HD-2D view is offered where the player can draw it", array_contains(rows, "hd2d") == NovaHD_Native());
        if (NovaHD_Native()) {
            OptionsPress("right");
            Check("the HD-2D view is stored for the device", global.NovaHDView && OptionsIni("Display", "HD2D") == 1);
            OptionsPress("left");
            Check("the HD-2D view turns off again", !global.NovaHDView && OptionsIni("Display", "HD2D") == 0);
            OptionsPress("down");
            global.NovaOptionSet("hd2d_blur", 5);
            OptionsPress("left");
            Check("HD-2D blur is stored for the device", global.NovaHDBlur == 4 && OptionsIni("Display", "HD2DBlur") == 4);
            OptionsPress("right");
            OptionsPress("down");
        }
        global.Users[0].Prefs[3] = false;
        OptionsPress("left");
        Check("CRT changes immediately for this player", global.Users[0].Prefs[3]);
        OptionsPress("down");
        OptionsPress("right");
        Check("square pixels are stored for the device", global.NovaSquarePixels && OptionsIni("Display", "SquarePixels") == 1
            && global.NovaHUDLayout(1920, 1080).world_width == round(1080 * 8 / 7));
        OptionsPress("left");
        Check("square pixels turn off again", !global.NovaSquarePixels && OptionsIni("Display", "SquarePixels") == 0);
        OptionsPress("down");
        OptionsPress("right");
        Check("integer scaling is stored for the device", global.NovaIntegerScale && OptionsIni("Display", "IntegerScale") == 1
            && global.NovaHUDLayout(1920, 1080).world_height == 896);
        OptionsPress("left");
        Check("integer scaling turns off again", !global.NovaIntegerScale && OptionsIni("Display", "IntegerScale") == 0);
        OptionsPress("down");
        OptionsPress("right");
        Check("blood setting is stored for the device", !global.Gore && OptionsIni("Preferences", "Gore") == 0);
    });
    Test("vibration strength persists and zero cancels the preview", function() {
        OptionsOpenTab("Audio", 2);
        global.NovaOptionSet("vibration", 1);
        OptionsPress("right");
        Check("vibration saves on change", global.NovaVibration == 2 && OptionsIni("Audio", "Vibration") == 2);
        repeat (3) OptionsPress("left");
        Check("silent at zero", global.NovaVibration == 0 && global.NovaPulsePad == -1 && OptionsIni("Audio", "Vibration") == 0);
    });
    Test("music volume steps between zero and ten", function() {
        OptionsOpenTab("Audio", 0);
        global.Users[0].Prefs[1] = true;
        global.MusicVol = 0.7;
        OptionsPress("right");
        Check("music volume rises by one step", global.NovaOptionGet("music") == 8 && abs(global.MusicVol - 0.8) < 0.001 && abs(OptionsIni("Audio", "MusicVol") - 0.8) < 0.001);
        for (var i = 0; i < 4; i++) OptionsPress("right");
        Check("music volume stops at ten", global.NovaOptionGet("music") == 10);
        for (var i = 0; i < 12; i++) OptionsPress("left");
        Check("music volume zero mutes the player", global.NovaOptionGet("music") == 0 && !global.Users[0].Prefs[1] && global.MusicVol > 0);
        OptionsPress("right");
        Check("raising muted music restores sound", global.NovaOptionGet("music") == 1 && global.Users[0].Prefs[1]);
        OptionsPress("menu_input");
        Check("confirm leaves a volume unchanged", global.NovaOptionGet("music") == 1);
    });
    Test("Defaults restores one tab after confirmation", function() {
        var state = oMenu.NovaOptions;
        OptionsPress("item");
        Check("Defaults asks before restoring a tab", state.page == "confirm" && state.confirm == "tab" && state.confirm_focus == 0);
        OptionsPress("menu_input");
        Check("Cancel keeps the current settings", state.page == "list" && global.NovaOptionGet("music") == 1);
        OptionsPress("item");
        OptionsPress(global.NovaCloseVerb());
        Check("Close leaves the confirmation unchanged", state.page == "list" && global.NovaOptionGet("music") == 1);
        global.Users[0].Prefs[0] = false;
        OptionsPress("item");
        OptionsPress("down");
        OptionsPress("menu_input");
        Check("Restore defaults resets only the current tab", state.page == "list" && global.NovaOptionGet("music") == 7 && global.NovaOptionGet("sfx") == 10 && global.NovaVibration == 5 && !global.Gore);
    });
    Test("Assist toggles apply at once, belong to one player and restore with Defaults", function() {
        var state = OptionsOpenTab("Assist", 0);
        global.NovaAssistForget(0);
        global.NovaAssistForget(1);
        OptionsPress("right");
        Check("right turns Infinite hearts on", global.NovaAssistOn("hearts") && !global.NovaAssistOn("rupees"));
        OptionsPress("down");
        OptionsPress("menu_input");
        Check("confirm turns Infinite rupees on", global.NovaAssistOn("rupees"));
        ini_open("nova-menu.ini");
        var stored = ini_read_real("Assist", "Player0Hearts", 0) == 1 && ini_read_real("Assist", "Player0Rupees", 0) == 1;
        ini_close();
        Check("assists are stored under the player", stored);
        global.UserIndex = 1;
        Check("another player keeps assists off", !global.NovaAssistOn("hearts") && !global.NovaAssistOn("rupees") && global.NovaOptionGet("assist_hearts") == 0);
        global.UserIndex = 0;
        Check("switching back restores the player's assists", global.NovaAssistOn("hearts") && global.NovaOptionGet("assist_rupees") == 1);
        OptionsPress("item");
        OptionsPress("down");
        OptionsPress("menu_input");
        Check("Defaults turns both assists off", state.page == "list" && !global.NovaAssistOn("hearts") && !global.NovaAssistOn("rupees"));
        global.NovaAssistForget(0);
    });
    Test("Controls groups the actions and keeps the menu buttons fixed", function() {
        var state = oMenu.NovaOptions;
        OptionsOpenTab("Controls", 1);
        // Kept until the gamepad test below restores them.
        OptionsKeyboard = input_profile_export("keyboard");
        OptionsGamepad = input_profile_export("gamepad");
        input_profile_reset_bindings("keyboard");
        input_profile_reset_bindings("gamepad");
        Check("Controls shows Default for untouched bindings", !global.NovaRemapCustom(0) && !global.NovaRemapCustom(1));
        OptionsPress("menu_input");
        var items = global.NovaRemapItems(1);
        Check("Keyboard opens on its first action", state.page == "device" && state.device == 1 && items[state.bind_focus].kind == "action" && items[state.bind_focus].verb == "up");
        var trail = global.NovaOptionsTrail(state);
        Check("device page names its place in Options", array_length(trail) == 3 && trail[0] == "Options" && trail[1] == "Controls" && trail[2] == "Keyboard");
        var fixed_ok = true;
        var headers = 0;
        for (var i = 0; i < array_length(items); i++) {
            if (items[i].kind == "header") headers++;
            if (items[i].kind == "fixed") fixed_ok = fixed_ok && (items[i].verb == "nova_confirm" || items[i].verb == "nova_back" || items[i].verb == "menu_access");
            if (items[i].kind == "action") fixed_ok = fixed_ok && items[i].verb != "menu_access" && items[i].verb != "menu_input";
        }
        Check("keyboard actions are grouped and menu buttons stay fixed", headers == 5 && fixed_ok);
    });
    Test("navigation skips headings and fixed buttons", function() {
        var state = oMenu.NovaOptions;
        var items = global.NovaRemapItems(1);
        var visited = true;
        for (var i = 0; i < array_length(items); i++) {
            OptionsPress("down");
            var kind = items[state.bind_focus].kind;
            visited = visited && (kind == "action" || kind == "reset");
        }
        Check("navigation skips headings and fixed buttons", visited);
    });
    Test("the binding list wraps and scrolls", function() {
        var state = oMenu.NovaOptions;
        var items = global.NovaRemapItems(1);
        OptionsOpenTab("Controls", 1);
        OptionsPress("menu_input");
        OptionsPress("up");
        Check("moving up from the first action wraps to Restore all defaults", items[state.bind_focus].kind == "reset");
        var list = global.NovaRemapRows(state);
        var row = list.rows[state.bind_focus];
        Check("scrolling keeps the last row visible", state.bind_scroll > 0 && row.y - state.bind_scroll >= 0 && row.y + row.height - state.bind_scroll <= list.visible);
        OptionsPress("menu_input");
        Check("Restore all defaults does nothing when nothing changed", state.page == "device");
        OptionsPress("down");
        Check("moving down wraps to the first action and scrolls back", items[state.bind_focus].verb == "up" && state.bind_scroll == 0);
    });
    Test("Remap changes only the chosen action and marks it", function() {
        var state = oMenu.NovaOptions;
        var items = global.NovaRemapItems(1);
        while (items[state.bind_focus].kind != "action" || items[state.bind_focus].verb != "sword") OptionsPress("down");
        var footer_plain = global.NovaOptionsFooter(state);
        Check("an unchanged action offers Remap and Back", array_length(footer_plain) == 2 && footer_plain[0].label == "Remap" && footer_plain[1].label == "Back");
        OptionsPress("menu_input");
        Check("Remap waits for one new key", state.capture && global.NovaRemapping);
        var footer_capture = global.NovaOptionsFooter(state);
        Check("a waiting remap offers only Cancel", array_length(footer_capture) == 1 && footer_capture[0].label == "Cancel");
        global.NovaRemapSuccess(input_binding_key(ord("Q")));
        Check("one key changes only its action", !state.capture && !global.NovaRemapping && input_binding_get("sword", 0, 0, "keyboard").__value == ord("Q") && input_binding_get("item", 0, 0, "keyboard").__value == ord("Z"));
        Check("a changed action is marked and saved", global.NovaRemapChanged("sword", 1) && global.NovaRemapCustom(1) && json_stringify(global.Users[0].InputProfile_Keyboard) == input_profile_export("keyboard") && string_pos("Sword changed", state.notice) == 1);
        var footer_changed = global.NovaOptionsFooter(state);
        Check("a changed action offers Reset first", footer_changed[0].label == "Reset" && footer_changed[1].label == "Remap");
    });
    Test("a key in use swaps actions and Reset restores one", function() {
        var state = oMenu.NovaOptions;
        OptionsPress("down");
        OptionsPress("menu_input");
        global.NovaRemapSuccess(input_binding_key(ord("Q")));
        Check("a key already in use swaps with the other action", input_binding_get("item", 0, 0, "keyboard").__value == ord("Q") && input_binding_get("sword", 0, 0, "keyboard").__value == ord("Z") && string_pos("Sword took its old key", state.notice) > 0);
        OptionsPress("up");
        OptionsPress("item");
        Check("Reset restores only the highlighted action", input_binding_get("sword", 0, 0, "keyboard").__value == vk_control && input_binding_get("item", 0, 0, "keyboard").__value == ord("Q") && !global.NovaRemapChanged("sword", 1));
    });
    Test("Pause and timeouts cancel a remap without changes", function() {
        var state = oMenu.NovaOptions;
        var before_cancel = input_profile_export("keyboard");
        OptionsPress("menu_input");
        OptionsPress("menu_access");
        Check("Pause cancels without changing the action", !state.capture && !global.NovaRemapping && input_profile_export("keyboard") == before_cancel && state.notice == "Cancelled.");
        OptionsPress("menu_input");
        global.NovaRemapFailure(-10);
        Check("an ignored input keeps waiting", state.capture && global.NovaRemapping);
        global.NovaRemapFailure(-20);
        Check("a timeout leaves the action unchanged", !state.capture && !global.NovaRemapping && input_profile_export("keyboard") == before_cancel && string_pos("Nothing pressed", state.notice) == 1);
    });
    Test("Restore all defaults asks first and resets every key", function() {
        var state = oMenu.NovaOptions;
        var items = global.NovaRemapItems(1);
        OptionsPress("up");
        while (items[state.bind_focus].kind != "reset") OptionsPress("up");
        OptionsPress("menu_input");
        Check("Restore all defaults asks first", state.page == "confirm" && state.confirm == "device");
        OptionsPress("down");
        OptionsPress("menu_input");
        Check("Restore all defaults returns every key", state.page == "device" && !global.NovaRemapCustom(1));
        OptionsPress(global.NovaCloseVerb());
        Check("Back returns from a device page to the list", state.page == "list" && state.tab == 3 && state.focus == 1);
    });
    Test("gamepad Item can take B while menu Back stays on B", function() {
        var state = oMenu.NovaOptions;
        OptionsOpenTab("Controls", 0);
        OptionsPress("menu_input");
        var pad_items = global.NovaRemapItems(0);
        while (pad_items[state.bind_focus].kind != "action" || pad_items[state.bind_focus].verb != "item") OptionsPress("down");
        OptionsPress("menu_input");
        global.NovaRemapSuccess(input_binding_gamepad_button(gp_face1));
        Check("gamepad Item can take B and Sword swaps to X", global.NovaGlyph(input_binding_get("item", 0, 0, "gamepad")) == 1 && global.NovaGlyph(input_binding_get("sword", 0, 0, "gamepad")) == 2);
        Check("menu Back stays on B after gameplay moves", global.NovaGlyph(global.NovaBinding("nova_back", "gamepad")) == 1 && global.NovaGlyph(global.NovaBinding("nova_confirm", "gamepad")) == 0);
        Check("Gamepad shows Custom after a change", global.NovaRemapCustom(0));
        OptionsPress(global.NovaCloseVerb());
        input_profile_import(OptionsKeyboard, "keyboard");
        input_profile_import(OptionsGamepad, "gamepad");
        User_SaveControls();
    });
    Test("Credits opens from About and About has no defaults", function() {
        var state = oMenu.NovaOptions;
        OptionsOpenTab("About", 1);
        OptionsPress("menu_input");
        Check("Credits opens from About", oMenu.NovaPage == "credits");
        OptionsPress(global.NovaCloseVerb());
        Check("Credits returns to its About row", oMenu.NovaPage == "options" && state.tab == 5 && state.focus == 1);
        OptionsPress("item");
        Check("About has no defaults", state.page == "list");
    });
    Test("breadcrumbs fit the header", function() {
        draw_set_font(global.MenuFont_Innactive);
        var menu = global.NovaMenuLayout();
        var trails = [["Options", "Controls", "Keyboard"], ["Options", "Controls", "Gamepad"], ["Options", "About", "Updates"], ["Options", "About", "Credits"]];
        for (var t = 0; t < array_length(trails); t++) {
            var parts = global.NovaMenuTitleParts(trails[t]);
            var last_part = parts[array_length(parts) - 1];
            Check("breadcrumb fits the header: " + trails[t][2] + " " + trails[t][1], last_part.current && last_part.x + last_part.width <= menu.x + menu.width - 8);
        }
    });
    Test("default gamepad bindings all draw as glyphs", function() {
        var glyphs = true;
        for (var i = 0; i < global.BindingIconCount[0]; i++) glyphs = glyphs && global.NovaGlyph(global.NovaBinding(GetInputVerbStr(global.BindingVerbs[0][i]), "gamepad")) >= 0;
        Check("default gamepad bindings all draw as glyphs", glyphs);
    });
    Test("the dialog, binding list and tab strip fit the panel", function() {
        var state = oMenu.NovaOptions;
        draw_set_font(global.MenuFont_Innactive);
        var layout = global.NovaOptionsLayout();
        var menu = global.NovaMenuLayout();
        var tabs = global.NovaOptionsTabs(state);
        var dialog = global.NovaOptionsDialog();
        Check("confirmation dialog sits inside the Options panel", dialog.x > menu.x && dialog.x + dialog.width < menu.x + menu.width && dialog.y > layout.rule_y && dialog.y + dialog.height < layout.help_rule_y);
        Check("binding list stays between the tabs and the help text", layout.list_top > layout.rule_y && layout.list_bottom < layout.help_rule_y);
        Check("tab strip fits between the shoulder glyphs", tabs[0].x >= 64 && tabs[array_length(tabs) - 1].x + tabs[array_length(tabs) - 1].width <= 336.01);
    });
    Test("help and labels fit every option row", function() {
        var state = oMenu.NovaOptions;
        draw_set_font(global.MenuFont_Innactive);
        var layout = global.NovaOptionsLayout();
        var menu = global.NovaMenuLayout();
        for (var t = 0; t < array_length(state.tabs); t++) {
            var tab_rows = global.NovaOptionRows(state.tabs[t]);
            for (var r = 0; r < array_length(tab_rows); r++) {
                var info = global.NovaOptionInfo(tab_rows[r]);
                var line = string_height("A") + 4;
                var lines = string_height_ext(info.help, line, layout.help_width / 0.6) / line;
                Check("help fits in two lines: " + tab_rows[r], lines <= 2.01 && layout.help_y + lines * line * 0.6 <= menu.y + menu.height - 2);
                Check("label clears its value: " + tab_rows[r], layout.label_x + string_width(info.label) * 0.9 < layout.arrow_left - 8);
            }
            Check("tab rows stay above the help text: " + state.tabs[t], layout.rows_y + array_length(tab_rows) * global.NovaOptionRowHeight(array_length(tab_rows)) <= layout.help_rule_y);
        }
    });
    Test("each tab's footer fits and orders its actions", function() {
        var state = oMenu.NovaOptions;
        draw_set_font(global.MenuFont_Innactive);
        var menu = global.NovaMenuLayout();
        for (var device = 0; device < 2; device++) {
            var device_name = device == 0 ? "gamepad" : "keyboard";
            input_profile_set(device_name);
            var cases = [["Audio", 0, "Change", "Defaults"], ["Controls", 0, "Defaults", "Select"], ["About", 0, "Select", "Close"]];
            for (var c = 0; c < array_length(cases); c++) {
                OptionsOpenTab(cases[c][0], cases[c][1]);
                var hints = global.NovaOptionsFooter(state);
                var last = hints[array_length(hints) - 1];
                Check("Options footer fits " + cases[c][0] + " with the " + device_name, hints[0].x >= menu.footer_left - 0.01 && last.right <= menu.footer_right + 0.01 && last.label == "Close");
                Check("Options footer order " + cases[c][0] + " with the " + device_name, hints[0].label == cases[c][2] && hints[1].label == cases[c][3]);
            }
        }
    });
    Test("Change shows distinct D-pad glyphs", function() {
        var state = oMenu.NovaOptions;
        input_profile_set("gamepad");
        OptionsOpenTab("Audio", 0);
        var footer = global.NovaOptionsFooter(state);
        var change = footer[0];
        Check("Change shows distinct D-pad glyphs", global.NovaGlyph(change.binding) == 13 && global.NovaGlyph(change.binding2) == 14);
    });
    Test("Close returns to the home Options row", function() {
        OptionsOpenTab("Game", 0);
        OptionsPress(global.NovaCloseVerb());
        var home_rows = oMenu.NovaHomeRows();
        Check("Close returns to the home Options row", oMenu.NovaPage == "home" && home_rows[oMenu.NovaFocus] == "Options");
        global.MusicVol = OptionsAudio[0];
        global.SFXVol = OptionsAudio[1];
        global.Gore = OptionsAudio[2];
        global.CanSkipTitle = OptionsAudio[3];
        global.NovaOptionSet("vibration", OptionsAudio[4]);
        global.NovaOptionWrite("Audio", "MusicVol", OptionsAudio[0]);
        global.NovaOptionWrite("Audio", "SFXVol", OptionsAudio[1]);
        global.NovaOptionWrite("Preferences", "Gore", OptionsAudio[2]);
        global.NovaOptionWrite("Preferences", "CanSkipTitle", OptionsAudio[3]);
        global.Users = OptionsUsers;
        global.UserIndex = OptionsUserIndex;
        User_Save();
        User_UpdateMusicSFX();
        input_profile_set(OptionsInput);
        with (oMenu) { NovaOptions = global.NovaOptionsState("title"); NovaGo("home", 0); }
    });
});
