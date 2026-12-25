// A Steam Controller that this program may not read (NovaPad_Locked, system/steam_pads.h): then only what it types gets here, which is its cross and
// two of its buttons. The main menu says once what helps, and the page of the controls always does.

#macro NovaPadHelpName "Your Steam Controller"

// 2 is one of which the system has made a gamepad that sleeps. Its menu button, START for the game, may wake it up, but nobody has seen that yet.
function NovaPadHelp_Text() {
    if (NovaPad_Locked() == 1) return "Only its cross works here. Start the game from Steam, then all its buttons do.";
    return "Start the game from Steam, then all its buttons work. It may also help to hold its menu button.";
}

// ---- On the first page of oMenu

function NovaPadHelp_Told() {
    ini_open("options.ini");
    var told = ini_read_real("Controls", "SteamTold", 0) == 1;
    ini_close();
    return told;
}

// Answers true when it has used the input
function NovaPadHelp_Step(close) {
    if (!Dialog) {
        if (Transition < 36 || !NovaPad_Locked() || NovaPadHelp_Told()) return false;
        SteamAsked = false;
        NovaMenu_Ask();
        return true;
    }
    var answer = NovaMenu_DialogStep(DialogFocus, close);
    DialogFocus = answer.focus;
    if (answer.result == "") return true;
    NovaOption_Write("Controls", "SteamTold", 1);
    if (answer.result == "confirm" && !SteamAsked && NovaSteam_There() && NovaSteam_Add()) {
        SteamAsked = true;
        DialogFocus = 0;
        return true;
    }
    Dialog = false;
    if (answer.result == "confirm") game_end();
    return true;
}

function NovaPadHelp_Draw() {
    if (!Dialog) return;
    if (SteamAsked) NovaMenu_Dialog("Now in Steam", "Steam takes the game into its library. Quit here, and start it there.", DialogFocus, "Quit game", "Stay here");
    else NovaMenu_Dialog(NovaPadHelpName, NovaPadHelp_Text(), DialogFocus, NovaSteam_There() ? "Add it to Steam" : "Quit game", "Go on");
}
