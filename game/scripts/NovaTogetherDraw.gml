// The order of the pictures is also the order of the numbers on the wire. The names come from together.things.
function NovaTogether_Icon(thing, x, y, size) {
    static pictures = [sItem_Sword_Inventory, sItem_Shield, sItem_Bow, sItem_Bombs, sItem_Boomerang, sItem_Hookshot,
        sItem_Lamp, sItem_Gloves, sItem_Key, sItem_Heart, sItem_Rupee, sItem_Potion];
    static frames = [1, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0];
    if (thing >= 0 && thing < 12) NovaUI_Icon(pictures[thing], frames[thing], x - size / 2, y - size / 2, size);
}

function NovaTogether_Error(why) {
    switch (why) {
        case "runtime": return Say("together.error.runtime");
        case "not_here": return Say("together.error.not_here");
        case "no_connection": return Say("together.error.no_connection");
        case "permission": return Say("together.error.permission");
        case "blocked": return Say("together.error.blocked");
        case "no_answer": return Say("together.error.no_answer");
        case "no_game": return Say("together.error.no_game");
        case "other_version": return Say("together.error.other_version");
        case "full": return Say("together.error.full");
        case "refused": return Say("together.error.refused");
    }
    return Say("together.error.gone");
}

function NovaTogether_Note(words, y) {
    NovaUI_Text(200, y, words, NovaUI_Fitting(words, 350, 1), NovaQuiet, 0.5);
}

function NovaTogether_Title() {
    return NovaTogether_Internet() ? Say("together.title") : Say("together.lan");
}

function NovaTogether_DrawChoice(publicPlay = false) {
    var words = [Say("together.invite"), Say("together.join")], help = [Say("together.share"), Say("together.enter")];
    if (publicPlay) {
        array_push(words, Say("open.find"));
        array_push(help, Say("open.find.detail"));
    }
    var note = NovaMenu_Block(NovaTogether_Internet() ? Say("together.network") : Say("together.home"), 302, 42, 0.95, 15);
    var step = publicPlay ? 54 : max(53, NovaMenu_Finger());
    var high = publicPlay ? 3 * step + 20 : 2 * step + note.height + 42, top = 112 - high / 2, first = top + 10;
    NovaUI_Panel(35, top, 330, high);
    for (var i = 0; i < array_length(words); i++) {
        var py = first + i * step;
        NovaUI_Text(200, py + 6, words[i], NovaUI_Fitting(words[i], 278, 1.25), Focus == i ? NovaWhite : NovaCream, 0.5);
        NovaUI_Text(200, py + 27, help[i], NovaUI_Fitting(help[i], 278, 0.95), NovaQuiet, 0.5);
        NovaTap_Row(i, 45, py, 310, step);
    }
    NovaMenu_Cursor(47, first + 2 + Focus * step, 306, step - 4);
    if (!publicPlay) {
        NovaUI_Line(61, first + 2 * step + 6, 278, 0.8, NovaGold);
        NovaMenu_DrawBlock(note, 200, first + 2 * step + 16, NovaCream, 0.5);
    }
    NovaMenu_Hints([NovaHint_Select()]);
}

function NovaTogether_DrawCouch() {
    var places = NovaParty_Places(), most = beyond_party_most();
    var detail = Say("together.couch_detail") + "\n" + (places < most ? Say("together.couch_flat", {number: places, all: most}) : Say("together.couch_places", {number: places}));
    var rows = NovaTogether_CouchRows(), step = clamp(NovaMenu_Finger(), 34, 44), buttons = array_length(rows) * step;
    var note = beyond_net_can() ? undefined : NovaMenu_Block(Say("together.download"), 314, 40, 0.9, 15);
    var extra = note == undefined ? 0 : note.height + 6;
    var help = NovaMenu_Block(detail, 314, 166 - buttons - extra, 1.05, 16);
    var high = help.height + extra + buttons + 40, top = 112 - high / 2, first = top + high - buttons - 10;
    NovaUI_Panel(28, top, 344, high);
    NovaMenu_DrawBlock(help, 200, top + 13, NovaCream, 0.5);
    if (extra > 0) NovaMenu_DrawBlock(note, 200, top + 19 + help.height, NovaQuiet, 0.5);
    NovaUI_Line(61, first - 8, 278, 0.8, NovaGold);
    for (var i = 0; i < array_length(rows); i++) {
        var py = first + i * step, press = NovaTap_Button(i, 90, py, 220, step);
        NovaUI_Button(90, py + 3, 220, step - 6, NovaHome_RowName(rows[i]), Focus == i, 1.1, 1, press);
    }
    NovaMenu_Cursor(90, first + 3 + Focus * step, 220, step - 6);
    NovaMenu_Hints([NovaHint_Select()]);
}

