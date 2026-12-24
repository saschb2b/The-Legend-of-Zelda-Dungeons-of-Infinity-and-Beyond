// The title. These are functions of oTitle, which only counts its steps: everything that is seen and heard follows from `Time`, because
// the music has fixed places.
//
//    44  the light in the dark waits until the place is there. On a slow computer that takes some seconds, and it breathes
//    45  it becomes a spark and draws the ring of our logo until 170
//   165  keys grow out of both of its sides until 230
//   195  the introduction begins. The highest towers of the castle come out of the dark, and the camera sinks through the clouds down to its
//        wall, before which it rains. From there it goes back over the forest
//   285  the rain sets in, and is heard from now on until the game has its own (NovaTitleRain.gml)
//   409  its loudest beat: lightning strikes behind the castle, the first moment one sees where one is
//   330  the letters appear, DUNGEONS OF until 430, INFINITY until 560
//   565  the main theme. The camera rests far behind the hero, who stands in the light of his lamp where every adventure begins
//   639  from here on a button leads into the menu, on a touch screen a tap anywhere, and from the beginning on unless the options say that
//        the title is not to be skipped
//   662  AND BEYOND, whole at the strong beat of 704. A gleam runs over the name at the chime of 673, and again every 520 steps

#macro NovaTitle_Spark 45
#macro NovaTitle_Intro 195
#macro NovaTitle_Rain 285
#macro NovaTitle_Bolt 409
#macro NovaTitle_Theme 565
#macro NovaTitle_Start 639
#macro NovaTitle_Chime 673

// The step at which the title was left for the menu, undefined when that has another beginning
global.NovaTitle_Left = undefined;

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

function NovaTitle_Init() {
    Time = 0;
    Waits = 0;
    PlaceIsThere = false;
    NovaVista_Remember();
    Music = noone;
    application_surface_draw_enable(true);
    audio_group_set_gain(audiogroup_Music, global.MusicVol, 0);
    audio_group_set_gain(audiogroup_SFX, global.SFXVol, 0);
    // What the room has of the title that was here before
    var old = ["BW", "Sparkles", "Effect_Contrast", "Foreground", "Effect_Pixelate", "Effect_Water", "Water", "Backgrounds_1"];
    for (var i = 0; i < array_length(old); i++) layer_set_visible(old[i], false);
    instance_create_layer(0, 0, "System", oNovaScreen);
}

function NovaTitle_Step() {
    AltTabCheck();
    if (Time == NovaTitle_Spark - 1 && !PlaceIsThere) {
        Waits++;
        return;
    }
    Time++;
    if (Time == NovaTitle_Spark) audio_play_sound(Sound_RupeeGet, 1, false);
    if (Time == NovaTitle_Intro) Music = audio_play_sound(Music_Title_Intro, 1, false);
    if (Time == NovaTitle_Rain) NovaTitleRain_Begin(105);
    if (Time == NovaTitle_Theme) Music = audio_play_sound(Music_Title_Main, 1, false);
    if (Time == NovaTitle_Chime) audio_play_sound(Sound_KinstoneConnect, 1, false);

    if ((Time >= NovaTitle_Start || DEBUG || global.CanSkipTitle) && (NovaConfirmPressed() || NovaTouch_Tapped())) {
        // The menu goes on from here (NovaMenuPlace.gml)
        global.NovaTitle_Left = Time;
        if (audio_is_playing(Music)) audio_sound_gain(Music, 0, 350);
        input_clear_momentary(true);
        room_goto_next();
        exit;
    }
    if (DEBUG && keyboard_check_pressed(vk_escape)) game_end();
}

// ---- The place

// As the camera sees it at a step of the title. It begins in the clouds around the highest towers of the castle and sinks past them, down to
// the wall with its torches. From there it goes back over the crowns until it sees the whole way and the hero
function NovaTitle_View(time) {
    var sink = NovaTitle_Smooth(NovaTitle_Intro - 45, 395, time), back = NovaTitle_Smooth(335, NovaTitle_Theme + 14, time);
    // Later it never stands quite still
    var drift = NovaTitle_Smooth(500, 1000, time), turn = (time - 500) / 60;
    var x = lerp(lerp(790, 936, sink), 940, back) + 5 * drift * sin(turn / 8.3);
    var y = lerp(lerp(700, 850, sink), 2212, back) + 4 * drift * sin(turn / 13.7);
    var z = lerp(lerp(600, 96, sink), 385, back) + 3 * drift * sin(turn / 11.1);
    var view = NovaVista_Look(x, y, z, lerp(lerp(88, 83, sink), 73.33 + NovaVista_Raised(), back), lerp(1.6, 1.69, back));
    view.time = time;
    view.clouds = 1 - NovaTitle_Smooth(250, 380, time);
    view.veil = 0.94 * exp(-sqr((time - 282) / 26));
    view.storm = NovaTitle_Smooth(NovaTitle_Rain, 390, time);
    var strike = NovaTitle_StrikeAfter(time);
    view.wait = strike > time ? strike - time : -1;
    view.strikes = time >= strike && time < strike + 3 ? 1 : 0;
    // Two of the low beats before the loudest one flicker in the clouds
    if (time >= 302 && time < 322) view.wait = 319 - time;
    else if (time >= 351 && time < 371) view.wait = 368 - time;
    return view;
}

