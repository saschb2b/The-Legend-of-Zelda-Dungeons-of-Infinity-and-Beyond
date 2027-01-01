// The title. These are functions of oTitle, which only counts its steps: everything that is seen and heard follows from `Time`, because
// the music has fixed places.
//
//    44  the light in the dark waits until the place is there. On a slow computer that takes some seconds, and it breathes. A player has seen it since
//        the program began, and here it goes on: `Waits` counts all of these steps
//    45  it flares up: it is the light at the end of the gates in our logo. We go backwards, and one gate after the other joins the row, until
//        the castle's front stands there at 180
//   174  its wall comes out of the ground to both sides, battlement after battlement, until 232
//   195  the introduction begins. The highest towers of the castle come out of the dark, and the camera sinks through the clouds down to its
//        wall, before which it rains. From there it goes back over the forest
//   285  the rain sets in, and is heard from now on until the game has its own (NovaTitleRain.gml)
//   409  its loudest beat: lightning strikes behind the castle, the first moment one sees where one is
//   330  the letters appear, DUNGEONS OF until 430, INFINITY until 560
//   565  the main theme. The camera rests far behind the hero, who stands in the light of his lamp where every adventure begins
//   639  from here on anything that is pressed leads into the menu, and from the beginning on unless the options say that the title is not to
//        be skipped
//   662  AND BEYOND, whole at the strong beat of 704. A gleam runs over the name at the chime of 673, and again every 520 steps
//   764  what to press, and nothing else (NovaTitleWords.gml)
//
// Who starts the game for the first time has looked at the finished title for a minute already: it stands on the page that fetches the original. For them
// it goes on where that page ends. The name is there from the beginning, alone in the dark until the place is, and one hears the rain. Then the main
// theme begins, and the light comes up over a place that lives now. A second later stands there what to press.
//
// And who comes back from the menu finds it as it was: camera and name go the way that they have come, and the main theme begins again.

#macro NovaTitle_Spark 45
#macro NovaTitle_Intro 195
#macro NovaTitle_Rain 285
#macro NovaTitle_Bolt 409
#macro NovaTitle_Theme 565
#macro NovaTitle_Start 639
#macro NovaTitle_Chime 673

// The steps of its course: before `opens` it waits until the place is there. What stands in pairs goes on from the first one to the second. `keeps` is how
// long the windows behind the letters lose their light, `theme` when the music begins, `beyond` when the last line of the name comes, `leaves` when something that is pressed leads into
// the menu for sure, and `skips` whether the options may allow that sooner. `far` is how much further away the camera stands when the light comes
global.NovaTitle_Film = {opens: NovaTitle_Spark, light: [NovaTitle_Intro, NovaTitle_Rain], rain: NovaTitle_Rain, bolt: NovaTitle_Bolt, keeps: [NovaTitle_Bolt, 620],
    theme: NovaTitle_Theme, beyond: 660, words: 764, leaves: NovaTitle_Start, skips: true, far: 0};
// At the very first start. The page needs as many steps to go as the small light has before the spark
global.NovaTitle_First = {opens: NovaTitle_Theme, light: [NovaTitle_Theme, NovaTitle_Theme + 60], rain: NovaTitle_Theme - 43, bolt: NovaTitle_Theme + 14, keeps: [0, 1],
    theme: NovaTitle_Theme, beyond: 0, words: NovaTitle_Theme + 30, leaves: NovaTitle_Theme + 20, skips: false, far: 0.11};
global.NovaTitle_Course = global.NovaTitle_Film;

// The step at which the title was left for the menu, undefined when that has another beginning
global.NovaTitle_Left = undefined;

// What the way back from there begins with, undefined without that: the step, where the camera is, x, y and width of the logo, and the music of the menu
global.NovaTitle_Back = undefined;
#macro NovaTitle_Stands 800     // from this step on all of the title is there
#macro NovaTitle_Rests 12       // so long camera and logo stay where they are until the page of the menu has faded, or one would see the name twice

// From 0 to 1 between two steps: soft at both ends, or quick at first and slower and slower
function NovaTitle_Smooth(from, to, at) {
    var part = clamp((at - from) / (to - from), 0, 1);
    return part * part * (3 - 2 * part);
}
function NovaTitle_Ease(from, to, at) {
    var part = 1 - clamp((at - from) / (to - from), 0, 1);
    return 1 - part * part * part;
}
// Sets off quickly and arrives slowly
function NovaTitle_Swing(part) {
    part = clamp(part, 0, 1);
    var early = part * part * (3 - 2 * part), late = 1 - power(1 - part, 3);
    return lerp(early, late, 0.55);
}
// Lights up at once and fades
function NovaTitle_Flash(from, length, at) { return at < from ? 0 : max(0, 1 - (at - from) / length); }