function NovaTogether_DrawPrivacy() {
    NovaMenu_Heading(Say("together.details"));
    var service = NovaMenu_Block(Say("together.privacy"), 324, 32, 1, 15);
    var players = NovaMenu_Block(Say("together.peers"), 324, 50, 1, 15);
    var hosting = NovaMenu_Block(Say("together.handoff"), 324, 54, 1, 15);
    var terms = NovaMenu_Block(Say("together.terms"), 324, 27, 0.95, 15);
    var high = service.height + players.height + hosting.height + terms.height + 48, top = 113 - high / 2;
    NovaUI_Panel(23, top, 354, high);
    NovaMenu_DrawBlock(service, 38, top + 9);
    NovaMenu_DrawBlock(players, 38, top + 16 + service.height);
    NovaMenu_DrawBlock(hosting, 38, top + 23 + service.height + players.height);
    NovaUI_Line(50, top + high - terms.height - 16, 300, 0.8, NovaGold);
    NovaMenu_DrawBlock(terms, 200, top + high - terms.height - 10, NovaQuiet, 0.5);
    NovaMenu_Hints([]);
}

function NovaTogether_DrawQuestion() {
    var knock = Together.page == "knock";
    var step = clamp(NovaMenu_Finger(), 29, 42), first = 108, width = knock ? 180 : 240;
    if (knock) {
        var question = Say("together.knock", {name: NovaTogether_PlaceName(Together.visitor)});
        NovaUI_Panel(63, 56, 274, first + step * 2 - 50);
        NovaUI_Text(200, 66, question, NovaUI_Fitting(question, 250, 1.25), NovaWhite, 0.5);
        NovaUI_Line(91, 90, 218, 0.8, NovaGold);
    } else {
        var info = NovaMenu_Block(Say("together.summary"), 306, 60, 1.05, 16);
        var high = 2 * step + info.height + 44, top = 112 - high / 2;
        first = top + info.height + 32;
        NovaUI_Panel(30, top, 340, high);
        NovaMenu_DrawBlock(info, 200, top + 12, NovaCream, 0.5);
        NovaUI_Line(60, first - 10, 280, 0.8, NovaGold);
    }
    var answers = knock ? [Say("menus.no"), Say("menus.yes")] : [Say("together.offline"), Say("together.enable")];
    var left = 200 - width / 2;
    for (var i = 0; i < 2; i++) {
        var py = first + i * step;
        var press = NovaPress.None;
        if (Together.delay <= 0) {
            if (knock && beyond_party_apart()) press = NovaTap_Choose(NovaTap_Place(left, py, width, step), NovaWireTap.Reply + i);
            else press = NovaTap_Answer(i, Together.answer, left, py, width, step);
        }
        NovaUI_Button(left, py + 3, width, step - 6, answers[i], Together.answer == i, 1.05, 1, press);
    }
    NovaMenu_Cursor(left, first + 3 + Together.answer * step, width, step - 6);
    var prompts = knock ? [] : [NovaHint_Item(Say("together.details"))];
    array_push(prompts, NovaHint_Select());
    NovaMenu_Hints(Together.delay > 0 ? [] : prompts, Together.offer == "first" ? "" : Say("menus.hint.back"));
}

// Passage::cover calls this over the last picture while the game waits for packets from the other player.
function NovaTogether_Wait() {
    NovaUI_BeginOver();
    var words = Say("together.silent");
    var width = min(320, NovaUI_TextWidth(words, 1.1) + 40);
    NovaUI_Panel(200 - width / 2, 91, width, 42);
    NovaUI_Text(200, 104, words, NovaUI_Fitting(words, width - 24, 1.1), NovaCream, 0.5);
    NovaUI_End();
}

// While a room change or another page keeps the host from answering.
function NovaTogether_DrawKnock() {
    var places = beyond_net_told(), who = NovaTogether_Knocking(places);
    if (who == 0 || NovaTogether_First(places, NovaTogetherPlace.Playing) == 0) return;
    NovaUI_BeginOver();
    var words = Say("together.knock", {name: NovaTogether_PlaceName(who)});
    var wide = min(330, NovaUI_TextWidth(words, 1.05) + 32);
    NovaUI_Panel(200 - wide / 2, 184, wide, 32);
    NovaUI_Text(200, 192, words, NovaUI_Fitting(words, wide - 20, 1.05), NovaCream, 0.5);
    NovaUI_End();
}

