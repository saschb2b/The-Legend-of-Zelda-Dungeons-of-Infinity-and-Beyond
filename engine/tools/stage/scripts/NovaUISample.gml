// Every part of NovaUI.gml on one page: "page NovaUI_Sample" (engine/docs/INTERFACE.md).
global.NovaUISampleCursor = undefined;
global.NovaUISampleStep = 0;

function NovaUI_Sample() {
    NovaUI_Init();
    if (global.NovaUISampleCursor == undefined) {
        global.NovaUISampleCursor = NovaUI_NewCursor();
        if (instance_exists(oRender)) NovaUI_MakeBackdrop(oRender.NovaFrame);
    }
    var step = global.NovaUISampleStep++;
    var width = display_get_gui_width();
    var height = display_get_gui_height();
    NovaUI_Begin(0, 0, 1);
    NovaUI_Backdrop(0, 0, width, height);
    NovaUI_End();

    NovaUI_BeginPage(0, 0, width, height);
    NovaUI_Heading(28, -22, "Agahnim's Fortress", 19);
    NovaUI_Line(20, 1, 360);

    // Tabs, rows and the cursor
    NovaUI_Panel(20, 12, 150, 118);
    var x = 32;
    var tabs = ["Items", "Gear", "Map"];
    for (var i = 0; i < 3; i++) x += NovaUI_Tab(x, 17, tabs[i], i == 0, 0.95) + 14;
    var rows = [["Resume", ""], ["Music", "80 %"], ["Text speed", "Fast"]];
    for (var i = 0; i < 3; i++) NovaUI_Row(34, 40 + i * 28, 122, 24, rows[i][0], i == (step div 40) mod 3, rows[i][1]);
    NovaUI_Cursor(global.NovaUISampleCursor, 28, 40 + ((step div 40) mod 3) * 28, 134, 24);

    // Slots, pictures, numbers
    NovaUI_Panel(180, 12, 200, 118);
    var items = [sItem_Bow, sItem_Bombs, sItem_Boomerang, sItem_Hookshot, sItem_Lamp];
    for (var i = 0; i < 5; i++) {
        NovaUI_Slot(190 + i * 37, 22, 32, i == 3);
        NovaUI_Icon(items[i], 0, 190 + i * 37 + 4, 26, 24);
    }
    NovaUI_Text(190 + 37 + 30, 40, "12", 0.9, NovaCream, 1);
    NovaUI_Cursor(undefined, 190 + 3 * 37, 22, 32, 32);
    NovaUI_Hearts(190, 60, 5.25, 14, 11, 10, 14);
    NovaUI_Bar(190, 78, 100, 7, 0.62, #58D868);
    NovaUI_Bar(190, 90, 100, 7, 0.3);
    NovaUI_Icon(sItem_Rupee, 2, 302, 80, 14);
    NovaUI_Text(316, 79.5, "1240", 1);
    NovaUI_Icon(sItem_Key, 0, 344, 80, 14);
    NovaUI_Text(359, 79.5, "3", 1);
    NovaUI_Paragraph(190, 100, "Quiet text says what does not matter so much.", 180, 0.8, NovaQuiet);

    // Text
    NovaUI_Panel(20, 140, 230, 60);
    NovaUI_Glass(NovaGlass.Name, 28, 131, NovaUI_TextWidth("Old man") + 14, 17);
    NovaUI_Text(35, 132, "Old man", 1, NovaGold);
    NovaUI_Paragraph(32, 153, "The door is locked. You need a {key} from this floor. Press {@action} to {lift} the pot.", 206, 1.0);
    NovaUI_Button(262, 142, 118, 24, "Try again", true);
    NovaUI_Button(262, 174, 118, 24, "Quit to title", false);
    NovaUI_Paragraph(20, 210, "ABCDEFGHIJKLMNOPQRSTUVWXYZ abcdefghijklmnopqrstuvwxyz 0123456789 .,:;!?'\"()+-*/%&", 360, 0.8);
    NovaUI_Hints([{binding: NovaBinding("nova_bag_previous"), binding2: NovaBinding("nova_bag_next"), label: "Page"}, {binding: NovaConfirmBinding(), label: "Select"}, {binding: NovaBinding(NovaVerb_Back), label: "Close"}], 380, 248);
    NovaUI_End();
}
