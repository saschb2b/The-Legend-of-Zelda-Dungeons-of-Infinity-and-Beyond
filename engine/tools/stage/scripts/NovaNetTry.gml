// Several programs that play one adventure over a line (engine/tests/friends.py). Whoever comes in gets the host's game and with it this stage, so both of
// them carry out the same commands in the same steps, and each looks whether it is meant. What only one of them knows (beyond_net_state,
// beyond_net_host) must never get into a variable, or the two games differ.
//   net invite           the host invites, and whoever knocks may come in
//   net leave WHO        that one goes: 0 the host, 1 to 3 a guest
//   net direct           two who play by themselves press their buttons in both programs, and not over the line: that makes them late, and they miss doors.
//                        The wire knows no button any more then, or it would let go of all of them before a hero looks
//   net trace            from now on a line in every step: whoever has moved, come or gone. The first line that is not the same in both logs tells who differs
//   net tell             how many heroes there are, and what this program knows of the other one. Only the log hears it
//   net likes FROM TO    in each of these steps a line for everything that there is, with all of its variables, and for each global one: `friends.py likes` compares them

global.NovaNetLets = false;
global.NovaNetDirect = false;
global.NovaNetLikes = [-1, -1];
global.NovaNetTrace = undefined;

function NovaNet_Do(words) {
    switch (words[2]) {
        case "invite":
            global.NovaNetLets = true;
            beyond_net_invite("Host");
            return "invites";
        case "leave":
            if (beyond_net_place() == real(words[3])) beyond_net_leave();
            return "hero " + words[3] + " leaves";
        case "direct":
            global.NovaNetDirect = true;
            array_resize(NovaPartyWire_Verbs(), 0);
            return "no button of theirs goes over the line";
        case "tell":
            show_debug_message("Together: heroes " + string(beyond_party_size()) + ", " + (beyond_net_host() ? "host" : "no host") + ", " + beyond_net_state() + " " + beyond_net_why());
            return "tells";
        case "trace":
            global.NovaNetTrace = {places: {}, order: ""};
            return "tells who moves";
        case "likes":
            global.NovaNetLikes = [real(words[3]), real(words[4])];
            return "tells everything";
    }
    throw "net knows no " + words[2];
}
function NovaNet_Step(frame) {
    if (global.NovaNetLets) for (var i = 1; i < 4; i++) if (beyond_net_state(i) == "knocking") {  // as whoever presses "Yes" on the page that asks him
        beyond_net_answer(i, true);
        with (oMenu_Game) if (Together.page == "knock") NovaPause_Close();
    }
    if (frame >= global.NovaNetLikes[0] && frame <= global.NovaNetLikes[1]) NovaNet_Likes(frame);
    if (global.NovaNetTrace != undefined && beyond_party_size() > 1) NovaNet_Trace(frame);
}

function NovaNet_Trace(frame) {
    var trace = global.NovaNetTrace, places = {}, order = "", text = "", before = beyond_party_now();
    for (var who = 0; who >= 0; who = beyond_party_next(who)) {
        beyond_party_turn(who);
        with (all) {
            var name = string(real(id));
            if (places[$ name] != undefined) continue;
            var place = string_format(x, 1, 4) + "," + string_format(y, 1, 4);
            order += name + " ";
            places[$ name] = place;
            if (trace.places[$ name] != place) text += " " + string_delete(object_get_name(object_index), 1, 1) + "#" + name + ":" + place;
        }
    }
    beyond_party_turn(before);
    order = string_copy(md5_string_utf8(order), 1, 8);
    if (order != trace.order) text += " order " + order;
    trace.places = places;
    trace.order = order;
    show_debug_message("[trace] " + string(frame) + text);
}
function NovaNet_Short(what) {
    var text = string(what);
    return string_length(text) > 400 ? string_copy(text, 1, 200) + "... " + string(string_length(text)) + " letters, " + md5_string_utf8(text) : text;
}
function NovaNet_Likes(frame) {
    var before = beyond_party_now();
    for (var who = 0; who >= 0; who = beyond_party_next(who)) {
        beyond_party_turn(who);
        with (all) {
            var text = string(x) + "," + string(y) + " depth " + string(depth) + " sprite " + string(sprite_index) + " " + string(image_index) + " speed " + string(speed), names = variable_instance_get_names(id);
            array_sort(names, true);
            for (var i = 0; i < array_length(names); i++) text += "  " + names[i] + "=" + NovaNet_Short(variable_instance_get(id, names[i]));
            show_debug_message("[like] " + string(frame) + " hero " + string(who) + " " + object_get_name(object_index) + " " + string(real(id)) + " " + text);
        }
    }
    beyond_party_turn(before);
    var globals = variable_instance_get_names(global);
    array_sort(globals, true);
    for (var i = 0; i < array_length(globals); i++) show_debug_message("[like] " + string(frame) + " global " + globals[i] + " " + NovaNet_Short(variable_instance_get(global, globals[i])));
}

// A copy from another graphics driver can have different numbers for the same uniforms.
// Give the copy wrong numbers even when the tour runs on one device.
function NovaNet_CheckUI(away) {
    NovaUI_Init();
    var ui = global.NovaUI, letters = ui.letters;
    ui.panel.glass = -2;
    ui.letters_u.size = -2;
    ui.sprite_u.body = -2;
    ui.serif_edge = -2;
    NovaStage_Init();
    NovaParchment_Init();
    global.NovaStage.tone = -2;
    global.NovaParchment.sheet = -2;
    NovaPartyWire_Restore(away);
    NovaStage_Init();
    NovaParchment_Init();
    ui = global.NovaUI;
    if (ui.panel.glass != shader_get_uniform(shd_NovaPanel, "u_Glass") ||
        ui.letters_u.size != shader_get_uniform(shd_NovaLetters, "u_Size") ||
        ui.sprite_u.body != shader_get_uniform(shd_NovaSprite, "u_Body") ||
        ui.serif_edge != shader_get_uniform(shd_NovaSerif, "u_Edge") ||
        global.NovaStage.tone != shader_get_uniform(shd_NovaSoft, "u_Tone") ||
        global.NovaParchment.sheet != shader_get_uniform(shd_NovaParchment, "u_Sheet")) throw "the menu kept the other device's uniform numbers";
    if (ui.letters != letters) throw "the menu made its font again";
}
