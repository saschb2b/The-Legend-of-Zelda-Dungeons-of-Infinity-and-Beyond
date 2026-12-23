// Which version this is, and the page that installs a newer one. These are functions of oMenu.
// The page only asks: a helper beside the game looks for the newest version, loads it, and installs it after the game has closed.
// The two talk through files in the folder of the saves.

#macro NovaUpdate_Rows 7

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
    Update.notes = notes;
    Update.lines = [];
    Update.page = 0;
    var layout = NovaMenu_Layout();
    var room_for = (layout.right - layout.left) / 0.75;
    var font = draw_get_font();
    draw_set_font(global.MenuFont);
    var paragraphs = string_split(notes, "\n");
    for (var p = 0; p < array_length(paragraphs); p++) {
        var words = string_split(paragraphs[p], " ");
        var line = "";
        for (var w = 0; w < array_length(words); w++) {
            var word = words[w];
            if (line != "" && string_width(line + " " + word) > room_for) {
                array_push(Update.lines, line);
                line = "";
            }
            // An address can be longer than a line
            while (string_width(word) > room_for) {
                var length = string_length(word) - 1;
                while (length > 1 && string_width(string_copy(word, 1, length)) > room_for) length--;
                array_push(Update.lines, string_copy(word, 1, length));
                word = string_delete(word, 1, length);
            }
            line = line == "" ? word : line + " " + word;
        }
        array_push(Update.lines, line);
    }
    draw_set_font(font);
}

function NovaUpdate_Footer() {
    if (Update.state == "checking" || Update.state == "downloading" || Update.state == "ready") return NovaMenu_FooterRow([], "Back");
    return NovaMenu_FooterRow([NovaHint_Select(Update.state == "available" ? "Install update" : "Check again", "Install update")], "Back");
}

function NovaUpdate_Draw() {
    NovaMenu_Frame(["Options", "About", "Updates"]);
    var layout = NovaMenu_Layout();
    var left = layout.left;
    var top = layout.y + 12;
    NovaMenu_Text("Installed: " + NovaUpdate_Told("installed"), left, top, false, 0.75);
    var available = NovaUpdate_Told("available");
    if (available != "") NovaMenu_Text("Available: " + available, left, top + 16, false, 0.75);
    if (Update.state == "available") {
        NovaMenu_Text("Restarts to install.", layout.right, top, false, 0.6, fa_right);
        NovaMenu_Text("Your saves stay.", layout.right, top + 16, false, 0.6, fa_right);
        NovaUpdate_WrapNotes();
        NovaMenu_Text("What's changed", left, top + 38);
        for (var row = 0; row < NovaUpdate_Rows; row++) {
            var index = Update.page * NovaUpdate_Rows + row;
            if (index < array_length(Update.lines)) NovaMenu_Text(Update.lines[index], left, top + 60 + row * 15, false, 0.75);
        }
        if (NovaUpdate_Pages() > 1) {
            var pages_y = layout.y + layout.height - 30;
            NovaMenu_Pager(148, 236, pages_y);
            NovaMenu_Text(string(Update.page + 1) + " / " + string(NovaUpdate_Pages()), 200, pages_y - 6, false, 0.75, fa_center);
        }
    } else {
        draw_set_halign(fa_left);
        draw_set_font(global.MenuFont_Innactive);
        draw_text_ext_transformed(left, top + 48, Update.message, 20, (layout.right - left) / 0.75, 0.75, 0.75, 0);
        var percent = NovaUpdate_Told("percent", -1);
        if (Update.state == "downloading" && percent >= 0) NovaMenu_Text(string(percent) + "%", left, top + 84);
    }
    NovaMenu_Footer(NovaUpdate_Footer());
}
