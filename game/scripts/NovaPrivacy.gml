// Stream privacy is a choice on this screen. The real names stay in the profiles and in the invitation.
global.NovaStreamPrivacy = false;

function NovaPrivacy_Player(slot) { return Say("options.private_player", {number: slot + 1}); }

function NovaPrivacy_Profile(player) {
    var name = global.Users[player].Name;
    return global.NovaStreamPrivacy && name != "" ? NovaPrivacy_Player(player) : name;
}

function NovaPrivacy_Friend() {
    return global.NovaStreamPrivacy ? NovaPrivacy_Player(beyond_net_host() ? 1 : 0) : beyond_net_friend();
}

// Copy the words only on the host's own request. Neither a visitor nor an old press may put a code on the clipboard.
function NovaPrivacy_Step() {
    if (Together.notice > 0) Together.notice--;
    if (!Together.copy || Together.delay > 0 || beyond_party_now() != 0 || !beyond_net_host() || !NovaPage_Pressed("nova_bag_previous")) return;
    var names = SayAll("together.things"), words = [];
    for (var i = 0; i < 4; i++) {
        var thing = beyond_net_code(i);
        if (thing < 0 || thing >= array_length(names)) return;
        array_push(words, names[thing]);
    }
    Together.copied = beyond_net_copy_code(string_join_ext("  ", words));
    Together.notice = 120;
    // If the device refused, offer the hold. The press that tried to copy must never reveal the code.
    if (!Together.copied) Together.copy = false;
}

// On the wheels, or for a host without a clipboard, a deliberate hold shows the pictures only while held.
// Return whether the pictures must stay covered. The helper is drawn inside the panel, leaving the usual actions below it.
function NovaPrivacy_Code(wheels, guest) {
    if (!global.NovaStreamPrivacy) return false;
    var py = wheels ? 179 : 104, hidden = true;
    if (!guest && (wheels || (beyond_net_host() && beyond_party_now() == 0))) {
        var copy = Together.copy, verb = "nova_bag_previous";
        var press = NovaPress_On(NovaTap_Place(72, py - 15, 256, 30));
        if (copy && press == NovaPress.Up) NovaTap_Press(verb);
        // Release a button carried over from another page first. A tap never shows even a single picture.
        var down = press == NovaPress.Down || NovaPage_Down(verb);
        if (!down) Together.reveal = 0;
        else if (!copy && Together.delay <= 0 && Together.reveal == 0) Together.reveal = current_time + 300;
        if (!copy && down && Together.reveal > 0 && current_time >= Together.reveal) {
            if (!wheels) return false;
            hidden = false;
        }
        var label = copy ? Say("together.copy_code") : Say("together.hold_code");
        var hint = {binding: NovaPage_Binding(verb), label: label, pressed: down};
        var width = min(300, NovaHint_AloneWidth(hint));
        NovaHint_DrawAlone(hint, 200 + width / 2, py, NovaGold, 1, width);
    }
    if (!wheels && hidden) {
        var text = Say("together.code_hidden");
        if (Together.notice > 0) text = Together.copied ? Say("together.copied") : Say("options.device.notice.failed");
        var middle = guest ? 86 : 67;
        for (var i = 0; i < 4; i++) NovaUI_Fill(169 + i * 18, middle - 20, 8, 8, NovaGold, 1, 4);
        NovaUI_Text(200, middle, text, NovaUI_Fitting(text, 310, 1.2), NovaCream, 0.5);
    }
    return hidden;
}