// When lightning strikes the next time, or since it did, for as long as it does. After the loudest beat it comes again every 7 to 12 seconds
function NovaTitle_StrikeAfter(time) {
    if (time < NovaTitle_Bolt + 3) return NovaTitle_Bolt;
    var number = max(0, floor((time - NovaTitle_Bolt) / 570) - 1);
    for (;;) {
        var at = NovaTitle_Bolt + 570 * (number + 1) + 260 * frac(sin(number * 12.9898 + 1) * 43758.5453);
        if (time < at + 3) return at;
        number++;
    }
}

// How much of the dark at the beginning is left
function NovaTitle_Dark(time) { return 1 - NovaTitle_Smooth(NovaTitle_Intro, 285, time); }

function NovaTitle_DrawPlace() {
    PlaceIsThere = NovaVista_Open(Time < NovaTitle_Spark);
    if (Time > NovaTitle_Chime + 72) NovaHD_Rest(false);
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

// Where the logo stands above the place: x and y of its ring, and its width
function NovaTitle_LogoPlace() {
    var seen = global.NovaScreen;
    var wide = seen.right - seen.left, high = seen.bottom - seen.top;
    var width = min(high * 0.66, wide * 0.90);
    // On an upright screen there is more room above it
    var top = seen.top + high * lerp(0.016, 0.085, clamp((high / wide - 0.8) / 0.8, 0, 1));
    return {x: (seen.left + seen.right) / 2, y: top + NovaLogo_RingY * width / NovaLogo_Wide, width: width};
}

// The logo at a step of the title: where it is and how far its parts have come. Line 0 of the letters is DUNGEONS OF, 1 INFINITY, 2 AND BEYOND
function NovaTitle_Logo(time) {
    var seen = global.NovaScreen;
    var there = NovaTitle_LogoPlace();
    // The spark draws in the middle of the dark, near us. While the keys grow it moves away, then it all goes to its place
    var move = NovaTitle_Smooth(222, 335, time);
    var closing = NovaTitle_Flash(164, 62, time) * NovaTitle_Smooth(162, 168, time);
    var glow = 0.9 * NovaTitle_Flash(NovaTitle_Theme, 46, time) + 0.30 * NovaTitle_Flash(NovaTitle_Bolt, 14, time) + 0.35 * NovaTitle_Flash(NovaTitle_Chime + 31, 30, time);
    return {x: there.x, y: lerp((seen.top + seen.bottom) / 2, there.y, move), width: there.width * lerp(lerp(2.5, 1.5, NovaTitle_Smooth(160, 235, time)), 1, move),
        ring: NovaTitle_RingPart(time), key: NovaTitle_KeyPart(time), flare: sqr(max(1.1 * closing, 0.8 * NovaTitle_Flash(NovaTitle_Bolt, 40, time))),
        letters: [(time - 330) / 34, (time - 425) / 44, (time - 660) / 20], steps: [7.5 / 34, 13 / 44, 3.2 / 20],
        glow: glow * glow, gleam: NovaTitle_Gleam(time)};
}

function NovaTitle_RingPart(time) { return NovaTitle_Smooth(56, 166, time) * 0.65 + clamp((time - 56) / 110, 0, 1) * 0.35; }
function NovaTitle_KeyPart(time) { return NovaTitle_Ease(170, 228, time); }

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
    var left = seen.left + round((logo.x - NovaLogo_RingX * scale - seen.left) * seen.scale) / seen.scale;
    var top = seen.top + round((logo.y - NovaLogo_RingY * scale - seen.top) * seen.scale) / seen.scale;
    NovaLogo_DrawParts(left, top, logo.width, logo);
}

// The way of the spark around the ring, in pixels of the logo from its middle
function NovaTitle_RingAt(part) {
    var turn = (0.25 - part) * 2 * pi;
    var across = cos(turn) / (1 + sin(turn) * sin(turn));
    return {x: 118 * across, y: 128 * sin(turn) * across};
}