// Both ways back begin with the whole title. Only a menu that has its picture already can hand over the camera as well.
global.NovaTitle_Returning = false;
function NovaTitle_Return() {
    global.NovaTitle_Returning = true;
    room_goto(Room_Title);
}

function NovaTitle_Init() {
    var back = global.NovaTitle_Back;
    if (back != undefined && back.used) back = undefined;
    if (back == undefined) {
        global.NovaTitle_Back = undefined;
        NovaVista_Remember();
    }
    if (!global.NovaTitle_Returning) {
        global.NovaTitle_Course = beyond_title_stood() ? global.NovaTitle_First : global.NovaTitle_Film;
        Time = global.NovaTitle_Course.opens - NovaTitle_Spark;
    } else {
        global.NovaTitle_Returning = false;
        if (back != undefined) back.used = true;
        Time = back == undefined ? NovaTitle_Stands : back.time;
        global.NovaTitle_Course = {opens: 0, light: [0, 1], rain: back == undefined ? Time + 1 : 0, bolt: NovaTitle_Bolt, keeps: [NovaTitle_Bolt, 620],
            theme: Time + 1, beyond: 660, words: back == undefined ? Time - NovaTitleWords_Comes : Time + 50, leaves: 0, skips: true, far: 0};
    }
    Waits = beyond_waited();
    PlaceIsThere = false;
    Music = noone;
    NovaTitleWords_Begin();
    application_surface_draw_enable(true);
    audio_group_set_gain(audiogroup_Music, global.MusicVol, 0);
    audio_group_set_gain(audiogroup_SFX, global.SFXVol, 0);
    // What the room has of the title that was here before
    var old = ["BW", "Sparkles", "Effect_Contrast", "Foreground", "Effect_Pixelate", "Effect_Water", "Water", "Backgrounds_1"];
    for (var i = 0; i < array_length(old); i++) layer_set_visible(old[i], false);
    instance_create_layer(0, 0, "System", oNovaScreen);
}

function NovaTitle_Waiting(time) { return time == global.NovaTitle_Course.opens - 1 && !PlaceIsThere; }

function NovaTitle_Step() {
    if (global.NovaFirst) NovaParty_Listen();
    AltTabCheck();
    // Started for the benchmark, which begins in the menu
    if (beyond_bench_asked() && PlaceIsThere) {
        room_goto_next();
        exit;
    }
    var course = global.NovaTitle_Course;
    if (Time < course.opens) Waits++;
    if (NovaTitle_Waiting(Time)) return;
    Time++;
    if (Time == NovaTitle_Spark) audio_play_sound(Sound_RupeeGet, 1, false);
    if (Time == NovaTitle_Intro) Music = audio_play_sound(Music_Title_Intro, 1, false);
    if (Time == course.rain) NovaTitleRain_Begin(105);
    if (Time == course.theme) Music = audio_play_sound(Music_Title_Main, 1, false);
    if (global.NovaTitle_Back != undefined && Time == global.NovaTitle_Back.time + 24) audio_stop_sound(global.NovaTitle_Back.music);
    if (Time == NovaTitle_Chime) audio_play_sound(Sound_KinstoneConnect, 1, false);
    NovaFireworks_Listen(Time);
    NovaRain_Listen(Time);
    NovaTitleWords_Step();

    if (DEBUG && keyboard_check_pressed(vk_escape)) game_end();
    else if ((Time >= course.leaves || (course.skips && (DEBUG || global.CanSkipTitle))) && NovaAnything_Pressed()) {
        // The menu goes on from here (NovaMenuPlace.gml)
        global.NovaTitle_Left = Time;
        NovaTitleWords_Answer(Time);
        if (audio_is_playing(Music)) audio_sound_gain(Music, 0, 350);
        if (global.NovaTitle_Back != undefined) audio_stop_sound(global.NovaTitle_Back.music);
        input_clear_momentary(true);
        NovaTap_Rest();
        room_goto_next();
    }
}

// ---- The place

