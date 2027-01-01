// The place of the title behind the main menu. These are functions of oMenu, which has:
//   PlaceTime     steps since the menu began. It stands still while the question about the statistics comes first
//   PlaceFrom     the step at which the title was left, undefined without a title before it
//   PlaceSeen     steps since the place is there. The program needs a while for it, and the menu does not wait: then it comes out of the dark
//   PlaceUp       so much higher it stands than the middle of the window (NovaHome_Layout)
//
// The menu goes on from the last picture of the title, whatever that was. The camera moves on to the gate in one swing, the hero goes there,
// too, and the logo flies to its corner. What it still lacks comes on the way.

#macro NovaMenuPlace_Swing 110

function NovaMenuPlace_Init() {
    PlaceTime = 0;
    PlaceSeen = 0;
    PlaceIsThere = false;
    PlaceIsDrawn = false;
    PlaceUp = undefined;
    PlaceFrom = global.NovaTitle_Left;
    // How dark it was before
    PlaceDark = PlaceFrom == undefined ? 1 : NovaTitle_Dark(PlaceFrom);
    global.NovaTitle_Left = undefined;
    // The next room takes the place over if it is the title
    PlaceStays = false;
}

function NovaMenuPlace_Step(waits) {
    if (!waits) PlaceTime++;
    // From here on both courses of the title are the same
    if (PlaceTime > NovaMenuPlace_Swing) {
        global.NovaTitle_Course = global.NovaTitle_Film;
        global.NovaTitle_Back = undefined;
    }
    global.NovaTitleWords.gone++;
    if (PlaceIsThere) {
        PlaceSeen++;
        if (PlaceSeen == 1) NovaTitleRain_Begin(60);
        NovaFireworks_Listen((PlaceFrom ?? 700) + PlaceTime);
        NovaRain_Listen((PlaceFrom ?? 700) + PlaceTime);
    } else if (PlaceSeen > 0) {
        PlaceSeen = 0;
        PlaceDark = 1;
    }
    // It goes there softly when buttons come onto the glass or leave it
    var up = NovaHome_Layout().up;
    PlaceUp = lerp(PlaceUp ?? up, up, 0.15);
    global.NovaVista_Who = NovaMenu_Hero();
    global.NovaVista_Lamp = NovaMenu_Lamp();
}

function NovaMenuPlace_Leave() {
    if (!PlaceStays) {
        NovaVista_Close();
        NovaLogo_Free();
    }
}

// To the title again. Only take over the camera and music once the place has come out of the dark
function NovaMenuPlace_GoBack() {
    PlaceStays = true;
    NovaMenu_KeepLast(application_surface, true);
    if (!PlaceIsDrawn || PlaceSeen <= 50) {
        audio_stop_all();
        return;
    }
    var logo = NovaMenuPlace_Logo();
    global.NovaTitle_Back = {used: false, time: max((PlaceFrom ?? 700) + PlaceTime, NovaTitle_Stands), view: NovaMenuPlace_Now(), x: logo.x, y: logo.y, width: logo.width, music: MenuMusic};
    audio_sound_gain(MenuMusic, 0, 350);
}

// Who has a saved run has been through the castle's wall. A new adventure finds it as it was
function NovaMenuPlace_IsWallOpen() { return Page != "setup" && Page != "challenges" && Page != "replace" && NovaVista_HasBeenIn(global.UserIndex); }

// Whether another page hides it. Then its picture is not made. The options hide nothing while they show the buttons on the glass
function NovaMenuPlace_IsHidden() { return BehindMotion.part >= 1 && surface_exists(global.NovaUI.backdrop) && (Page != "options" || NovaOptions_Away() <= 0); }

// While a page comes the place stands still. Nobody sees that behind its glass, and both together are a lot for a small device.
// Its last picture is gone as soon as somebody chooses another quality in the options, or with the OpenGL context, on a phone or for HDR
function NovaMenuPlace_Rests() { return PlaceIsDrawn && NovaVista_HasPicture() && ((Page != "home" && Page != "first") || Update.open || instance_exists(ErrorMsgInst)); }

