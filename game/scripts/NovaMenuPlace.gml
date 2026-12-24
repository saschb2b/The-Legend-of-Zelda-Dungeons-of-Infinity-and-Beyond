// The place of the title behind the main menu. These are functions of oMenu, which has:
//   PlaceTime     steps since the menu began
//   PlaceFrom     the step at which the title was left, undefined without a title before it
//
// The menu goes on from the last picture of the title, whatever that was. The camera moves on to the gate in one swing, the hero goes there,
// too, and the logo flies to its corner. What it still lacks comes on the way.

#macro NovaMenuPlace_Swing 110

function NovaMenuPlace_Init() {
    PlaceTime = 0;
    PlaceFrom = global.NovaTitle_Left;
    global.NovaTitle_Left = undefined;
    // The next room takes the place over if it is the title
    PlaceStays = false;
}

function NovaMenuPlace_Step() { PlaceTime++; }

function NovaMenuPlace_Leave() {
    if (!PlaceStays) {
        NovaVista_Close();
        NovaLogo_Free();
    }
}

// Whether another page hides it. Then its picture is not made
function NovaMenuPlace_IsHidden() { return BehindMotion.part >= 1 && surface_exists(global.NovaUI.backdrop); }

// The gate at the right, near and a bit darker. The rows of the menu stand at the left
function NovaMenuPlace_View() {
    var seen = global.NovaScreen, time = PlaceTime + 700, near = 1.42;
    var width = (seen.right - seen.left) / near, height = (seen.bottom - seen.top) / near;
    return {x: 352 - 88 / near + 2.5 * sin(time / 410), y: 100, z: 21 + 1.2 * sin(time / 530), tilt: 61, away: 1000, width: width, height: height, storm: 0.25, open: 1,
        flash: 0, bolt: 0, bolt_at: 0, strike: 0, lamps: 1, first: 0.30, last: 0.62, blur: min(1, global.NovaHDBlur * 0.16), time: time};
}

function NovaMenuPlace_Draw() {
    // Behind a page it may change to what suits the computer
    var hidden = NovaMenuPlace_IsHidden();
    if (!NovaVista_Open(hidden) || hidden) return;
    if (PlaceTime > NovaMenuPlace_Swing) NovaHD_Rest(false);
    var view = NovaMenuPlace_View(), y = 90;
    if (PlaceFrom != undefined) {
        var time = PlaceFrom + PlaceTime;
        view = NovaVista_Between(NovaTitle_View(time), view, NovaTitle_Swing(PlaceTime / NovaMenuPlace_Swing));
        view.time = time;
        // He sets off a little later and stops before the gate
        y = max(90, 166 - 0.55 * max(0, PlaceTime - 22));
    }
    NovaVista_DrawHero(352, y, y > 90 && y < 166 ? PlaceTime * 0.27 : -1);
    NovaVista_Draw(view);
    beyond_place("Title", false);
}

function NovaMenuPlace_Show() {
    var seen = global.NovaScreen;
    if (NovaMenuPlace_IsHidden()) return;
    NovaVista_Show(seen.left, seen.top, seen.right - seen.left, seen.bottom - seen.top);
    if (PlaceFrom == undefined) return;
    NovaTitle_Cover(c_black, NovaTitle_Dark(PlaceFrom) * (1 - NovaTitle_Smooth(0, 50, PlaceTime)));
    if (PlaceTime < 10) NovaTitle_DrawPrompt(PlaceFrom + PlaceTime, 1 - PlaceTime / 10);
}

// The logo in its corner over the rows, or on its way there
function NovaMenuPlace_DrawLogo() {
    var width = 168;
    var there = {x: 34 + width / 2, y: -31 + NovaLogo_RingY * width / NovaLogo_Wide, width: width};
    var fit = NovaMenu_FindFit(NovaHome_Boxes());
    there = {x: 200 + (there.x - 200) * fit.scale + fit.shift, y: (there.y + 38) * fit.scale - 38 + fit.drop, width: width * fit.scale};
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
        logo.ring = lerp(logo.ring, 1, come);
        logo.key = lerp(logo.key, 1, come);
        for (var i = 0; i < 3; i++) logo.letters[i] = lerp(min(logo.letters[i], 1 + 9 * logo.steps[i]), 1 + 9 * logo.steps[i], come);
    }
    if (NovaMenu_Dissolved() > 0) {
        var scale = logo.width / NovaLogo_Wide;
        NovaLogo_Draw(logo.x - NovaLogo_RingX * scale, logo.y - NovaLogo_RingY * scale, logo.width, 1 - NovaMenu_Dissolved());
    } else NovaTitle_DrawLogo(logo);
}