// As the camera sees it at a step of the title. It begins in the clouds around the highest towers of the castle and sinks past them, down to
// the wall with its torches. From there it goes back over the crowns until it sees the whole way and the hero
function NovaTitle_View(time) {
    var course = global.NovaTitle_Course;
    var sink = NovaTitle_Smooth(NovaTitle_Intro - 45, 395, time), back = NovaTitle_Smooth(335, NovaTitle_Theme + 14, time);
    // Later it never stands quite still
    var drift = NovaTitle_Smooth(500, 1000, time), turn = (time - 500) / 60;
    var x = lerp(lerp(790, 936, sink), 908, back) + 5 * drift * sin(turn / 8.3);
    var y = lerp(lerp(700, 850, sink), 2212, back) + 4 * drift * sin(turn / 13.7);
    var z = lerp(lerp(600, 96, sink), 330, back) + 3 * drift * sin(turn / 11.1);
    var far = course.far * (1 - NovaTitle_Ease(course.light[0], course.light[0] + 240, time));
    var view = NovaVista_Look(x, y, z, lerp(lerp(88, 83, sink), 75.17 + NovaVista_Raised(), back), lerp(1.6, 1.69, back) + far);
    var goes = global.NovaTitle_Back;
    if (goes != undefined && time < goes.time + NovaTitle_Rests + NovaMenuPlace_Swing) view = NovaVista_Between(goes.view, view, NovaTitle_Swing((time - goes.time - NovaTitle_Rests) / NovaMenuPlace_Swing));
    view.time = time;
    view.clouds = 1 - NovaTitle_Smooth(250, 380, time);
    view.veil = 0.94 * exp(-sqr((time - 282) / 26));
    view.storm = NovaTitle_Smooth(NovaTitle_Rain, 390, time);
    NovaTitle_KeepDark(view, NovaTitle_Smooth(course.keeps[0], course.keeps[1], time));
    var strike = NovaTitle_StrikeAfter(time);
    view.wait = strike > time ? strike - time : -1;
    view.strikes = time >= strike && time < strike + 3 ? 1 : 0;
    // Two of the low beats before the loudest one flicker in the clouds
    if (time >= 302 && time < 322) view.wait = 319 - time;
    else if (time >= 351 && time < 371) view.wait = 368 - time;
    return view;
}

// While the letters come, so much of the castle behind them has no light in its windows any more. One would read it as a part of a letter
function NovaTitle_KeepDark(view, part) {
    var seen = global.NovaScreen, wide = seen.right - seen.left, high = seen.bottom - seen.top, logo = NovaTitle_LogoPlace(), scale = logo.width / NovaLogo_Wide;
    view.name_x = (logo.x - seen.left) / wide;
    view.name_y = (logo.y + (NovaLogo_High / 2 - NovaLogo_GateY) * scale - seen.top) / high;
    view.name_wide = part * NovaLogo_Wide / 2 * scale / wide;
    view.name_high = part * NovaLogo_High / 2 * scale / high;
}

// When lightning strikes the next time, or since it did, for as long as it does. After the first one it comes again every 7 to 12 seconds
function NovaTitle_StrikeAfter(time) {
    var bolt = global.NovaTitle_Course.bolt;
    if (time < bolt + 3) return bolt;
    var number = max(0, floor((time - bolt) / 570) - 1);
    for (;;) {
        var at = bolt + 570 * (number + 1) + 260 * frac(sin(number * 12.9898 + 1) * 43758.5453);
        if (time < at + 3) return at;
        number++;
    }
}

// How much of the dark at the beginning is left
function NovaTitle_Dark(time) {
    var light = global.NovaTitle_Course.light;
    return 1 - NovaTitle_Smooth(light[0], light[1], time);
}

function NovaTitle_DrawPlace() {
    PlaceIsThere = NovaVista_Open();
    // Before the spark nothing is seen of it yet, but the first pictures make much that stays
    if (!PlaceIsThere || (Time >= NovaTitle_Spark && Time < NovaTitle_Intro - 2)) return;
    // Lightning makes him look up, for a second
    NovaVista_DrawHero(NovaVista_HeroX, NovaVista_HeroY, -1, global.NovaVista_Who, NovaTitle_StrikeAfter(Time - 66) <= Time - 6);
    NovaVista_Draw(NovaTitle_View(Time));
    if (Time > NovaTitle_Theme + 20) NovaVista_Prepare();
    beyond_place("Title", false);
}

