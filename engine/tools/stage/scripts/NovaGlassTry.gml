// For pictures of Options > Controls > Layout in every window. "call NovaGlass_OpenLayout" opens that page in the pause menu, which has to be there.

function NovaGlass_OpenLayout() {
    with (oMenu_Game) {
        NovaPause_OpenOptions();
        Options.tab = array_get_index(Options.tabs, "Controls");
        Options.page = "layout";
        NovaTouchPage_Open();
    }
}
