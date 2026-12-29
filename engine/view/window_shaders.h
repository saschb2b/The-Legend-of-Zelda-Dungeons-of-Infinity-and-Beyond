// The shaders of windows (windows.h): what gets through their bars and panes, where that falls in a room (sunlight.h), and the windows themselves.
//
// The light and the glass ask the same function, so the pattern on the floor is that of the window that one sees.
#pragma once

namespace beyond {

// Places are pixels from the middle of an opening: across it, and down it.
constexpr const char* kPanes = R"(
#ifndef ONE_WINDOW
// The projected height runs from the sill (+y) to the lintel (-y). The higher rays travel farther.
float through_gap(vec2 at, vec2 half_size, float fallen, float high) {
    // At the foot of a deeper shaft the dust spreads the light of the sill across the lower floor.
    float soft = 0.4 + 0.5 * max(-high, 0.0);
    float spread = 0.35 + 2.3 * smoothstep(4.0, 60.0, fallen);
    float sides = 1.0 - smoothstep(half_size.x - spread, half_size.x + spread, abs(at.x));
    return sides * smoothstep(-half_size.y, 0.4, at.y) * (1.0 - smoothstep(half_size.y - 2.0, half_size.y + soft, at.y));
}
#endif
uniform vec4 Pane;      // which kind it is (RoomWindow::Style), half its width and half its height, and how many of them the sun stands behind
#ifndef WALL_WINDOW
uniform vec4 Cut;       // of an opening with numbers of its own (openings.h): how round its upper corners are, how far beside its middle an upright bar is, Rounds::far,
                        // and how soft the bars of any that is tall are in the air
uniform vec4 Grid;      // how far these are from each other, half as thick as one is, and the same of the level ones, which begin at its foot
uniform vec4 Bend;      // how tall the round part at its top is, how much narrower it is at its foot, 1 / how far over that it is as wide as it gets, and how far it sways
uniform vec4 Others;    // so much of its light do some of its panes let through beside the rest of them, and how many of them do
uniform vec3 Watcher;   // Somebody stands behind one of the windows (watcher.h): how much one sees of him, how much lower he stands than usual, and which of them it is
float asked = 0.0;      // the one that a shader asks for which knows them all
#endif
#ifndef TALL_WINDOW
float box_in(vec2 at, vec2 wide, float corner) {
    vec2 over = abs(at) - wide;
    return max(max(over.x, over.y), (over.x + over.y + corner) * 0.7071);
}
float box_of(vec2 at, float corner) { return box_in(at, Pane.yz, corner); }
#endif
// It is `wide` to both sides up to where its arch begins. That is round, or with a second number it has a point.
float arch_of(vec2 at, vec2 wide, float begins, float foot) {
    float aside = abs(at.x);
    return max(at.y < begins ? length(vec2(aside + wide.y, at.y - begins)) - wide.x - wide.y : aside - wide.x, at.y - foot);
}
#ifndef WALL_WINDOW
// So far to both sides of its middle it goes at the most. One that nobody has built winds.
float furthest() { return Pane.y + (Pane.x > 10.5 ? Bend.w : 0.0); }
float cut_of(vec2 at) {
    float wide = Pane.y - Bend.y * clamp(1.0 - (Pane.z - at.y) * Bend.z, 0.0, 1.0), aside = abs(at.x - Bend.w * sin(0.095 * at.y + 0.6));
    vec2 corner = vec2(aside - wide + Cut.x, Bend.x - Pane.z - at.y);
    return min(corner.x, corner.y) > 0.0 ? length(corner) - Cut.x : max(aside - wide, abs(at.y) - Pane.z);
}
// Which of its panes are of that other glass: 1 or 0
float other_pane(vec2 at) {
    vec2 pane = vec2(floor((at.x - Cut.y) / Grid.x), floor((at.y - Pane.z) / Grid.z));
    return Others.a > fract(sin(dot(pane, vec2(12.9, 78.2)) + 1.0) * 437.5) ? 1.0 : 0.0;
}
#endif
// How far outside of the opening a place is. Below 0: inside
float outside_of(vec2 at) {
#ifndef WALL_WINDOW
    if (Pane.x > 10.5) return cut_of(at);
#ifdef TALL_WINDOW
    return arch_of(at, vec2(Pane.y, 0.0), Pane.y - Pane.z, Pane.z);
#else
    if (Pane.x > 9.5) return arch_of(at, vec2(Pane.y, 0.0), Pane.y - Pane.z, Pane.z);
#endif
#endif
#ifndef TALL_WINDOW
    if (Pane.x < 1.5) return box_of(at, 3.4);
    if (Pane.x < 2.5) return arch_of(at, vec2(Pane.y, 0.0), Pane.y - Pane.z, Pane.z);
    if (Pane.x < 3.5) return box_of(at, at.y > 0.0 ? 4.6 : 0.8);
    if (Pane.x < 4.5) return box_of(at, 5.0);
    if (Pane.x < 5.5) return arch_of(at, Pane.yy, Pane.y * 1.732 - Pane.z, Pane.z);
#ifdef WALL_WINDOW
    return arch_of(at, vec2(Pane.y, 0.0), Pane.y - Pane.z, Pane.z);
#else
    if (Pane.x < 6.5) return arch_of(at, vec2(Pane.y, 0.0), Pane.y - Pane.z, Pane.z);
    return length(at) - Pane.y;
#endif
#endif
}
#ifndef ONE_WINDOW
// Between leaves the sun falls in round spots, because it is round. In the middle of a hole they run together, further out there are single ones.
float between_leaves(vec2 at, float soft) {
    vec2 here = floor(at / 7.5);
    float all = 0.0;
    for (int i = 0; i < 9; i++) {
        float row = floor((float(i) + 0.5) / 3.0);
        vec2 cell = here + vec2(float(i) - row * 3.0 - 1.0, row - 1.0);
        vec4 dice = fract(sin(vec4(dot(cell, vec2(12.9, 78.2)), dot(cell, vec2(39.3, 11.1)), dot(cell, vec2(73.1, 52.2)), dot(cell, vec2(27.1, 61.7))) + 1.0) * 437.5);
        vec2 middle = (cell + 0.2 + 0.6 * dice.xy) * 7.5;
        float far = length(middle / Pane.yz), large = mix(6.4, 2.4, min(far, 1.0)) * (0.65 + 0.70 * dice.z);
        middle += sin(vec2(1.0, 0.83) * Stir + dice.zw * 6.28);
        all += step(far, 0.25 + 1.05 * dice.w) * (0.45 + 0.75 * fract(dice.x * 7.3)) * smoothstep(-soft, soft, large - length(at - middle));
    }
    return 1.0 - exp(-all);
}
// Inside the breach, leaves on the shadow map cut into one field of light (LeafShade). At its edge only little discs get through.
// Work in pixels on the ground. A round gap gives a round patch even when the sun comes in low.
uniform vec4 Rays;
uniform vec2 Clearing;  // how far one pixel down the gap falls on the ground, and half its length there
float in_wood(vec2 at) {
    vec2 ground = at * vec2(1.0, Clearing.x);
    float back = ground.y + Clearing.y;
    vec2 wind = sin(vec2(1.0, 0.83) * Stir + ground.yx * 0.09 + Rays.xy);
    float margin = min(Pane.y - abs(ground.x), min(back - 16.0, Clearing.y - ground.y));
    float edge = min(Pane.y - abs(ground.x) + 2.0 * wind.x, min(back - 17.0 + 2.0 * wind.y, Clearing.y - ground.y));
    if (Clearing.y > 48.0) {
        // Boughs from either side hang over the opening at different heights.
        float side = sign(ground.x);
        float bough = sin(ground.y * 0.17 + side * 2.2 + wind.x * 0.4) + 0.65 * sin(ground.y * 0.31 + side + wind.y * 0.7);
        float leaves = 5.0 + 4.3 * bough;
        // The lowest branch also breaks the edge nearest the wall.
        float near_edge = Clearing.y - ground.y - 3.0 - 3.0 * wind.y;
        margin = min(margin, min(near_edge, Pane.y - abs(ground.x) - leaves));
        edge = min(edge, min(near_edge, Pane.y - abs(ground.x) - leaves));
    }
    float open = smoothstep(0.0, 8.0, edge);
    if (open >= 1.0) return 1.0;
    vec2 field = ground + Rays.zw - 1.2 * wind;
    vec2 first = floor(field / 8.0 - 0.5);
    float all = 0.0;
    for (int i = 0; i < 4; i++) {
        vec2 cell = first + vec2(mod(float(i), 2.0), floor(float(i) * 0.5));
        vec3 dice = fract((cell.xyx + 7.3) * vec3(0.1031, 0.1137, 0.1379));
        dice += dot(dice, dice.yzx + 33.33);
        dice = fract((dice.xxy + dice.yzz) * dice.zyx);
        vec2 middle = (cell + 0.18 + 0.64 * dice.xy) * 8.0;
        float radius = 1.5 + 2.5 * dice.z, soft = 0.7 + 0.72 * dice.x;
        all += smoothstep(-soft, soft, radius - length(field - middle));
    }
    float reaches = smoothstep(-1.5, 1.5, min(Pane.y - abs(ground.x), Clearing.y - ground.y));
    return mix(open, 1.0, min(all, 1.0) * smoothstep(-9.0, 3.0, margin)) * reaches;
}
#endif
// How much gets past an edge and past a bar, `wide` to both sides, if everything is drawn out by `soft` to both sides
float past_edge(float outside, float soft) { return clamp(0.5 - outside / (2.0 * soft), 0.0, 1.0); }
float past_bar(float away, float wide, float soft) { return 1.0 - clamp(wide + soft - abs(away), 0.0, 2.0 * min(wide, soft)) / (2.0 * soft); }
float past_bars(float at, float apart, float wide, float soft) { return past_bar((fract(at / apart + 0.5) - 0.5) * apart, wide, soft); }
#ifndef ONE_WINDOW
// Against the moving light from the lake the five leads would disappear in the penumbra.
float past_lead(vec2 at, float soft) {
    float along = min(abs(at.x), abs(abs(at.x) - Grid.x)), across = abs(abs(at.y) - Grid.z * 0.5);
    // The tips of the weed lean into the lower panes. Their shadows sway with the water.
    float high = Pane.z - at.y, sway = high * 0.11 * sin(Stir * 0.76 + at.x * 0.05);
    float reed = abs(sin(0.52 * (at.x - sway) + 0.8 * sin(0.22 * at.x)));
    float tip = 21.0 + 13.0 * sin(at.x * 0.36);
    float shade = (1.0 - smoothstep(tip - 8.0, tip, high)) * (1.0 - smoothstep(0.0, 0.86, reed + high * 0.013));
    return (0.72 - 0.40 * shade) * (1.0 - smoothstep(-3.8, 1.0, cut_of(at))) * past_bar(along, Grid.y * 4.2, soft) * past_bar(across, Grid.w * 5.2, soft);
}
#endif
#ifndef WALL_WINDOW
// Who stands there: shoulders that go on behind the wall on both sides, a neck, a head, and two horns that bend apart and together again. How far a place is outside of him
float beside_watcher(vec2 at) {
    vec2 from = vec2(abs(at.x), Pane.z - at.y + Watcher.y);
    float body = from.y - 14.9 + 0.05 * from.x * from.x - 4.0 * (1.0 - smoothstep(1.1, 2.6, from.x)), head = length((from - vec2(0.0, 20.5)) * vec2(1.0, 0.82)) - 3.0;
    float up = clamp((from.y - 22.0) / 13.0, 0.0, 1.0), middle = 1.6 + 2.8 * sin(1.5708 * min(1.7 * up, 1.0)) - smoothstep(0.55, 1.0, up);
    return min(min(body, head), max(abs(from.x - middle) - 1.45 * (1.0 - up * up) - 0.25, max(22.0 - from.y, from.y - 35.0)));
}
float watched() { return Watcher.x * step(abs(asked - Watcher.z), 0.5); }
// A lantern goes by only behind the bars of the prison (Rounds, Opening::carried).
// It needs this one shape, without another copy of the cuts of every other pane.
float past_prison_bars(vec2 at, float soft) {
    // Its bars are a little wider on a floor as well.
    float wide = 1.0 + 0.6 * clamp(2.5 * soft - 0.4, 0.0, 1.0), his = watched();
    float much = past_edge(cut_of(at), soft) * past_bars(at.x - Cut.y, Grid.x, Grid.y * wide, soft) * past_bars(at.y - Pane.z, Grid.z, Grid.w * wide, soft);
    // He is behind them, and leaves enough of the light for them to be seen before him.
    return his > 0.0 ? much * (1.0 - 0.80 * his * past_edge(beside_watcher(at), soft)) : much;
}
#endif
#ifndef TALL_WINDOW
float passes_plain(vec2 at, float soft) {
#ifndef WALL_WINDOW
    if (Pane.x > 10.5) {
        if (abs(Pane.x - 15.0) < 0.5) return in_wood(at);
        if (Pane.x > 15.5 && Pane.x < 16.5) return past_lead(at, soft);
        return past_prison_bars(at, soft);
    }
    if (Pane.x > 7.5 && Pane.x <= 9.5) return between_leaves(at, max(soft, 2.2));
#endif
    if (Pane.x > 1.5 && Pane.x < 2.5) {
        // Two lights below a round one
        float lights = min(arch_of(vec2(abs(at.x) - 3.5, at.y), vec2(2.8, 0.0), -2.2, Pane.z - 0.9), length(at + vec2(0.0, 7.6)) - 2.9);
        return past_edge(lights, soft) * past_bars(at.y - 1.4, 4.6, 0.28, soft);
    }
    float out_d = outside_of(at);
#ifndef WALL_WINDOW
    if (Pane.x > 9.5) {
        // Three lights side by side below one round head, with small panes. On a floor its bars are a little wider, or nobody would see them there.
        float wide = 1.0 + 0.6 * clamp(2.5 * soft - 0.4, 0.0, 1.0);
        return past_edge(out_d + 0.5, soft) * past_bar(abs(at.x) - 4.0, 0.7 * wide, soft) * past_bars(at.y - Pane.z, 9.5, 0.38 * wide, soft);
    }
#endif
    float much = past_edge(out_d, soft);
    if (Pane.x < 1.5) {
        // Small panes in lead, and a cross of wood. In the light on a floor both are a little wider, or nobody would see them there.
        float wide = 1.0 + 0.6 * min(soft * 2.0, 1.0);
        much *= past_bars(at.x + at.y * 0.771, 5.4, 0.37 * wide, soft * 1.26) * past_bars(at.x - at.y * 0.771, 5.4, 0.37 * wide, soft * 1.26);
        return much * past_bar(at.x, 0.78 * wide, soft) * past_bar(at.y, 0.62 * wide, soft);
    }
    if (Pane.x < 3.5) return much * past_bar(abs(at.x) - 4.0, 1.0, soft) * past_bar(abs(at.y - 1.4) - 2.8, 0.7, soft);
    if (Pane.x < 5.5) return much * past_bar(at.x, 0.36, soft) * past_bars(at.y - 1.0, 5.2, 0.32, soft);
#ifdef WALL_WINDOW
    return much * past_bar(at.y - 1.0, 0.5, soft);
#else
    if (Pane.x < 6.5) return much * past_bar(at.y - 1.0, 0.5, soft);
    return much * past_bars(at.x, 5.6, 0.95, soft) * past_bars(at.y - 5.6, 11.2, 0.80, soft);
#endif
}
#endif
float passes(vec2 at, float soft) {
#ifdef TALL_WINDOW
    if (Pane.x > 10.5) return past_prison_bars(at, soft);
    float wide = 1.0 + 0.6 * clamp(2.5 * soft - 0.4, 0.0, 1.0);
    return past_edge(outside_of(at) + 0.5, soft) * past_bar(abs(at.x) - 4.0, 0.7 * wide, soft) * past_bars(at.y - Pane.z, 9.5, 0.38 * wide, soft);
#else
    if (Pane.x > 3.5 && Pane.x < 4.5) return past_jewel(at, Pane.yz, jewel_in(at, Pane.yz).y, soft);
    return passes_plain(at, soft);
#endif
}
vec3 stained(vec2 at) {
#ifdef TALL_WINDOW
    return mix(vec3(1.0), Others.rgb, other_pane(at));
#else
#ifdef WALL_WINDOW
    return Pane.x < 3.5 || Pane.x > 4.5 ? vec3(1.0) : blossom(at, jewel_in(at, Pane.yz).x);
#else
    if (Pane.x > 10.5) return mix(vec3(1.0), Others.rgb, other_pane(at));
    return Pane.x < 3.5 || Pane.x > 4.5 ? vec3(1.0) : blossom(at, jewel_in(at, Pane.yz).x);
#endif
#endif
}
#ifndef ONE_WINDOW
// The same where the light is so soft that one small pane runs into the next
vec3 stained(vec2 at, float soft) { return Pane.x > 10.5 ? mix(vec3(1.0), Others.rgb, mix(other_pane(at), Others.a, smoothstep(3.4, 4.4, soft))) : stained(at); }
// Combines stained() and passes() so jewel_in() is evaluated once per stained-glass window instead of twice.
vec3 pane_lit(vec2 at, float soft, float stain_soft, bool fade_blue) {
    if (Pane.x > 3.5 && Pane.x < 4.5) {
        vec2 stn = jewel_in(at, Pane.yz);
        vec3 st = blossom(at, stn.x);
        if (fade_blue) st *= 1.0 - 0.6 * smoothstep(1.02, 1.12, st.b);
        return st * past_jewel(at, Pane.yz, stn.y, soft);
    }
    vec3 st = Pane.x > 10.5 ? mix(vec3(1.0), Others.rgb, stain_soft >= 0.0 ? mix(other_pane(at), Others.a, smoothstep(3.4, 4.4, stain_soft)) : other_pane(at)) : vec3(1.0);
    if (fade_blue) st *= 1.0 - 0.6 * smoothstep(1.02, 1.12, st.b);
    return st * passes_plain(at, soft);
}
#endif
)";