function NovaTitle_Cover(colour, alpha) {
    if (alpha <= 0) return;
    var seen = global.NovaScreen;
    draw_set_color(colour);
    draw_set_alpha(alpha);
    draw_rectangle(seen.left - 1, seen.top - 1, seen.right + 1, seen.bottom + 1, false);
    draw_set_alpha(1);
    draw_set_color(c_white);
}

// ---- The logo

// Where the logo stands above the place: x and y of the light in its gate, and its width
function NovaTitle_LogoPlace() {
    var seen = global.NovaScreen;
    var wide = seen.right - seen.left, high = seen.bottom - seen.top;
    // The higher a window is, the more of its width the name takes (Heights::place_of has the same numbers)
    var width = min(high * lerp(0.66, 0.72, clamp((high / wide - 0.75) / 0.375, 0, 1)), wide * 0.90);
    // On an upright screen there is more room above it
    var top = seen.top + high * lerp(0.016, 0.085, clamp((high / wide - 0.8) / 0.8, 0, 1));
    return {x: (seen.left + seen.right) / 2, y: top + NovaLogo_GateY * width / NovaLogo_Wide, width: width};
}

// The logo at a step of the title: where it is and how far its parts have come. Line 0 of the letters is DUNGEONS OF, 1 INFINITY, 2 AND BEYOND
function NovaTitle_Logo(time) {
    var seen = global.NovaScreen, course = global.NovaTitle_Course;
    var there = NovaTitle_LogoPlace(), goes = global.NovaTitle_Back;
    if (goes != undefined) {
        var part = NovaTitle_Swing((time - goes.time - NovaTitle_Rests) / 40);
        there = {x: lerp(goes.x, there.x, part), y: lerp(goes.y, there.y, part), width: lerp(goes.width, there.width, part)};
    }
    // The light burns in the middle of the dark, near us. While the wall comes we move away from it, then it all goes to its place
    var move = NovaTitle_Smooth(222, 335, time);
    var size = lerp(lerp(6.2, 4.4, NovaTitle_Smooth(60, 172, time)), 1.5, NovaTitle_Smooth(164, 240, time));
    var shine = 0.9 * NovaTitle_Flash(NovaTitle_Theme, 46, time) + 0.30 * NovaTitle_Flash(course.bolt, 14, time) + 0.35 * NovaTitle_Flash(NovaTitle_Chime + 31, 30, time);
    return {x: there.x, y: lerp((seen.top + seen.bottom) / 2, there.y, move), width: there.width * lerp(size, 1, move),
        closer: NovaTitle_Closer(time), stones: clamp((time - 140) / 40, 0, 1), wall: clamp((time - 174) / 58, 0, 1), painted: NovaTitle_Smooth(196, 232, time),
        reach: 0.05 + 2.3 * NovaTitle_Smooth(46, 112, time) + 6 * NovaTitle_Smooth(150, 200, time), strength: NovaTitle_Smooth(48, 64, time),
        around: (0.5 * NovaTitle_Smooth(50, 80, time) + 0.5 * NovaTitle_Smooth(156, 166, time) * sqr(NovaTitle_Flash(160, 44, time))) * (1 - NovaTitle_Smooth(196, 232, time)),
        light: NovaLogo_Life(time) * NovaTitle_Smooth(232, 330, time) + 0.8 * sqr(NovaTitle_Flash(course.bolt, 40, time)) * (global.NovaFlashes / 10),
        letters: [(time - 330) / 34, (time - 425) / 44, (time - course.beyond) / 20], steps: [7.5 / 34, 13 / 44, 3.2 / 20],
        shine: sqr(shine) * (global.NovaFlashes / 10), gleam: NovaTitle_Gleam(time)};
}

// How much closer to us the castle is than at the end. Every gate is 0.7 times as large as the one before it, and six of them go by
function NovaTitle_Closer(time) {
    var part = clamp((time - 46) / 128, 0, 1), late = 1 - part;
    return power(0.7, -6.5 * (1 - 0.62 * (1 - late * late * late) - 0.38 * part * part * (3 - 2 * part)));
}

// Where the gleam is, in widths of the logo
function NovaTitle_Gleam(time) {
    if (time >= NovaTitle_Chime && time < NovaTitle_Chime + 72) return -0.3 + 1.6 * NovaTitle_Smooth(NovaTitle_Chime, NovaTitle_Chime + 72, time);
    var again = (time - NovaTitle_Chime) mod 520;
    if (time > NovaTitle_Chime + 72 && again < 90) return -0.3 + 1.6 * NovaTitle_Smooth(0, 90, again);
    return -1;
}

