// Pages in a window that is higher than they are, also on a phone that is held upright. A page keeps its 400 units from left to right and its size, and
// what gets better with more height asks for that: lists show more of their rows, the map and the things in the bag get larger. A page that has room for
// all it says stays a card in the middle. In a window of 4:3 and in all wider ones there is no more, so nothing changes there.
//
//   NovaMenu_Grow(most, least) after NovaMenu_Fit: until its End the page is up to so many units higher and stays in the middle of what is free.
//                              Answers how many, 0 if there are fewer than the least that help it. global.NovaUI.more has them, too, and
//                              NovaMenu_Layout and NovaMenu_Bottom count them in
//   NovaMenu_FreeRows()        from where to where a page may go

#macro NovaMenuList 60  // of the pages with lists that are open in play. All of them have the same, so heading and hints stay where they are

function NovaMenu_Grow(most, least = 24) {
    var ui = global.NovaUI, free = NovaMenu_FreeRows(), room = free[1] - free[0] - 300, more = floor(min(most, room));
    if (more < least) return 0;
    NovaUI_Shrink(0, round((free[0] + (room - more) / 2) * ui.pixels) / ui.pixels, 1);
    ui.more = more;
    return more;
}

// In units from the upper edge of the page as it is, so it goes from 0 to 300 where nothing else is free. Not below a notch, and not over a button of
// the glass
function NovaMenu_FreeRows() {
    static buttons = [NovaTouch.A, NovaTouch.B, NovaTouch.X, NovaTouch.Y, NovaTouch.L, NovaTouch.R, NovaTouch.Select, NovaTouch.Start, NovaTouch.Status, NovaTouch.Pad];
    var ui = global.NovaUI, lost = NovaWindow_Edges(), height = window_get_height();
    var free = NovaTouch_There() ? NovaTouch_Free(buttons, height) : [0, height];
    return [(max(free[0], lost[1]) - ui.y) / ui.pixels + 38, (min(free[1], height - lost[3]) - ui.y) / ui.pixels + 38];
}