// The blue stone of the temple reflects very little of the warmer colours. The light on the floor needs more of them than the beam in the air.
constexpr const char* kOnBlueStone = R"(
vec3 on_blue(float hue) {
    vec3 warm = mix(vec3(9.8, 2.45, 0.04), vec3(14.5, 0.16, 0.06), smoothstep(0.10, 0.35, hue));
    vec3 cold = mix(vec3(0.05, 1.52, 0.20), vec3(1.35, 0.13, 1.18), smoothstep(0.65, 0.90, hue));
    return mix(warm, cold, smoothstep(0.35, 0.65, hue));
}
)";

// What is solid in the way of that light (window_walls.h): it stops the pattern, and what is a part of it keeps its light.
constexpr const char* kPastWalls = R"(
uniform vec4 Solids[5]; // of four such things: where they begin and end from left to right, the same from above, and how high they are. Below -900 none of them is there
float past_walls(vec3 at, vec2 falls) {
    if (Solids[4].x < -900.0) return 1.0;
    vec2 back = 1.0 / (falls + 0.0003);
    vec4 a = (at.x - Solids[0]) * back.x, b = (at.x - Solids[1]) * back.x, c = (at.y - Solids[2]) * back.y, d = (at.y - Solids[3]) * back.y;
    vec4 enters = max(min(a, b), min(c, d)), leaves = min(max(a, b), max(c, d));
    vec4 past = 1.0 - clamp(min(leaves - enters, Solids[4] - at.z - enters) / (2.0 + 0.12 * max(enters, 0.0)), 0.0, 1.0) * clamp(2.0 * enters + 0.6, 0.0, 1.0);
    return past.x * past.y * past.z * past.w;
}
)";