// A pulse of three diamonds below the word that says what is happening.
function NovaTogether_DrawWait(text, y) {
    NovaUI_Text(200, y, text, NovaUI_Fitting(text, 310, 1.1), NovaCream, 0.5);
    for (var i = 0; i < 3; i++) {
        var light = 0.5 + 0.5 * cos(current_time / 220 - i * 1.3);
        NovaUI_Fill(186 + i * 12, y + 24, 4, 4, NovaGold, 0.25 + 0.75 * light, 2);
    }
}

// Keep the same head, colour and number of stones as in the room. When a friend goes nobody changes places.
function NovaTogether_DrawPlayer(places, place, x, y, width, beside) {
    var state = NovaTogether_At(places, place);
    if (state == NovaTogetherPlace.Free || state == NovaTogetherPlace.Knocking) {
        NovaPartyStatus_Stones(x, y + (place >= 2 ? 3.75 : 0) - (beside ? 3 : 0), place, 0.75);
        NovaUI_Text(beside ? x + 23 : x, beside ? y - 10 : y + 11, Say("together.empty"), 1, NovaQuiet, beside ? 0 : 0.5);
        return;
    }
    var name = NovaTogether_PlaceName(place);
    // The map sprite is anchored at the hero's feet.
    NovaUI_Sprite(NovaPartyLook_Head(place), 0, x, y + 16, 1.25, 1, c_white, 0.9);
    NovaPartyStatus_Stones(x, y - 14, place, 1);
    var size = NovaUI_Fitting(name, width, beside ? 1.2 : 1);
    NovaUI_Text(beside ? x + 23 : x, beside ? y - 4 - 7 * size : y + 11, name, size, NovaPartyLook_Colour(place), beside ? 0 : 0.5);
}

function NovaTogether_DrawPlayers(layout) {
    var left = layout.run_x + 14, width = layout.run_w - 28, top = layout.top + 1;
    NovaUI_Panel(layout.run_x, layout.top, layout.run_w, layout.height);
    // Keep each place in its row, even when somebody in the middle goes home.
    var high = layout.help_y - 1 - top, step = min(47, high / 4);
    var py = top + (high - step * 4) / 2 + step / 2 + 4;
    for (var i = 0; i < 4; i++) {
        NovaTogether_DrawPlayer(Together.places, i, left + 14, py, width - 37, true);
        py += step;
    }
    if (NovaPad_Lost() > 0) NovaPause_DrawLost(left, left + width, layout.help_y);
    else {
        NovaUI_Line(left, layout.help_y - 6, width, 0.55, NovaGold);
        var help = NovaMenu_Block(NovaPause_Help(), width, layout.top + layout.height - layout.help_y - 4, 0.85);
        NovaMenu_DrawBlock(help, left, layout.help_y);
    }
}

