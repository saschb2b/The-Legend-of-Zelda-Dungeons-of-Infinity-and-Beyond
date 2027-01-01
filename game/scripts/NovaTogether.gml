// The same invitation from home and during play. A guest stays in the main menu until the engine brings in the adventure.
// A host opens the invitation in the adventure, when the pause page can first be shown.

global.NovaTogetherInvite = false;
// A reply travels back in the shared list of places a few steps later. Do not ask again in between.
global.NovaTogetherAnswered = array_create(4, 0);

function NovaTogether_New(paused) {
    return {paused: paused, page: paused ? "" : "choose", choice: 0, answer: 0, delay: 0, why: "", code: [], wheel: 0, parent: "", visitor: 0, visit: 0, places: 0, ask: false, offer: "", settings: -1};
}

function NovaTogether_CouchRows() {
    return is_struct(NovaSave_Of(global.UserIndex)) ? ["continue", "new"] : ["new"];
}

function NovaTogether_Name() {
    var name = global.Users[global.UserIndex].Name;
    return name == "" ? "Link" : name;
}

function NovaTogether_Go(page) {
    Together.page = page;
    Together.notice = 0;
    Together.reveal = -1;
    Together.copy = global.NovaStreamPrivacy && (page == "host" || page == "code") && beyond_net_host() && beyond_device().copies;
    Together.delay = 20;
    Together.answer = 0;
    input_clear_momentary(true);
}

function NovaTogether_Available() {
    return beyond_net_can() && (global.NovaInternet != 0 || beyond_net_home());
}

function NovaTogether_Internet() {
    return global.NovaInternet != 0 && beyond_net_internet();
}

function NovaTogether_Request() {
    if (!NovaTogether_Available()) {
        Together.parent = "choose";
        Together.why = "not_here";
        NovaTogether_Go("failed");
        return;
    }
    // An invitation from Pause can precede the very first visit to the main menu.
    Together.ask = global.NovaInternet < 0 && beyond_net_internet();
    beyond_net_allow(global.NovaInternet == 1);
    if (beyond_net_home() || global.NovaInternet == 1) NovaTogether_Start();
    else NovaTogether_Go("internet");
}

function NovaTogether_Start() {
    if (Together.choice == 1) {
        ini_open("nova-menu.ini");
        Together.code = [];
        for (var i = 0; i < 4; i++) array_push(Together.code, clamp(floor(ini_read_real("Together", string(i), i)), 0, 11));
        ini_close();
        Together.wheel = 0;
        NovaTogether_Go("wheels");
    } else if (Together.paused) {
        global.NovaTogetherAnswered = array_create(4, 0);
        beyond_net_invite(NovaTogether_Name(), global.NovaStreamPrivacy);
        NovaTogether_Go("host");
    } else {
        if (is_struct(NovaSave_Of(global.UserIndex))) {
            NovaMenu_Continue();
            if (Page == "save-error") return;
        } else {
            Draft = NovaSetup_Load(global.UserIndex);
            NovaSetup_Begin();
        }
        global.NovaTogetherInvite = true;
    }
}

function NovaTogether_KeepCode() {
    var code = Together.code;
    ini_open("nova-menu.ini");
    for (var i = 0; i < 4; i++) ini_write_real("Together", string(i), code[i]);
    ini_close();
}

function NovaTogether_Join() {
    NovaTogether_KeepCode();
    var code = Together.code;
    beyond_net_join(code[0], code[1], code[2], code[3], NovaTogether_Name());
    NovaTogether_Go("guest");
}

// The host's hero takes the question on every machine. Only the name on the glass comes from here.
function NovaTogether_IsHost() {
    return beyond_party_apart() ? beyond_party_now() == 0 : beyond_net_host();
}

// Each place has its own visit number. A second knock must neither replace a question nor cancel its answer.
function NovaTogether_Visit(places, who) { return (places >> (8 * who)) & 255; }

function NovaTogether_Knocking(places) {
    for (var i = 1; i < 4; i++) {
        if (NovaTogether_At(places, i) == NovaTogetherPlace.Knocking && NovaTogether_Visit(places, i) != global.NovaTogetherAnswered[i]) return i;
    }
    return 0;
}

// Called where the game would let the player pause. A knock may also arrive while a different page is open.
function NovaTogether_Pause() {
    if (NovaTogether_IsHost() && NovaTogether_Knocking(beyond_net_told()) != 0) return true;
    if (beyond_party_apart()) return false;
    return global.NovaTogetherInvite || beyond_net_state() == "failed";
}