// What the light of a window does at a place that is so far outside of its picture on a floor, whatever its bars keep of it. First how much of it counts there: all of it inside, and a
// little beside that, because something so bright throws light on all that is around it. The shadow of any other light ends there. Then how much of the soft light it gives there: where the
// flames give as much, half of that is theirs (SunOnFloor::by_fires).
constexpr const char* kInPicture = R"(
uniform float ThrownAround;  // how much such a picture throws back (thrown_around)
vec2 in_picture(vec2 outside) {
    if (ThrownAround <= 0.0) return vec2(0.0);
    float away = max(outside.x, outside.y), near = max(1.0 - max(away, 0.0) / 32.0, 0.0);
    return vec2(max(clamp(0.5 - away / 5.0, 0.0, 1.0), 0.12 * ThrownAround * near * near), 0.15 * ThrownAround * ThrownAround * (1.0 - smoothstep(24.0, 88.0, away)));
}
)";
// The lighter qualities have the light of windows on a canvas, which only knows where its panes are. So where they lie on this floor (SunPicture) is said here: the middle of each and
// half its size, the ways across and down it, and how bright it is there.
constexpr const char* kPictures = R"(
uniform vec4 PictureAt[6], PictureTurn[6];
uniform float PictureLight[6];
vec2 by_pictures(vec2 at) {
    if (ThrownAround <= 0.0) return vec2(0.0);
    vec2 most = vec2(0.0);
    for (int i = 0; i < 6; i++) {
        if (PictureLight[i] <= 0.0) break;
        vec2 from = at - PictureAt[i].xy;
        most = max(most, vec2(PictureLight[i], 1.0) * in_picture(abs(vec2(dot(from, PictureTurn[i].xy), dot(from, PictureTurn[i].zw))) - PictureAt[i].zw));
    }
    return most;
}
)";
// Its light in the room: from a place the line back to the sun goes through a window or it does not.
// It needs kWetGlass (wet_glass.h) as well: how it gets softer and weaker on its way, and the water on the panes.
constexpr const char* kSunlight = R"(
uniform vec4 PaneAt[6];     // of every window: where the light of its middle meets the level of the upper floor, how high it is, and what a pixel down it adds to that
uniform vec4 PaneTurn[6];   // from a way over that level to one across it, and to one down it
uniform vec4 SunFall;       // so far the light falls to the right and down for every pixel of height, and so much larger the picture of a window gets with every pixel
                            // that it falls (Sunlight::near). How much of all other light a thing keeps in its shadow