function NovaTogether_DrawCode() {
    var wheels = Together.page == "wheels", guest = Together.page == "guest", state = beyond_net_state();
    var covered = global.NovaStreamPrivacy && wheels, middle = wheels ? (covered ? 99 : 112) : 87;
    var shared = Together.page == "code";
    var firewall = Together.page == "host" && state == "open" && beyond_net_firewall();
    NovaMenu_Heading([NovaTogether_Title(), wheels || guest ? Say("together.join") : Say("together.invite")]);
    if (state == "asking") {
        NovaUI_Panel(60, 75, 280, 74);
        NovaTogether_DrawWait(Say("together.connecting"), 97);
    } else {
        NovaUI_Panel(25, wheels ? 31 : 26, 350, wheels ? 162 : 178);
        var hidden = NovaPrivacy_Code(wheels, guest);
        var names = hidden ? [] : SayAll("together.things");
        for (var i = 0; i < 4 && (wheels || !hidden); i++) {
            var px = 74 + 84 * i, chosen = wheels && i == Together.wheel;
            if (i > 0) NovaUI_LineDown(px - 42, middle - 43, 86, 0.4, NovaGold);
            if (wheels) {
                var shade = chosen ? 1 : 0.48;
                NovaUI_Arrow(px, middle - 55, 10, 2, shade);
                NovaUI_Arrow(px, middle + 55, 10, 1, shade);
                if (NovaTap_On(px - 42, middle - 73, 84, 73)) {
                    Together.wheel = i;
                    NovaTap_Press("up");
                } else if (NovaTap_On(px - 42, middle, 84, 73)) {
                    Together.wheel = i;
                    NovaTap_Press("down");
                }
            }
            if (hidden) {
                NovaUI_Fill(px - 6, middle - 6, 12, 12, chosen ? NovaGold : NovaQuiet, 1, 6);
                continue;
            }
            var thing = wheels || guest ? Together.code[i] : beyond_net_code(i);
            if (thing < 0 || thing >= array_length(names)) continue;
            NovaTogether_Icon(thing, px, middle - 10, 48);
            var label = names[thing];
            NovaUI_Text(px, middle + 22, label, NovaUI_Fitting(label, 77, 1), chosen ? NovaGold : NovaCream, 0.5);
        }
        if (wheels) NovaMenu_Cursor(34 + Together.wheel * 84, covered ? 35 : 41, 80, covered ? 128 : 142);
        else if (!guest) {
            NovaUI_Line(50, 134, 300, 0.65, NovaGold);
            if (firewall) {
                var help = [Say("together.firewall"), Say("together.firewall.path"), Say("together.firewall.allow")];
                for (var i = 0; i < 3; i++)
                    NovaUI_Text(200, 143 + 17 * i, help[i], NovaUI_Fitting(help[i], 320, 1), i == 0 ? NovaCream : NovaQuiet, 0.5);
            } else {
                var places = shared ? Together.places : beyond_net_told();
                for (var i = 0; i < 4; i++) NovaTogether_DrawPlayer(places, i, 74 + 84 * i, 168, 77, false);
            }
        } else {
            NovaUI_Line(50, 141, 300, 0.65, NovaGold);
            var words = Say("together.looking");
            if (state == "joining" || state == "together") words = Say("together.joining");
            if (state == "silent") words = Say("together.silent");
            NovaTogether_DrawWait(words, 156);
        }
    }
    var offer = NovaTogether_CanOffer(), retry = NovaTogether_Retry();
    if (retry) NovaTogether_Note(Say("together.error.no_connection") + " " + Say("together.local"), 208);
    else if (offer || (!shared && beyond_net_home() && !NovaTogether_Internet()))
        NovaTogether_Note(wheels || guest ? Say("together.home") : Say("together.local"), 208);
    if (offer) NovaMenu_Hints([NovaHint_Item(retry ? Say("together.hint.retry") : Say("together.hint.online")), NovaHint_Select(Say("together.hint.play"))]);
    else if (guest) NovaMenu_Hints([]);
    else NovaMenu_Hints([NovaHint_Select(wheels ? Say("together.hint.join") : Say("together.hint.play"))]);
}

function NovaTogether_Draw() {
    if (NovaOpen_Page()) { NovaOpen_MenuDraw(); return; }
    switch (Together.page) {
        case "code": case "host": case "guest": case "wheels": NovaTogether_DrawCode(); return;
    }
    if (Together.page == "privacy") { NovaTogether_DrawPrivacy(); return; }
    NovaMenu_Heading(Together.page == "internet" ? Say("together.internet") : Together.page == "couch" ? Say("together.couch") : NovaTogether_Title());
    switch (Together.page) {
        case "choose": NovaTogether_DrawChoice(); break;
        case "couch": NovaTogether_DrawCouch(); break;
        case "internet": case "knock": NovaTogether_DrawQuestion(); break;
        case "failed":
            var words = NovaTogether_Error(Together.why);
            var same = Together.why == "no_game" && beyond_net_home() && !NovaTogether_Internet();
            NovaUI_Panel(32, same ? 71 : 83, 336, same ? 82 : 58);
            NovaUI_Text(200, same ? 90 : 104, words, NovaUI_Fitting(words, 310, 1.1), NovaCream, 0.5);
            if (same) {
                var help = Say("together.error.same");
                NovaUI_Text(200, 118, help, NovaUI_Fitting(help, 310, 1), NovaQuiet, 0.5);
            }
            var prompts = NovaTogether_CanOffer() ? [NovaHint_Item(Say("together.hint.online"))] : [];
            if (Together.why == "permission") array_push(prompts, NovaHint_Select(Say("together.hint.settings")));
            else if (Together.parent == "wheels") array_push(prompts, NovaHint_Select(Say("together.hint.retry")));
            NovaMenu_Hints(prompts);
            break;
    }
}
