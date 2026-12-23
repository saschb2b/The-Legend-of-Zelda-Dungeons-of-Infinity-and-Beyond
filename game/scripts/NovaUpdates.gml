// Which version this is, and the page that installs a newer one. These are functions of oMenu.
// The page only asks: a helper beside the game looks for the newest version, loads it, and installs it after the game has closed.
// The two talk through files in the folder of the saves.

#macro NovaUpdate_Rows 8
#macro NovaUpdate_Width 318

// "v2.2.4". A build outside an installation has no such file and is called "dev".
global.NovaVersion = "dev";
if (file_exists("patch-version.txt")) {
    var version_file = file_text_open_read("patch-version.txt");
    var version = string_trim(file_text_read_string(version_file));
    file_text_close(version_file);
    if (version != "") global.NovaVersion = "v" + version;
}

// Small beside the hints of the title and of the main menu
function NovaVersion_Draw(px, py, alpha, color) {
    draw_set_alpha(alpha);
    draw_set_font(global.MenuFont_Innactive);
    draw_set_halign(fa_left);
    draw_set_valign(fa_middle);
    draw_set_color(color);
    draw_text_transformed(px, py, global.NovaVersion, 0.75, 0.75, 0);
    draw_set_valign(fa_top);
    draw_set_color(c_white);
    draw_set_alpha(1);
}

function NovaUpdate_State() {
    return {open: false, id: "", ticks: 0, page: 0, notes: "", lines: [], state: "idle", message: "", status: {}};
}

function NovaUpdate_Set(state, message) {
    Update.state = state;
    Update.message = message;
}

function NovaUpdate_Request(action, keep_id = false) {
    if (!keep_id) Update.id = string(current_time) + "-" + string(irandom(1000000));
    var handle = file_text_open_write("nova-update-request.tmp");
    file_text_write_string(handle, json_stringify({id: Update.id, action: action}));
    file_text_close(handle);
    if (file_exists("nova-update-request.json")) file_delete("nova-update-request.json");
    file_rename("nova-update-request.tmp", "nova-update-request.json");
    Update.ticks = 0;
}

function NovaUpdate_Check() {
    NovaUpdate_Set("checking", "Checking for updates...");
    NovaUpdate_Request("check");
}

function NovaUpdate_Open() {
    Update.open = true;
    Update.page = 0;
    NovaUpdate_Check();
    input_clear_momentary(true);
}

// Reads the helper's answer. One that cannot be read leaves the page as it is, so it can still be closed.
function NovaUpdate_Poll() {
    if (!file_exists("nova-update-status.json")) return;
    var handle = file_text_open_read("nova-update-status.json");
    var contents = file_text_read_string(handle);
    file_text_close(handle);
    try {
        var status = json_parse(contents);
        if (is_struct(status) && variable_struct_exists(status, "id") && status.id == Update.id) {
            Update.status = status;
            NovaUpdate_Set(status.state, status.message);
        }
    } catch (error) {
    }
}

// Something the helper may have told
function NovaUpdate_Told(name, otherwise = "") {
    return variable_struct_exists(Update.status, name) ? variable_struct_get(Update.status, name) : otherwise;
}

function NovaUpdate_Pages() { return max(1, ceil(array_length(Update.lines) / NovaUpdate_Rows)); }

function NovaUpdate_Step(close) {
    if (close) {
        NovaUpdate_Request("cancel");
        Update.open = false;
        input_clear_momentary(true);
        return;
    }
    Update.ticks++;
    if (Update.ticks mod 10 == 0) NovaUpdate_Poll();
    switch (Update.state) {
        case "available":
            NovaUpdate_WrapNotes();
            var turn = (input_check_pressed("nova_bag_next") || input_check_pressed("right")) - (input_check_pressed("nova_bag_previous") || input_check_pressed("left"));
            Update.page = clamp(Update.page + turn, 0, NovaUpdate_Pages() - 1);
            break;
        case "checking": case "downloading":
            if (Update.ticks > 60 * (Update.state == "checking" ? 30 : 420)) {
                NovaUpdate_Request("cancel");
                NovaUpdate_Set("error", "Update timed out. Please try again.");
            }
            break;
        case "ready":
            NovaUpdate_Request("restart", true);
            game_end();
            return;
    }
    if (!input_check_pressed("menu_input")) return;
    if (Update.state == "available") {
        NovaUpdate_Set("downloading", "Downloading update...");
        NovaUpdate_Request("install");
    } else if (Update.state != "checking" && Update.state != "downloading") NovaUpdate_Check();
    input_clear_momentary(true);
}