uniform vec3 Sun;           // how bright it is where it falls on something level
uniform vec4 Passing;       // a lantern that goes by behind the openings of a wall in the north (rounds.h): its place, and 1 / how far it is behind them, or 0
uniform vec4 PassingRow;    // where along that wall the four openings are that are nearest to it
uniform vec4 PassingLight;  // how bright its light is on the floor where that begins, and how far it is above their middle
uniform vec4 BelowAt[6];    // PaneAt, PaneTurn, SunFall and Sun of those windows of the Water Temple that are below the openings of its storey. They are of coloured glass
uniform vec4 BelowTurn[6];
uniform vec4 BelowFall;     // Here there is how many of them there are, and how much softer their light gets for every pixel that it falls
uniform vec3 BelowSun;
uniform vec2 Daylight[6];   // how much passes the fish at each opening, and at each window below
uniform vec4 Arches[16];    // a row: wall, first axis, pitch (negative at the sides), count (negative in the east)
uniform vec4 AcrossLake;    // number of rows, middle of the shadow, its strength and side
uniform vec2 BelowPane;     // half of their size
uniform float Settled;      // 1 in a house and below the lake (RoomModel::is_settled): there this light is weak in the shade of the main one, and nothing else takes any of it
vec2 by_windows = vec2(0.0);  // how bright their light is at the place that was asked for last, without their pattern, and how much of the soft light it gives (kInPicture)
// On what stands upright a pattern would be nothing but splinters.
float sharp_on(vec3 normal) { return mix(3.4, 0.25, smoothstep(0.30, 0.75, normal.z)); }
// The openings are all alike, so it is enough to know through which place of the wall the line to the lantern goes, and how far that is from the next one.
vec3 thrown_at(vec3 at, float least) {
    vec3 way = at - Passing.xyz;
    float grown = way.y * Passing.w;
    if (grown < 1.2) return vec3(0.0);
    vec4 away = abs(Passing.x + way.x / grown - PassingRow);
    vec2 place = vec2(min(min(away.x, away.y), min(away.z, away.w)), -way.z / grown - PassingLight.w);
    float near = min(Cut.z * inversesqrt(dot(way, way)), 1.0);
    return PassingLight.rgb * (past_prison_bars(place, (least + 0.9 * (grown - 1.0)) / grown) * near * near * near);
}
vec3 below_at(vec3 at, float least) {
    vec3 all = vec3(0.0);
    vec2 near = vec2(0.0);
    vec2 on = at.xy + BelowFall.xy * at.z;
    for (int i = 0; i < 6; i++) {
        if (float(i) >= BelowFall.z) break;
        vec2 way = on - BelowAt[i].xy - vec2(Daylight[i].y < 0.0 ? 2.0 * BelowFall.x * at.z : 0.0, 0.0), place = vec2(dot(way, BelowTurn[i].xy), dot(way, BelowTurn[i].zw));
        float fallen = BelowAt[i].z + place.y * BelowAt[i].w - at.z, soft = least + BelowFall.w * fallen;
        vec2 over = abs(place) - BelowPane;
        if (fallen <= 0.5) continue;
        near = max(near, in_picture(over));
        if (max(over.x, over.y) < soft) {
            vec2 stone = jewel_in(place, BelowPane);
            all += abs(Daylight[i].y) * on_blue(stone.x) * water_light(place) * past_jewel(place, BelowPane, stone.y, soft);
        }
    }
    if (near.x + near.y + all.r + all.g + all.b <= 0.0) return all;
    float past = past_walls(at, BelowFall.xy);
    by_windows = max(by_windows, near * vec2(past * dot(BelowSun, vec3(0.30, 0.59, 0.11)), 1.0));
    return all * BelowSun * past;
}
// All bays of a row have the same pitch. Fold the ray into the bay through which it came.
float lake_rows(vec3 at, float least) {
    float all = 0.0;
    for (int i = 0; i < 16; i++) {
        if (float(i) >= AcrossLake.x) break;
        vec4 row = Arches[i];
        bool north = row.z > 0.0;
        float fallen = ((north ? at.y : at.x) - row.x) * sign(row.w) / SunFall.y;
        float below = PaneAt[0].z - fallen - at.z;
        if (fallen <= 0.0 || abs(below) > 36.0) continue;
        float pitch = abs(row.z), along = (north ? at.x : at.y) - SunFall.x * fallen;
        float bay = (along - row.y) / pitch, index = clamp(floor(bay + 0.5), 0.0, abs(row.w) - 1.0);
        float aside = (bay - index) * (2.0 * Pane.y + 2.0);
        if (abs(aside) > Pane.y + 1.0) continue;
        float axis = row.y + index * pitch, day = 0.675 + 0.325 * sin(abs(axis) * 0.072 + 0.35);
        float side = north ? 0.0 : row.w > 0.0 ? 2.0 : 3.0;
        if (side == AcrossLake.w) day *= 1.0 - AcrossLake.z * (1.0 - smoothstep(61.0, 85.0, abs(axis - AcrossLake.y)));
        float soft = least + Falling.z * fallen;
        // Lake arches carry only underwater caustics (Falling.y <= 0), never rain threads on glass.
        float wet = least < 2.0 && Falling.y < 0.0 ? mix(1.0, net_on(vec2(along, below), soft), -Falling.y) : 1.0;
        // The sill cuts off the foot of the shaft. Diffuse light from the sides is weaker than that from the north.
        float strength = smoothstep(7.0, 27.0, fallen) * (north ? 0.85 : 0.47);
        vec2 falls = north ? SunFall.xy : vec2(sign(row.w) * SunFall.y, SunFall.x);
        all += past_walls(at, falls) * strength * day * past_lead(vec2(aside, below), soft) * wet * (1.0 - Falling.w * fallen);
    }
    return all;
}
// The further it falls the softer it gets. It is never sharper than `least`.
// Only light through a gap falls on the blades of spikes (kReliefFull). With this known at translation the driver can leave out
// the whole lake and all the other kinds of windows in that second copy.
vec3 sun_at(vec3 at, float least, bool gap) {
    vec3 res = vec3(0.0);
    if (!gap && Pane.x > 15.5 && Pane.x < 16.5) {
        by_windows = vec2(0.0);
        res = Pane.w > 0.5 ? Sun * lake_rows(at, least) : vec3(0.0);
    } else {
        vec3 all = vec3(0.0);
        vec2 near = vec2(0.0);
        vec2 on = at.xy + SunFall.xy * at.z, falls = SunFall.xy;
        for (int i = 0; i < 6; i++) {
            if (float(i) >= Pane.w) break;
            vec2 way = on - PaneAt[i].xy, place = vec2(dot(way, PaneTurn[i].xy), dot(way, PaneTurn[i].zw));
            float fallen = PaneAt[i].z + place.y * PaneAt[i].w - at.z, grown = 1.0 + SunFall.z * max(fallen, 0.0), soft = (least + Falling.z * fallen) / grown;
            place /= grown;
            vec2 over = abs(place) - vec2(furthest(), Pane.z) * (Pane.x > 7.5 && Pane.x < 9.5 ? 1.35 : 1.0), middle = PaneAt[i].xy - SunFall.xy * PaneAt[i].z;
            asked = float(i);
            if (fallen < 0.5) continue;
            near = max(near, in_picture(over * grown) * vec2(1.0 - Falling.w * fallen, 1.0));
            if (gap || Pane.x == 14.0) {
                all += vec3(through_gap(place, Pane.yz, fallen, at.z));
                continue;
            }
            if (max(over.x, over.y) > soft) continue;
            all += (Pane.x > 3.5 && Pane.x < 4.5 ? Daylight[i].x : 1.0) * pane_lit(place, soft, least, false) * (1.0 - Falling.w * fallen) * (Falling.w > 0.0 ? clamp(0.12 * fallen - 1.0, 0.0, 1.0) : 1.0) * (least < 2.0 ? through_water(vec2(place.x + middle.x + middle.y, place.y), soft) : 1.0);
            falls = (SunFall.xy + SunFall.z * (at.xy - middle)) / (1.0 + SunFall.z * (PaneAt[i].z - at.z));
        }
        by_windows = vec2(0.0);
        if (near.x + all.r + all.b > 0.0) {
            float past = past_walls(at, falls);
            all *= past;
            by_windows.x = near.x * past * dot(Sun, vec3(0.30, 0.59, 0.11));
        }
        by_windows.y = near.y;
        res = all * Sun + thrown_at(at, least);
    }
    return BelowFall.z > 0.0 ? res + below_at(at, least) : res;
}
vec3 sun_at(vec3 at, float least) { return sun_at(at, least, false); }
)";