// The spark itself, what flies off it, and later the two at the ends of the keys
function NovaTitle_DrawSparks(logo) {
    var time = Time, x = logo.x, y = logo.y, scale = logo.width / NovaLogo_Wide;
    NovaLogo_Begin(shd_NovaSpark);
    // Small ones fly off and fall. Each of them follows from the step it was born in
    for (var born = max(58, time - 40); born <= min(time, 226); born++) {
        for (var i = 0; i < 2; i++) {
            var seed = born * 2 + i;
            var chance = frac(sin(seed * 12.9898) * 43758.5453), other = frac(sin(seed * 78.233) * 12543.1234);
            var age = time - born, life = 16 + 24 * abs(other);
            if (age >= life) continue;
            var from;
            if (born < 166) from = NovaTitle_RingAt(NovaTitle_RingPart(born));
            else {
                var tip = NovaTitle_KeyPart(born) * 1.25;
                if (tip > 1) continue;
                from = {x: (i == 0 ? 1 : -1) * (122 + 324 * tip), y: 0};
            }
            var fly = chance * 2 * pi, speed = 0.5 + 1.6 * abs(other);
            var px = from.x + cos(fly) * speed * age, py = from.y + sin(fly) * speed * age + 0.035 * age * age;
            var fade = 1 - age / life;
            NovaLogo_Spark(x + px * scale, y + py * scale, (20 + 22 * abs(chance)) * scale, merge_color(#FF7020, #FFD080, fade), fade * 0.9);
        }
    }
    var light = NovaTitle_Smooth(NovaTitle_Spark, 54, time);
    var pulse = 1 + 0.10 * sin(time * 0.9) + 0.7 * NovaTitle_Flash(NovaTitle_Spark, 14, time);
    if (logo.ring < 1) {
        var head = NovaTitle_RingAt(logo.ring);
        NovaLogo_Spark(x + head.x * scale, y + head.y * scale, 250 * pulse * light * scale, #FFC060, light);
    } else {
        // The ring closes with a flash
        var flash = NovaTitle_Flash(166, 26, time);
        if (flash > 0) NovaLogo_Spark(x, y, (380 + 420 * (1 - flash)) * scale, #FFC060, flash * flash);
        var tip = min(1, logo.key * 1.25), fade = tip < 1 ? 1 : NovaTitle_Flash(200, 34, time);
        if (time > 168 && fade > 0) {
            for (var side = -1; side <= 1; side += 2) NovaLogo_Spark(x + side * (122 + 324 * tip) * scale, y, 190 * scale * (0.6 + 0.4 * fade), #FFC060, 0.8 * fade);
        }
    }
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
        NovaLoading_DrawLight(x, y, breath * (1 - NovaTitle_Smooth(NovaTitle_Spark + 5, NovaTitle_Spark + 11, Time)));
        NovaLoading_DrawWord(x, y, NovaTitle_Smooth(60, 120, Waits) * (1 - NovaTitle_Smooth(NovaTitle_Spark - 1, NovaTitle_Spark + 9, Time)));
        gpu_set_colorwriteenable(true, true, true, true);
        NovaUI_End();
    }
    if (Time >= NovaTitle_Spark) {
        var logo = NovaTitle_Logo(Time);
        NovaTitle_DrawLogo(logo);
        if (Time < 262) NovaTitle_DrawSparks(logo);
    }
    // Only the button beside "Begin" does something here, and the others would lie over it and over the logo
    NovaTouch_Only(NovaConfirmBinding());
    NovaTitle_DrawPrompt(Time, 1);
    // Who comes back from the menu sees it fade
    NovaMenu_DrawLast(seen.left, seen.top, seen.right - seen.left, seen.bottom - seen.top);
}

// What to press, breathing slowly, and in a corner the version: on a touch screen in the left one, because the button lies in the right one of a tablet.
// "Begin" stands beside the way, on ground of its own, so that nothing of the place gets in its way: not the hero nor what the puddles show of him, and
// not the bright earth when lightning strikes
function NovaTitle_DrawPrompt(time, alpha) {
    var seen = global.NovaScreen;
    alpha *= NovaTitle_Smooth(NovaTitle_Start, NovaTitle_Start + 40, time);
    if (alpha <= 0) return;
    NovaUI_BeginMenu();
    var prompt = {binding: NovaConfirmBinding(), label: "Begin"}, size = 1.25, width = NovaUI_HintWidth(prompt, "Begin", size);
    var breath = 0.84 + 0.16 * cos((time - NovaTitle_Start - 40) * 2 * pi / 170);
    var x = lerp(seen.left, seen.right, 0.66), y = seen.bottom - 21;
    NovaSoft_Draw(NovaSoft.Pool, x - width * 1.1, y - 26, width * 2.2, 52, #04090E, 0.62 * alpha);
    NovaUI_Hint(x - width / 2, y, prompt, size, alpha * breath);
    var touch = NovaTouch_There();
    NovaUI_Text(touch ? seen.left + 7 : seen.right - 7, seen.bottom - 13, global.NovaVersion, 0.62, NovaQuiet, touch ? 0 : 1, 0.55 * alpha);
    NovaUI_End();
}