// On whole pixels of the screen, so its edges are the same at every step
function NovaTitle_DrawLogo(logo) {
    var seen = global.NovaScreen;
    var scale = logo.width / NovaLogo_Wide;
    var left = seen.left + round((logo.x - NovaLogo_GateX * scale - seen.left) * seen.scale) / seen.scale;
    var top = seen.top + round((logo.y - NovaLogo_GateY * scale - seen.top) * seen.scale) / seen.scale;
    NovaLogo_DrawParts(left, top, logo.width, logo);
}

// The first moment of the light, and what glows in the air between the gates and stays behind with them
function NovaTitle_DrawSparks(logo) {
    var time = Time, x = logo.x, y = logo.y, gate = NovaLogo_GateHalf * logo.width / NovaLogo_Wide;
    NovaLogo_Begin(shd_NovaSpark);
    var there = NovaTitle_Smooth(48, 64, time) * (1 - NovaTitle_Smooth(150, 176, time));
    for (var i = 1; i <= 30 && there > 0; i++) {
        var chance = frac(abs(sin(i * 12.9898)) * 43758.5453), other = frac(abs(sin(i * 78.233)) * 12543.1234), third = frac(abs(sin(i * 37.719)) * 27183.733);
        // Between which gates it is, and where on the way through them. It rises slowly
        var size = power(0.7, 9 * other - 0.4) * logo.closer, from = 0.30 + 0.36 * third, turn = chance * 2 * pi;
        var px = cos(turn) * from * size, py = (sin(turn) * from * 0.75 - 0.12 - 0.0016 * (time - 46) * other) * size;
        var far = abs(px) + abs(py), light = there * clamp((far - 0.16) / 0.12, 0, 1) * exp(-0.9 * sqr(far / logo.reach));
        if (light > 0.02) NovaLogo_Spark(x + px * gate, y + py * gate, max(0.05, 0.16 * size * (0.5 + chance)) * gate, #FFC060, 0.9 * light);
    }
    var spark = NovaTitle_Smooth(NovaTitle_Spark, 54, time) * (1 - NovaTitle_Smooth(64, 104, time));
    if (spark > 0) NovaLogo_Spark(x, y, 2.6 * (1 + 0.7 * NovaTitle_Flash(NovaTitle_Spark, 14, time)) * gate, #FFC060, spark);
    NovaLogo_End();
}

function NovaTitle_Draw() {
    var seen = global.NovaScreen;
    var dark = NovaTitle_Dark(Time);
    if (dark < 1) NovaVista_Show(seen.left, seen.top, seen.right - seen.left, seen.bottom - seen.top);
    NovaTitle_Cover(c_black, dark);
    if (Time < NovaTitle_Spark + 11) {
        // The light that was there while the game was loading, and what it said if it goes on for long
        NovaUI_BeginMenu();
        gpu_set_colorwriteenable(true, true, true, false); // the picture stays opaque
        var x = (seen.left + seen.right) / 2, y = (seen.top + seen.bottom) / 2, breath = 0.75 + 0.25 * cos(Waits * 2 * pi / 170);
        var says = NovaTitle_Smooth(60, 120, Waits) * (1 - NovaTitle_Smooth(NovaTitle_Spark - 1, NovaTitle_Spark + 9, Time));
        NovaLoading_DrawLight(x, y, breath * (1 - NovaTitle_Smooth(NovaTitle_Spark + 5, NovaTitle_Spark + 11, Time)), says);
        NovaLoading_DrawWord(x, y, says);
        gpu_set_colorwriteenable(true, true, true, true);
        NovaUI_End();
    }
    if (Time >= NovaTitle_Spark) {
        var logo = NovaTitle_Logo(Time);
        // As long as it waits, the light in the gate breathes like the small one
        if (Time < global.NovaTitle_Course.opens) logo.light += 0.4 * sin(Waits * 2 * pi / 170);
        NovaTitle_DrawLogo(logo);
        if (Time < 176) NovaTitle_DrawSparks(logo);
    }
    NovaTouch_Only();
    if (Time >= NovaTitle_Spark) NovaTitleWords_Draw(Time, Waits);
    // Who comes back from the menu sees it fade
    NovaMenu_DrawLast(seen.left, seen.top, seen.right - seen.left, seen.bottom - seen.top);
}