// That light on something of this colour (WindowLight::on_warm).
constexpr const char* kOnWarm = R"(
// The shade below a lip of stone takes the wine red of the columns, keeping the light of that stone.
vec3 in_wine(vec3 stone, float shade) {
    vec3 wine = vec3(74.0, 36.0, 56.0);
    vec3 weight = vec3(0.24, 0.56, 0.20);
    return mix(stone, wine * (dot(stone, weight) / dot(wine, weight)), 0.60 * shade);
}
uniform vec3 OnWarm;
vec3 on_warm(vec3 sun, vec3 colour) { return sun + sun * OnWarm * smoothstep(0.22, 0.50, 1.0 - colour.b / max(colour.r, 0.01)); }
)";

// The same without its pattern, for corners.
constexpr const char* kSunlightAtCorners = R"(
uniform vec4 Pane, PaneAt[6], PaneTurn[6], SunFall;
uniform vec3 Sun, SunWay;
vec3 sun_on(vec3 at) {
    float all = 0.0;
    vec2 on = at.xy + SunFall.xy * at.z;
    for (int i = 0; i < 6; i++) {
        if (float(i) >= Pane.w) break;
        vec2 way = on - PaneAt[i].xy, place = vec2(dot(way, PaneTurn[i].xy), dot(way, PaneTurn[i].zw));
        place = abs(place) / (1.0 + SunFall.z * max(PaneAt[i].z + place.y * PaneAt[i].w - at.z, 0.0));
        vec2 inside = clamp((Pane.yz - place) * 0.25 + 0.5, 0.0, 1.0);
        all += 0.8 * (Pane.x > 6.5 && Pane.x < 9.5 ? clamp((1.0 - length(place / Pane.yz)) * 4.0 + 0.5, 0.0, 1.0) : inside.x * inside.y);
    }
    return all > 0.0 ? Sun * (all * past_walls(at, SunFall.xy)) : vec3(0.0);
}
)";

// That canvas of the lighter qualities, which comes next, knows only the floor. So a corner of a wall that stands behind such a light on its way
// is told from one that is no lower than its window: 1 or 0
constexpr const char* kBehindWindows = R"(
uniform vec4 Pane, PaneAt[6], PaneTurn[6], SunFall;
float behind_windows(vec3 at) {
    if (Pane.w > 0.5 && Pane.x > 15.5 && Pane.x < 16.5) return 1.0 - smoothstep(PaneAt[0].z - Pane.z, PaneAt[0].z, at.z);
    float much = 1.0;
    vec2 on = at.xy + SunFall.xy * at.z;
    for (int i = 0; i < 6; i++) {
        if (float(i) >= Pane.w) break;
        vec2 way = on - PaneAt[i].xy, place = vec2(dot(way, PaneTurn[i].xy), dot(way, PaneTurn[i].zw));
        float fallen = PaneAt[i].z + place.y * PaneAt[i].w - at.z;
        vec2 over = abs(place) - Pane.yz * (1.0 + SunFall.z * max(fallen, 0.0));
        if (max(over.x, over.y) < 12.0) much = min(much, clamp(fallen * 0.5, 0.0, 1.0));
    }
    return much;
}
)";