// A failed search keeps the code ready to correct. If the host left, the engine brings the guest back to the menu.
function NovaTogether_Failed() {
    Together.settings = -1;
    Together.why = beyond_net_why();
    beyond_net_leave();
    if (!Together.paused) {
        Together.parent = Together.page == "guest" && Together.why != "gone" ? "wheels" : "home";
        if (Page == "home") NovaMenu_Go("together", 0);
    }
    NovaTogether_Go("failed");
}

function NovaTogether_Listen() {
    if (!beyond_party_apart()) {
        if (global.NovaTogetherInvite) {
            global.NovaTogetherInvite = false;
            NovaTogether_Request();
        }
        if (beyond_net_state() == "failed") {
            NovaTogether_Failed();
            return;
        }
        if (Together.page == "code" && beyond_net_state() == "open") NovaTogether_Go("host");
    }
    if (!NovaTogether_IsHost()) return;
    var places = beyond_net_told();
    if (Together.page == "knock" && Together.visit == NovaTogether_Visit(places, Together.visitor)) return;
    var who = NovaTogether_Knocking(places);
    if (who != 0) {
        if (Together.page != "knock") Together.parent = Together.page;
        Together.visitor = who;
        Together.visit = NovaTogether_Visit(places, who);
        NovaTogether_Go("knock");
        audio_play_sound(Sound_TextDone, 1, false);
    } else if (Together.page == "knock") {
        NovaTogether_Go(Together.parent);
        NovaTap_AnswerOr(0);
    }
}

function NovaTogether_Home() {
    Together = NovaTogether_New(false);
    NovaMenu_Go("home");
}

function NovaTogether_Back() {
    var page = Together.page;
    if (page == "wheels") NovaTogether_KeepCode();
    if (page == "guest" || (page == "host" && !NovaTogether_Paired())) beyond_net_leave();
    if (Together.paused) {
        NovaTogether_Go("");
        Rows = NovaPause_RowsNow();
        if (array_get_index(Rows, Focus) < 0) Focus = NovaPauseRow.Resume;
    } else if (page == "choose" || page == "couch" || (page == "failed" && Together.parent == "home")) {
        NovaTogether_Home();
    } else if (page == "guest" || (page == "failed" && Together.parent == "wheels")) {
        // Keep the four things and the chosen wheel. Only a fresh visit reads the file again.
        Together.why = "";
        NovaTogether_Go("wheels");
    } else NovaTogether_Go("choose");
}

function NovaTogether_Offer() {
    Together.ask = false;
    Together.offer = Together.page;
    NovaTogether_Go("internet");
}

function NovaTogether_Local() {
    return beyond_net_home() && !beyond_net_allowed() && NovaTogether_Internet();
}

function NovaTogether_Retry() {
    if (Together.page == "code") return (Together.places & 8) != 0;
    return Together.page == "host" && global.NovaInternet == 1 && beyond_net_home() && beyond_net_why() == "no_connection";
}

function NovaTogether_CanOffer() {
    if (Together.page == "code") return (Together.places & (4 | 8)) != 0;
    if (Together.page == "failed") return Together.parent == "wheels" && Together.why == "no_game" && NovaTogether_Local();
    return Together.page == "host" && (NovaTogether_Local() || NovaTogether_Retry());
}

function NovaTogether_Remember(yes) {
    global.NovaInternet = yes ? 1 : 0;
    NovaOption_Write("Together", "Internet", global.NovaInternet);
}

// Reading the terms does not answer the question. Keep the selected button.
function NovaTogether_Details(page) {
    var selected = Together.answer;
    NovaTogether_Go(page);
    Together.answer = selected;
}

