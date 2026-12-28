// Whoever closes the window, by its cross or with ALT and F4, is asked as in the menu of the game if a part of the adventure would be lost. The program
// calls NovaClose_Ask for that (engine/app/app_window.cpp). A yes goes the same way out as that menu (oQuit), so it gives up the floor as well.
// A system that ends the program waits for no answer. So it asks nobody, and takes nothing away either (NovaStairs.gml).
//
// The game stands still below the question, wherever it is, and hears nothing.

global.NovaClose = undefined; // the question, while it is there

// Answers whether the program stays
function NovaClose_Ask() {
    var close = global.NovaClose;
    if (close != undefined) {
        // Who closes it once more means it, but not the keys that are still held
        if (current_time - close.closed > 1000) close.answer = "confirm";
        close.closed = current_time;
        return true;
    }
    if (global.NovaFlight != undefined || global.NovaReturn != undefined || !NovaSave_Missing()) return false;
    global.NovaClose = {focus: 0, answer: "", asks: false, closed: current_time, stops: global.Time_PausedStart == -1};
    if (global.NovaClose.stops) Time_PauseStart();
    if (NovaTouchPage_Moves()) NovaTouchEdit_Try(); // whoever moves the buttons of a touch screen right now can answer with them
    global.NovaAltTime = -10000; // the one of ALT and F4 is not a Back when it is let go
    NovaPassage_Begin(NovaClose_Step, function() {}, NovaClose_Draw);
    return true;
}

// While it is there nothing else asks and hears no finger
function NovaClose_Covers() { return global.NovaClose != undefined && !global.NovaClose.asks; }

function NovaClose_Step() {
    var close = global.NovaClose;
    // One step after the answer, or the game would hear the same press
    if (close.answer != "") {
        if (close.stops) Time_PauseEnd();
        if (NovaTouchPage_Moves()) NovaTouchEdit_Start();
        if (close.answer == "confirm") instance_create_layer(0, 0, "System", oQuit, {QuitTo: 2});
        global.NovaClose = undefined;
        NovaPassage_End();
        return NovaPassage_GoesOn;
    }
    __input_system_tick(); // the game does that in its steps, and it takes none
    var answer = NovaMenu_DialogStep(close.focus, NovaBackPressed());
    close.focus = answer.focus;
    close.answer = answer.result;
    return NovaPassage_Seen;
}

function NovaClose_Draw() {
    var close = global.NovaClose;
    if (close == undefined) return;
    close.asks = true;
    NovaUI_BeginOver();
    NovaMenu_Fit();
    NovaMenu_Dialog(Say("menus.pause.quit"), NovaPause_WhatIsLost(true), close.focus, Say("menus.pause.quit.yes"));
    NovaMenu_Hints([NovaHint_Select()]);
    NovaUI_End();
    close.asks = false;
}