// The lighter qualities have it on the canvas of the shadows, in green, and in blue how much of its red a pane has kept. For an opening that is the light of whoever
// goes by behind it, what falls through its other panes, or the red of the windows below it (Look::put_sunlight). Water gathers more light than dry glass lets through,
// so behind that the canvas has two thirds of it.
constexpr const char* kSunlightOnCanvas = R"(
uniform vec4 Pane, SunFall, PassingLight;
uniform vec3 Sun;
uniform float Settled;  // as in kSunlight
bool below_lake(vec4 dark) { return Pane.x > 15.5 && Pane.x < 16.5 && dark.b > 0.002; }
vec3 sun_of(vec4 dark) {
    // Where a coloured pane lies below a lake arch, green and blue share strength and their ratio keeps the colour.
    if (below_lake(dark)) {
        float hue = dark.b / (dark.g + dark.b);
        return on_blue(hue) * (dark.g + dark.b) * (1.45 - 1.33 * dark.a);
    }
    float arrives = 1.0 - 0.92 * Settled * dark.a;
    if (Pane.x > 10.5) return (Sun * dark.g + PassingLight.rgb * dark.b) * (1.5 * arrives);
    vec3 much = Sun * (dark.g * (Pane.x > 9.5 ? 1.5 : 1.0) * arrives);
    return Pane.x > 3.5 && Pane.x < 4.5 ? much * mix(vec3(1.35, 0.62, 0.35), vec3(0.42, 0.85, 1.20), dark.b) : much;
}
)";
// What stands in that light has it as it was before all that is in its way took a piece out of it. That lies below the floors, half as large, and in red is how high it ends on
// the first thing that it meets. `on` is where it would get to the floor behind this place, which is so high.
constexpr const char* kSunPast = R"(
vec3 sun_past(vec2 on, float high) {
    if (Settled > 0.5) return sun_of(texture2D(Shadow, on));
    vec4 falls = texture2D(Shadow, vec2(0.0, 0.6666667) + on * 0.5);
    return sun_of(vec4(0.0, falls.gb, 0.0)) * clamp(0.5 * (high - falls.r * 128.0) + 2.0, 0.0, 1.0);
}
)";
constexpr const char* kSunlightVertex = R"(
attribute vec2 in_Position;
attribute vec4 in_Colour;
attribute vec2 in_TextureCoord;
uniform mat4 gm_Matrices[5];
uniform vec4 OnStill;
uniform float OfPanes;
varying vec2 place;
varying vec4 tint;
varying vec3 still;     // where on the picture of what stands still (kStill), and whether that knows anything of this light
void main() {
    gl_Position = gm_Matrices[4] * vec4(in_Position, 0.0, 1.0);
    place = in_TextureCoord;
    tint = in_Colour;
    still = vec3(OnStill.xy + in_Position * OnStill.zw + vec2(0.0, OfPanes), step(0.1, OfPanes));
}
)";
constexpr const char* kOnGround = R"(
varying vec2 place;
varying vec4 tint;      // how far it has fallen, in parts of 256 pixels, and in alpha how soft it is, in parts of 64. Green holds the relative strength of another light and blue the daylight that gets past the fish.
uniform float Beside;   // where the middle of this window is along its wall
uniform vec4 SunFall;
uniform vec3 GroundAt;  // where the light of its middle meets this floor, and how high that lies
uniform vec4 GroundTurn;  // what every pixel across the window and down it adds to that
float past_all(vec2 at) {
    return past_walls(vec3(GroundAt.xy + GroundTurn.xy * place.x + GroundTurn.zw * place.y, GroundAt.z), (SunFall.xy + SunFall.z * GroundTurn.xy * at.x) / (1.0 + SunFall.z * at.y));
}
)";

// The colours share the canvas with the light from the arches. This pass only needs the pattern of the glass.
constexpr const char* kJewelFragment = R"(
void main() {
    float soft = tint.a * 64.0;
    vec2 stone = jewel_in(place, Pane.yz);
    float much = past_jewel(place, Pane.yz, stone.y, soft) * water_light(place) * past_all(place);
    gl_FragColor = vec4(0.0, 1.0 - stone.x, stone.x, 0.0) * (much * tint.g * tint.b / 1.5);
    // Keep the green of an arch from turning the hue of overlapping glass to gold.
    // An extra texel guards the rim where the canvas is filtered.
    gl_FragColor.a = 1.0 - smoothstep(1.7, 3.1, stone.y);
}
)";
// What stands still takes its piece out of that light (window_shade.h).
constexpr const char* kPastThings = R"(
varying vec3 still;     // where on the picture of that this place is, and whether it knows anything of this light
uniform sampler2D Still;
float comes_in() { return still.z > 0.5 ? clamp(texture2D(Still, still.xy).r * 2.0 - 1.0, 0.0, 1.0) : 1.0; }
)";
constexpr const char* kSunlightFragment = R"(
void main() {
    if (Pane.x > 10.5) {
        // Its picture grows on the way. If somebody carries that light it goes into blue.
        float fallen = tint.r * 256.0, grown = 1.0 + SunFall.z * fallen, soft = tint.a * 64.0 / grown;
        vec2 at = place / grown;
        float much = tint.b * (Pane.x == 14.0 ? through_gap(at, Pane.yz, fallen, GroundAt.z) : passes(at, soft)) * past_all(at) / 1.5;
        if (tint.g == 0.0) much *= comes_in() * (1.0 - Falling.w * fallen) * through_water(vec2(at.x + Beside, at.y), soft);
        gl_FragColor = tint.g > 0.0 ? vec4(0.0, 0.0, much * tint.g, 0.0) : vec4(0.0, much, much * other_pane(at), 0.0);
        return;
    }
    float soft = tint.a * 64.0;
    float much = tint.b * passes(place, soft) * past_all(place) * comes_in() * (1.0 - Falling.w * tint.r * 256.0) * through_water(vec2(place.x + Beside, place.y), soft);
    vec3 colour = stained(place);
    float cold = colour.b / (colour.r + colour.b);
    gl_FragColor = tint.g > 0.0 ? vec4(0.0, cold * tint.g, 1.0 - cold, 0.0) * (much / 1.5) : vec4(0.0, Pane.x > 9.5 ? much / 1.5 : much, cold, 0.0);
}
)";

// A sheet of light below a window (sunbeams.h), which gets softer and weaker on its way down.
constexpr const char* kSunbeamFragment = R"(
varying vec2 place;     // across the window, and from its glass on from 0 to 1, with the number of the sheet before the point
varying vec4 tint;      // and in alpha how strong it is
uniform vec2 Sheets;    // where the first of them begins down the window, and how far the next one is from there
void main() {
    float along = fract(place.y);
    vec2 at = vec2(place.x, Sheets.x + Sheets.y * floor(place.y));
    float much = passes(at, 0.8 + 2.2 * along) * (0.28 + 0.72 * (1.0 - along) * (1.0 - along)) * smoothstep(0.0, 0.05, along) * (1.0 - smoothstep(0.90, 0.99, along));
    // The thin strips of light through the small stones spread into one another in the air.
    if (Pane.x > 3.5 && Pane.x < 4.5) much *= 2.8;
    gl_FragColor = vec4(tint.rgb * stained(at) * (tint.a * much), 1.0);
}
)";

// --- The window ------------------------------------------------------------------------------------------------------