function NovaTogether_Question(close) {
    var knock = Together.page == "knock";
    if (Together.delay > 0 && !close) {
        NovaTap_AnswerOr(0);
        return;
    }
    if (!close && NovaTogether_Diagonal()) return;
    if (!knock && !close && NovaPage_Pressed("item")) {
        NovaTogether_Details("privacy");
        return;
    }
    var tap = knock ? NovaPartyWire_Tapped(beyond_party_now()) - NovaWireTap.Reply : -1;
    var answer = !close && (tap == 0 || tap == 1) ? {focus: tap, result: tap == 1 ? "confirm" : "cancel"} : NovaMenu_DialogStep(Together.answer, close);
    Together.answer = answer.focus;
    if (answer.result == "") return;
    var yes = answer.result == "confirm";
    if (knock) {
        var who = Together.visitor;
        global.NovaTogetherAnswered[who] = Together.visit;
        // A new visitor may already have the same seat while the change is still travelling.
        if (beyond_net_host() && Together.visit == NovaTogether_Visit(NovaTogether_Word(), who)) beyond_net_answer(who, yes);
        NovaTogether_Go(Together.parent);
        if (NovaTogether_Knocking(beyond_net_told()) != 0) NovaTogether_Listen();
        else if (yes) NovaPause_Close();
    } else {
        var page = Together.offer;
        Together.offer = "";
        if (page == "first" || page == "options") {
            // Saving permission never starts an invitation, a search or a device login.
            if (!close || page == "first") NovaTogether_Remember(yes);
            Together = NovaTogether_New(false);
            if (page == "options") {
                FocusMemory.home = array_get_index(NovaMenu_HomeRows(), "options");
                NovaMenu_Go("options", 0);
            } else NovaMenu_Go("home", 0);
            return;
        }
        if (!beyond_party_apart() || beyond_net_host()) {
            if (!close) NovaTogether_Remember(yes);
            beyond_net_allow(yes);
        }
        if (page == "host" || page == "code") NovaTogether_Go(page);
        else if (page == "failed" && yes) NovaTogether_Join();
        else if (page == "guest") {
            if (yes) NovaTogether_Go("guest");
            else {
                beyond_net_leave();
                NovaTogether_Go("wheels");
            }
        } else if (yes) NovaTogether_Start();
        else NovaTogether_Back();
    }
}

// Use the same 30 degree cone as PageWay. In the middle between two directions neither should turn a wheel.
function NovaTogether_Diagonal() {
    var thumb = input_xy("left", "right", "up", "down", 0, true);
    return min(abs(thumb.x), abs(thumb.y)) * 2 >= max(0.3, point_distance(0, 0, thumb.x, thumb.y));
}

function NovaTogether_Step(close) {
    if (NovaOpen_Page()) { NovaOpen_MenuStep(close); return; }
    if (Together.delay > 0) Together.delay--;
    var page = Together.page;
    // Leaving the adventure restores the guest's menu as it was while joining, with the connection now closed.
    if (page == "guest" && beyond_net_state() == "off") {
        NovaTogether_Home();
        return;
    }
    if (page == "failed" && Together.settings >= 0 && Together.settings != beyond_net_returns()) {
        Together.settings = -1;
        if (Together.paused) NovaTogether_Start();
        else NovaTogether_Join();
        return;
    }
    if (page == "privacy") {
        if (close || NovaPage_Pressed("item")) NovaTogether_Details("internet");
        return;
    }
    if (page == "internet" || page == "knock") {
        NovaTogether_Question(close);
        return;
    }
    if (close) {
        NovaTogether_Back();
        audio_play_sound(Sound_Throw, 1, false);
        return;
    }
    if (global.NovaStreamPrivacy && (page == "host" || page == "code")) NovaPrivacy_Step();
    var way = NovaWay();
    if (NovaTogether_Diagonal()) return;
    if (page == "choose" || page == "couch") {
        var count = page == "choose" ? 2 : array_length(NovaTogether_CouchRows());
        if (way.y != 0 && count > 1) {
            Focus = (Focus + way.y + count) mod count;
            audio_play_sound(Sound_Text, 1, false);
        }
        if (page == "choose") Together.choice = Focus;
    } else if (page == "wheels") {
        if (way.x != 0) Together.wheel = (Together.wheel + way.x + 4) mod 4;
        if (way.y != 0) {
            var i = Together.wheel;
            Together.code[i] = (Together.code[i] + way.y + 12) mod 12;
        }
        if (way.x != 0 || way.y != 0) audio_play_sound(Sound_Text, 1, false);
    } else if (page == "guest") {
        if (beyond_net_state() == "failed") {
            if (Together.ask && beyond_net_why() == "no_game") NovaTogether_Offer();
            else NovaTogether_Failed();
        }
        return;
    } else if (NovaTogether_CanOffer() && NovaPage_Pressed("item")) {
        if (NovaTogether_Retry()) {
            if (beyond_net_host()) beyond_net_allow(true);
        } else NovaTogether_Offer();
        return;
    }
    if (!NovaConfirmPressed()) return;
    audio_play_sound(Sound_TextDone, 1, false);
    input_clear_momentary(true);
    switch (page) {
        case "choose": NovaTogether_Request(); break;
        case "couch":
            if (NovaTogether_CouchRows()[Focus] == "continue") NovaMenu_Continue();
            else NovaSetup_Open();
            break;
        case "code": case "host":
            if (Together.ask && NovaTogether_CanOffer() && !NovaTogether_Paired()) NovaTogether_Offer();
            else NovaPause_Close();
            break;
        case "wheels": NovaTogether_Join(); break;
        case "failed":
            if (Together.why == "permission") Together.settings = beyond_net_settings();
            else NovaTogether_Back();
            break;
    }
}