// Breaks the release notes into lines of the page
function NovaUpdate_WrapNotes() {
    var notes = NovaUpdate_Told("notes");
    if (notes == "") notes = "No release notes were provided.";
    if (notes == Update.notes) return;
    NovaUI_Init();
    Update.notes = notes;
    Update.lines = NovaUI_Lines(string_replace_all(string_replace_all(notes, "{", "("), "}", ")"), NovaUpdate_Width, 0.95);
    Update.page = 0;
}

function NovaUpdate_Draw() {
    var menu = NovaMenu_Layout();
    var left = menu.left + 16;
    var right = menu.right - 16;
    NovaMenu_Heading("Updates");
    NovaUI_Panel(menu.left, menu.top, menu.width, 40);
    var available = NovaUpdate_Told("available");
    var py = menu.top + (available == "" ? 13 : 6);
    NovaUI_Text(left, py, "Installed", 0.9, NovaQuiet);
    NovaUI_Text(left + 56, py - 1, NovaUpdate_Told("installed", global.NovaVersion), 1, c_white);
    if (available != "") {
        NovaUI_Text(left, py + 15, "Available", 0.9, NovaQuiet);
        NovaUI_Text(left + 56, py + 14, available, 1, NovaGold);
    }
    if (Update.state == "available") {
        NovaUI_Text(right, menu.top + 6, "Restarts to install.", 0.9, NovaCream, 1);
        NovaUI_Text(right, menu.top + 21, "Your saves stay.", 0.9, NovaCream, 1);
    }

    var top = menu.top + 48;
    NovaUI_Panel(menu.left, top, menu.width, menu.bottom - top);
    if (Update.state == "available") NovaUpdate_DrawNotes(left, right, top + 7);
    else NovaUpdate_DrawState(left, right, top);

    var prompts = [];
    if (Update.state == "available") array_push(prompts, NovaHint_Select("Install"));
    else if (Update.state != "checking" && Update.state != "downloading" && Update.state != "ready") array_push(prompts, NovaHint_Select("Check again"));
    NovaMenu_Hints(prompts);
}

function NovaUpdate_DrawNotes(left, right, py) {
    NovaUpdate_WrapNotes();
    NovaUI_Text(left, py, "What's new", 1.1, NovaGold);
    var pages = NovaUpdate_Pages();
    if (pages > 1) {
        var next = NovaBinding("nova_bag_next");
        var px = right - NovaUI_GlyphWidth(next, 15);
        NovaUI_Glyph(next, px, py + 8, 15);
        NovaUI_Text(px - 22, py + 1, string(Update.page + 1) + " / " + string(pages), 0.9, NovaCream, 0.5);
        var previous = NovaBinding("nova_bag_previous");
        NovaUI_Glyph(previous, px - 44 - NovaUI_GlyphWidth(previous, 15), py + 8, 15);
    }
    for (var row = 0; row < NovaUpdate_Rows; row++) {
        var index = Update.page * NovaUpdate_Rows + row;
        if (index < array_length(Update.lines)) NovaUI_Text(left, py + 20 + row * 16, Update.lines[index], 0.95, NovaCream);
    }
}

// What is going on: a search, a download with its bar, or the result
function NovaUpdate_DrawState(left, right, top) {
    var busy = Update.state == "checking" || Update.state == "downloading" || Update.state == "ready";
    var lines = NovaUI_Lines(Update.message, right - left - 20, 1.1);
    var py = top + 62 - array_length(lines) * 9;
    for (var i = 0; i < array_length(lines); i++) NovaUI_Text(200, py + i * 18, lines[i], 1.1, Update.state == "error" ? NovaKeyWord : c_white, 0.5);
    py += array_length(lines) * 18 + 10;
    var percent = NovaUpdate_Told("percent", -1);
    if (Update.state == "downloading" && percent >= 0) {
        NovaUI_Bar(90, py, 220, 8, percent / 100);
        NovaUI_Text(200, py + 13, string(percent) + " %", 1, NovaGold, 0.5);
    } else if (busy) {
        // Three small lights, one after the other
        for (var i = 0; i < 3; i++) NovaUI_Fill(200 + (i - 1) * 14 - 3, py + 2, 6, 6, NovaGold, 0.25 + 0.75 * max(0, sin(current_time / 260 - i * 0.9)), 3);
    }
}