// A plane lies on the wall, and for each of its pixels this follows the eye's ray into the recess.
constexpr const char* kWindowVertex = R"(
attribute vec3 in_Position;
uniform mat4 gm_Matrices[5];
uniform vec3 Middle, Along, Down, Out;  // of the opening, and the ways of one pixel from there
uniform vec2 Reach;     // half the size of the plane
varying vec2 on;        // the place in the window
varying vec3 way;       // the ray to there: across, down and into the wall
varying vec3 world;
varying vec3 found;     // how much of the wall the game shows there: a dark room hides our windows as well
#ifndef FULL
varying vec3 light;
#endif
void main() {
    on = in_Position.xy * Reach;
    world = Middle + Along * on.x + Down * on.y;
    found = shown_there(world.xy + Out.xy * 6.0, Out);
    gl_Position = gm_Matrices[4] * vec4(world, 1.0);
    vec3 ray = world - EyeAt;
    way = vec3(dot(ray, Along), dot(ray, Down), -dot(ray, Out));
#ifndef FULL
    light = limited(dull_light(world + Out * 3.0, Out, 0.8, 0.5 * moonlight(world.xy + Out.xy * 12.0), 0.35));
#endif
}
)";
constexpr const char* kWindowFragment = R"(
varying vec2 on;
varying vec3 way;
varying vec3 world;
varying vec3 found;
uniform vec3 Along, Down, Out;
uniform vec4 Body;      // how wide the frame is, how deep the glass lies, half a pixel of the target, and a number of its own
uniform vec3 Frame;     // what it is made of
uniform vec4 Iron;      // and its bars, if one sees them before the dark: alpha is 1
uniform vec3 Low, High; // the sky behind it, at its foot and at its top
uniform float Snow;     // the time while snow falls there, or below 0
uniform float Dark;     // how far the game keeps this room dark
uniform float ThroughGlass;
#ifdef FULL
#define STEPS 6
#else
varying vec3 light;
#define STEPS 3
#endif
vec3 lit_there(vec3 colour, vec2 slope, float open) {
#ifdef FULL
    vec3 normal = normalize(Out + Along * slope.x + Down * slope.y);
    light_up(world + Out * 2.0, normal, open, 0.5 * moonlight(world.xy + Out.xy * 12.0), vec2(0.0), 0.35, 0.35);
    return finished(warmed(toned(colour, vec3(0.8, 1.0, 1.0)), vec4(0.8, 1.0, 1.0, 0.0), dull), normal, 0.25, 0.0);
#else
    return shoulder(warmed(toned(colour, vec3(0.8, 1.0, 1.0)), vec4(0.8, 1.0, 1.0, 0.0), light) * light * (open * (1.0 - 0.35 * dot(slope, vec2(0.45, 0.80)))));
#endif
}
float random(vec2 cell) { return fract(sin(dot(cell, vec2(12.9898, 78.233)) + Body.w) * 437.5453); }
// Every small pane has its own angle and thickness, so the sky is another one in each.
vec3 sky_in(vec2 at) {
    float up = clamp(0.5 - 0.5 * at.y / Pane.z, 0.0, 1.0);
    vec2 cell = Pane.x < 1.5 ? floor(vec2(at.x + at.y * 0.771, at.x - at.y * 0.771) / 5.4 + 0.0) : floor(vec2(at.x / 7.0, (at.y - 1.0) / 5.2) + 0.5);
    float own = random(cell);
    vec3 sky = mix(Low, High, clamp(up + 0.35 * (own - 0.5), 0.0, 1.0));
    vec3 seen = sky * stained(at) * (0.86 + 0.28 * fract(own * 7.3) + 0.10 * sin(at.x * 0.9 + at.y * 1.7 + own * 9.0));
    if (Pane.x > 1.5) return seen;
    // Glass that somebody has blown: thicker and darker at the lead around it, some of it a little green, and none of it quite level.
    vec2 from = fract(vec2(at.x + at.y * 0.771, at.x - at.y * 0.771) / 5.4) - 0.5, bent = from + 0.30 * (vec2(fract(own * 17.3), fract(own * 31.7)) - 0.5);
    seen *= mix(vec3(1.0), vec3(0.90, 1.0, 0.84), step(0.78, fract(own * 23.1)));
    return seen * (1.20 - 0.90 * dot(bent, bent)) * (1.0 - 0.35 * smoothstep(0.38, 0.5, max(abs(from.x), abs(from.y))));
}
// How far a place on the bars of a grating is turned away from their middle. The upright ones lie before the others.
vec2 round_of(vec2 at) {
    vec2 away = vec2((abs(at.x) - 4.0) * sign(at.x), (abs(at.y - 1.4) - 2.1) * sign(at.y - 1.4) / 0.6);
    return abs(away.x) < 1.0 ? vec2(away.x, 0.0) : vec2(0.0, away.y);
}
// Flakes that sink past it, a few near ones and more behind them
float flakes_in(vec2 at) {
    float much = 0.0;
    for (int i = 0; i < 2; i++) {
        float far = float(i), wide = 3.4 - 1.3 * far, column = floor(at.x / wide), own = random(vec2(column, 3.0 + far));
        float down = at.y / wide - Snow * (0.021 - 0.006 * far) * (0.8 + 0.4 * own) - own * 9.0, row = floor(down);
        vec2 dice = vec2(random(vec2(column + far * 17.0, row)), random(vec2(row, column - far * 5.0)));
        vec2 away = vec2(fract(at.x / wide), down - row) - vec2(0.28 + 0.44 * dice.x, 0.5);
        much += step(0.58, dice.y) * (1.0 - smoothstep(0.10, 0.24, length(away))) * (1.0 - 0.45 * far);
    }
    return min(much, 1.0);
}
// No sky shines into a room that is dark. There one sees the panes, which take a little of the light that the room has, each at its own angle.
// Without them a window beside a lamp would be a hole in the wall, or a way out.
float dull_panes_own(vec2 at) {
    vec2 pane = vec2(step(0.0, at.x), floor((at.y - 1.0) / (Pane.x < 5.5 ? 5.2 : 13.0)));
    if (Pane.x < 1.5) pane = floor(vec2(at.x + at.y * 0.771, at.x - at.y * 0.771) / 5.4);
    else if (Pane.x < 2.5) pane.y = floor((at.y - 1.4) / 4.6);
    return random(pane);
}
// Brighter than glass is: with less one does not see its bars on a small screen, and it is a hole again. But beside a fire it would be the brightest thing of the
// wall, as if it were day outside, so it has less than a third of what is more than a dim light.
vec3 dull_panes_finish(vec3 taken) {
    return taken * min(0.30 + 0.07 / max(max(taken.r, max(taken.g, taken.b)), 0.01), 1.0);
}
void main() {
    float edge = edge_of(on), soft = Body.z;
    if (edge > Body.x) {
        // The wall around it lies in its shade.
        // What stands out as far as the frame and the sill of a house throws more of it.
        float shade = Pane.x < 1.5 ? 0.58 * (1.0 - smoothstep(0.0, 1.0, length(max(abs(on - vec2(1.5, 3.4)) - Pane.yz - vec2(1.0, 1.6), 0.0)) / 5.0))
                                   : 0.42 * (1.0 - smoothstep(0.0, 1.8, edge - Body.x)) * smoothstep(-Pane.z, Pane.z, on.y + 3.0);
        gl_FragColor = vec4(0.0, 0.0, 0.0, shade);
        return;
    }
    // Collect up to 3 lighting requests and evaluate lit_there once inside a loop so light_up is not copied nine times.
    vec3 req_col0 = vec3(0.0), req_col1 = vec3(0.0), req_col2 = vec3(0.0);
    vec2 req_sl0 = vec2(0.0), req_sl1 = vec2(0.0), req_sl2 = vec2(0.0);
    float req_op0 = 0.0, req_op1 = 0.0, req_op2 = 0.0;
    int need = 1, branch = 0;
    vec3 extra = vec3(0.0), sky = vec3(0.0), seen = vec3(0.0), through = vec3(0.0);
    float glass = 0.0, oak_mix = 0.0, jewel_mix = 0.0;
    bool need_dull = false, has_oak = false;
    vec2 at = on;
    if (edge > 0.0) {
        vec2 rises = vec2(edge_of(on + vec2(0.3, 0.0)) - edge_of(on - vec2(0.3, 0.0)), edge_of(on + vec2(0.0, 0.3)) - edge_of(on - vec2(0.0, 0.3))) / 0.6;
        // Its edges are round, and there is a groove along it.
        float part = edge / Body.x, turned = smoothstep(0.62, 1.0, part) - 1.0 + smoothstep(0.0, 0.38, part);
        float groove = 1.0 - smoothstep(0.0, 0.10, abs(part - 0.42));
        // That of the temple has a golden sill.
        bool sill = has_jewels() && edge < 0.95 && on.y > Pane.z && abs(on.x) < Pane.y - 5.0;
        req_col0 = (sill ? vec3(0.80, 0.54, 0.14) : Frame) * (1.0 - 0.35 * groove);
        req_sl0 = rises * (turned * 0.9);
        req_op0 = 1.0 - 0.25 * groove;
        branch = 0;
    } else {
        vec2 goes = way.xy / max(way.z, 0.15);
        float side = Body.y, deep = Body.y;
        for (int i = 1; i <= STEPS; i++) {
            float here = Body.y * float(i) / float(STEPS), out_there = edge_of(on + goes * here);
            if (out_there > 0.0) {
                // A little back to where the ray has met it
                side = here - Body.y / float(STEPS) * clamp(out_there / max(dot(abs(goes), vec2(1.0)) * Body.y / float(STEPS), 0.05), 0.0, 1.0);
                deep = -1.0;
                break;
            }
        }
        at = on + goes * side;
        sky = mix(Low, High, 0.4);
        if (deep < 0.0) {
            // Its sides have the light of the glass, and the more of it the further in they are.
            vec2 inward = -vec2(edge_of(at + vec2(0.3, 0.0)) - edge_of(at - vec2(0.3, 0.0)), edge_of(at + vec2(0.0, 0.3)) - edge_of(at - vec2(0.0, 0.3))) / 0.6;
            req_col0 = Frame * 0.92;
            req_sl0 = inward;
            req_op0 = 0.55;
            extra = toned(Frame, vec3(0.8, 1.0, 1.0)) * sky * (0.30 + 0.55 * side / max(Body.y, 0.1));
            branch = 1;
        } else if (has_jewels()) {
            // Stones with round edges in dark metal. Light comes through them, and some falls on them.
            vec4 stone = jewel_at(at);
            vec2 slope = vec2(0.0);
#ifdef FULL
            float rim = 1.0 - clamp(stone.w / -0.9, 0.0, 1.0);
            slope = (vec2(jewel_at(at + vec2(0.2, 0.0)).w, jewel_at(at + vec2(0.0, 0.2)).w) - stone.w) * (4.0 * rim);
#endif
            vec3 jsky = mix(Low, High, clamp(0.5 - 0.5 * at.y / Pane.z, 0.0, 1.0));
            through = brighter(stone.rgb * (jsky * ((1.0 - Dark) * ThroughGlass * (0.25 + 0.90 * water_light(at))) * (0.25 + 0.75 * found) * (0.80 - 0.35 * dot(slope, vec2(0.45, 0.80)))), 2.2, 1.0);
            jewel_mix = past_edge(stone.w, 1.6 * Body.z);
            req_col0 = vec3(0.11, 0.13, 0.37); req_sl0 = vec2(0.0); req_op0 = 0.7;
            req_col1 = stone.rgb * 0.20; req_sl1 = slope; req_op1 = 0.9;
            need = 2;
            if (Dark > 0.0) {
                float own = dull_panes_own(at);
                req_col2 = vec3(1.15, 1.05, 1.36) * (0.80 + 0.40 * own);
                req_sl2 = (vec2(fract(own * 7.3), fract(own * 13.7)) - 0.5) * 1.2;
                req_op2 = 1.0;
                need = 3;
                need_dull = true;
            }
            branch = 2;
        } else {
            glass = passes(at, soft);
            seen = sky_in(at);
            if (Snow >= 0.0) seen = mix(seen, max(High, Low) * 1.35 + 0.12, 0.85 * flakes_in(at));
            if (Iron.a > 0.5) {
                req_col0 = Iron.rgb; req_sl0 = round_of(at) * 0.8; req_op0 = 0.9;
            } else {
                req_col0 = vec3(0.16, 0.14, 0.14); req_sl0 = vec2(0.0); req_op0 = 0.6;
            }
            if (Pane.x < 1.5) {
                // Its cross is of oak.
                vec2 beam = vec2(at.x / 0.78, at.y / 0.62), over = clamp((1.0 - abs(beam)) * vec2(0.78, 0.62) / soft + 0.5, 0.0, 1.0);
                oak_mix = max(over.x, over.y);
                if (oak_mix > 0.0) {
                    vec2 round = over.x > 0.0 ? vec2(clamp(beam.x, -1.0, 1.0), 0.0) : vec2(0.0, clamp(beam.y, -1.0, 1.0));
                    req_col1 = Frame * 0.80; req_sl1 = round * 0.8; req_op1 = 0.75;
                    has_oak = true;
                    need = 2;
                }
            }
            if (Dark > 0.0 && Iron.a < 0.5 && glass > 0.0) {
                float own = dull_panes_own(at);
                req_col2 = vec3(1.15, 1.05, 1.36) * (0.80 + 0.40 * own);
                req_sl2 = (vec2(fract(own * 7.3), fract(own * 13.7)) - 0.5) * 1.2;
                req_op2 = 1.0;
                need = 3;
                need_dull = true;
            }
            branch = 3;
        }
    }
    vec3 res0 = vec3(0.0), res1 = vec3(0.0), res2 = vec3(0.0);
    for (int pass = 0; pass < 3; pass++) {
        if (pass >= need) break;
        if (pass == 0 && branch == 2 && jewel_mix >= 1.0) continue;
        if (pass == 1 && branch == 2 && jewel_mix <= 0.0) continue;
        if (pass == 0 && branch == 3 && (glass >= 1.0 || oak_mix >= 1.0)) continue;
        if (pass == 1 && branch == 3 && (!has_oak || glass >= 1.0)) continue;
        vec3 c = pass == 0 ? req_col0 : pass == 1 ? req_col1 : req_col2;
        vec2 s = pass == 0 ? req_sl0 : pass == 1 ? req_sl1 : req_sl2;
        float op = pass == 0 ? req_op0 : pass == 1 ? req_op1 : req_op2;
        vec3 r = lit_there(c, s, op);
        if (pass == 0) res0 = r;
        else if (pass == 1) res1 = r;
        else res2 = r;
    }
    if (branch == 0) {
        gl_FragColor = shown(res0 * found, 1.0);
    } else if (branch == 1) {
        gl_FragColor = shown((res0 + extra) * found, 1.0);
    } else if (branch == 2) {
        vec3 metal = res0 * found;
        vec3 jglass = through + res1 * found;
        vec3 jseen = mix(metal, jglass, jewel_mix);
        if (need_dull) jseen = mix(jseen, dull_panes_finish(res2) * found, Dark);
        gl_FragColor = shown(jseen, 1.0);
    } else {
        vec3 bars = Iron.a > 0.5 ? res0 : res0 + sky * 0.05;
        if (has_oak) bars = mix(bars, res1 + Frame * sky * 0.18, oak_mix);
        vec3 colour = mix(bars * found, brighter(seen * (0.25 + 0.75 * found), 1.5, 1.0), glass);
        if (need_dull) colour += dull_panes_finish(res2) * found * (glass * Dark);
        gl_FragColor = shown(colour, 1.0);
    }
}
)";

}  // namespace beyond
