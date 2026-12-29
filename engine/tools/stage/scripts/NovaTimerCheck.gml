// Exercise the same pause and resume as the menu and the same finish time as the last blow. The tour calls these on different steps.
function NovaTimerCheck(step) {
    static paused = 0;
    if (step == 0) {
        if (NovaTimer_Text(0) != "00:00.00" || NovaTimer_Text(12500000) != "00:12.50" || NovaTimer_Text(62500000) != "01:02.50") throw "the timer moved its digits";
        if (NovaTimer_Text(360765430000) != Time_Str(360765430000)) throw "the timer lost an hour";
        Time_PauseStart();
        paused = NovaTimer_Elapsed();
        if (paused < global.Time_PlayingTotalSaved) throw "the timer lost the saved time";
    } else if (step == 1) {
        if (paused != NovaTimer_Elapsed()) throw "the timer counted a pause";
        Time_PauseEnd();
    } else if (step == 2) {
        if (NovaTimer_Elapsed() <= paused) throw "the timer did not resume";
        global.Time_PlayingTotalEnd = 726930000;
    } else {
        if (NovaTimer_Elapsed() != 726930000 || NovaTimer_Text(NovaTimer_Elapsed()) != Time_Str(726930000)) throw "the timer disagrees with the finish";
        global.Time_PlayingTotalEnd = 0;
    }
}