// Closer to the hero, lower and a bit darker. He stands above the saved run, on the way to the wall. What is before and behind him is out of focus,
// and the rows of the menu have the left for themselves
function NovaMenuPlace_View() {
    var time = PlaceTime + 700, view = NovaVista_Look(787 + 2.5 * sin(time / 410), 2052, 260 + 1.2 * sin(time / 530), 69.8, 1.9);
    var up = PlaceUp ?? NovaHome_Layout().up, high = global.NovaScreen.bottom - global.NovaScreen.top;
    view.up = up * view.lens;
    view.first = 0.5 + (30 - up) / high;
    view.last = 0.5 + (84 - up) / high;
    view.blur = min(1, global.NovaHDBlur * 0.16);
    view.time = time;
    return view;
}

// Where the camera is in this step, also on the way there from the title
function NovaMenuPlace_Now() {
    if (Page == "first") return NovaFirst_View();
    var view = NovaMenuPlace_View();
    if (PlaceFrom == undefined) return view;
    var time = PlaceFrom + PlaceTime;
    view = NovaVista_Between(NovaTitle_View(time), view, NovaTitle_Swing(PlaceTime / NovaMenuPlace_Swing));
    view.time = time;
    return view;
}

function NovaMenuPlace_Draw() {
    var hidden = NovaMenuPlace_IsHidden();
    PlaceIsThere = NovaVista_Open();
    if (!PlaceIsThere) {
        PlaceIsThere = PlaceSeen > 0 && NovaVista_HasPicture();
        PlaceIsDrawn = false;
        return;
    }
    if (PlaceFrom == undefined || PlaceTime > NovaMenuPlace_Swing || NovaMenuPlace_Rests()) NovaVista_Prepare();
    if (hidden || PlaceSeen == 0) NovaVista_OpenWall(NovaMenuPlace_IsWallOpen());
    if (hidden || NovaMenuPlace_Rests()) return;
    var view = NovaMenuPlace_Now();
    view.swift = true;
    NovaVista_DrawHero(NovaVista_HeroX, NovaVista_HeroY);
    NovaVista_Draw(view);
    PlaceIsDrawn = true;
    beyond_place("Title", false);
}

function NovaMenuPlace_Show() {
    var seen = global.NovaScreen;
    if (NovaMenuPlace_IsHidden()) return;
    NovaVista_Show(seen.left, seen.top, seen.right - seen.left, seen.bottom - seen.top);
    NovaTitle_Cover(c_black, PlaceDark * (1 - NovaTitle_Smooth(0, 50, PlaceSeen)));
}

// The logo in its corner over the rows, or on its way there
function NovaMenuPlace_Logo() {
    var home = NovaHome_Layout(), fit = NovaMenu_FindFit(NovaHome_Boxes());
    var there = {x: home.name_x + home.name_w / 2, y: home.name_y + NovaLogo_GateY * home.name_w / NovaLogo_Wide, width: home.name_w * fit.scale};
    there.x = 200 + (there.x - 200) * fit.scale + fit.shift;
    there.y = (there.y + 38) * fit.scale - 38 + fit.drop;
    var time = (PlaceFrom ?? 700) + PlaceTime;
    var logo = NovaTitle_Logo(time);
    if (PlaceFrom == undefined) {
        logo.x = there.x;
        logo.y = there.y;
        logo.width = there.width;
    } else {
        var part = NovaTitle_Swing(PlaceTime / 40), come = NovaTitle_Smooth(0, 34, PlaceTime);
        logo.x = lerp(logo.x, there.x, part);
        logo.y = lerp(logo.y, there.y, part);
        logo.width = lerp(logo.width, there.width, part);
        logo.closer = lerp(logo.closer, 1, come);
        logo.stones = lerp(logo.stones, 1, min(1, come * 2));
        logo.wall = lerp(logo.wall, 1, max(0, come * 1.5 - 0.5));
        logo.painted = lerp(logo.painted, 1, come);
        logo.reach = lerp(logo.reach, 8, come);
        logo.strength = lerp(logo.strength, 1, come);
        for (var i = 0; i < 3; i++) logo.letters[i] = lerp(min(logo.letters[i], 1 + 9 * logo.steps[i]), 1 + 9 * logo.steps[i], come);
    }
    return logo;
}

function NovaMenuPlace_DrawLogo() {
    var logo = NovaMenuPlace_Logo();
    if (NovaMenu_Dissolved() > 0) {
        var scale = logo.width / NovaLogo_Wide;
        NovaLogo_Draw(logo.x - NovaLogo_GateX * scale, logo.y - NovaLogo_GateY * scale, logo.width, 1 - NovaMenu_Dissolved(), -1, logo.light);
    } else NovaTitle_DrawLogo(logo);
}