function NovaTogether_Paired() {
    if (beyond_party_apart()) return true;
    var state = beyond_net_state();
    return state == "together" || state == "silent" || state == "joining";
}

// One byte per place, host first. Its low two bits say who is there, its other six distinguish visits to the same place.
enum NovaTogetherPlace {
    Free,
    Knocking,
    Joining,
    Playing
}

function NovaTogether_At(places, place) { return (places >> (8 * place)) & 3; }

// Read at the host only, to publish the next word or check who would receive an answer. Never choose a row with it.
function NovaTogether_Word() {
    var word = NovaTogetherPlace.Playing;
    // The host has no visit number. His page tells everyone whether X offers the internet (4) or tries it again (8).
    if (NovaTogether_Local()) word |= 4;
    if (global.NovaInternet == 1 && beyond_net_home() && beyond_net_why() == "no_connection") word |= 8;
    for (var i = 1; i < 4; i++) {
        var state = beyond_net_state(i), value = NovaTogetherPlace.Free;
        if (state == "knocking") value = NovaTogetherPlace.Knocking;
        else if (state == "joining") value = NovaTogetherPlace.Joining;
        else if (state == "together" || state == "silent") value = NovaTogetherPlace.Playing;
        if (value != NovaTogetherPlace.Free) word |= (value + 4 * beyond_net_visit(i)) << (8 * i);
    }
    return word;
}

function NovaTogether_Places() {
    if (beyond_party_most_apart() <= 2 || !NovaTogether_Paired()) return 0;
    var word = beyond_net_told();
    // A pair can be playing before the first word arrives.
    return word != 0 ? word : NovaTogetherPlace.Playing | (NovaTogetherPlace.Playing << 8);
}

function NovaTogether_PlaceName(place) {
    if (global.NovaStreamPrivacy) return NovaPrivacy_Player(place);
    var name = beyond_net_friend(place);
    return name == "" && beyond_net_place() == place ? NovaTogether_Name() : name;
}

function NovaTogether_First(places, kind) {
    for (var i = 1; i < 4; i++) if (NovaTogether_At(places, i) == kind) return i;
    return 0;
}

function NovaTogether_Count(places) {
    var count = 0;
    for (var i = 0; i < 4; i++) if (NovaTogether_At(places, i) == NovaTogetherPlace.Playing) count++;
    return count;
}

// Every device runs the same page. Only the device of the player who answered sends anything.
function NovaTogether_Rows(places) {
    if (!NovaTogether_IsHost()) return [NovaPauseRow.Resume, NovaPauseRow.Leave];
    var rows = [NovaPauseRow.Resume];
    if (NovaTogether_First(places, NovaTogetherPlace.Free) != 0) array_push(rows, NovaPauseRow.Code);
    NovaPause_Saves(rows);
    if (NovaTogether_Count(places) > 2) {
        for (var i = 1; i < 4; i++) {
            if (NovaTogether_At(places, i) == NovaTogetherPlace.Playing) array_push(rows, NovaPauseRow.PartFirst + i - 1);
        }
    }
    if (NovaTogether_First(places, NovaTogetherPlace.Playing) > 0) array_push(rows, NovaPauseRow.Goodbye);
    return rows;
}

function NovaTogether_Reply(yes, back) {
    if (Focus == NovaPauseRow.Leave) {
        if (yes && (!beyond_party_apart() || beyond_net_place() == beyond_party_now())) beyond_net_leave();
    } else if (beyond_net_host() && !back && Together.places == NovaTogether_Word()) {
        // The visitor may already have gone, even if the change has not reached the shared page yet.
        if (yes && Focus == NovaPauseRow.Goodbye) {
            if (NovaTogether_Count(Together.places) > 2) beyond_net_leave();
            else beyond_net_leave(NovaTogether_First(Together.places, NovaTogetherPlace.Playing));
        } else if (yes && Focus >= NovaPauseRow.PartFirst) beyond_net_leave(Focus - NovaPauseRow.PartFirst + 1);
    }
    if (yes) NovaPause_Close();
}
