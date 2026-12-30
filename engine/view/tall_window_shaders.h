// The shaders of the tall windows of a hall (tall_windows.h). An eye that looks down from the room sees the glass, the deep sill before it and one of its sides. Every
// pixel follows its ray in there and finds out which of these it meets.
//
// The glass and the light below it ask the same function (window_shaders.h).
#pragma once

namespace beyond {

constexpr const char* kTallWindowVertex = R"(
attribute vec3 in_Position;     // -1 or 1 to the sides, and pixels down from the middle of the glass
uniform mat4 gm_Matrices[5];
uniform vec3 Middle, Along, Down, Out;  // of the glass, and the ways of one pixel from there
uniform vec3 Depths;    // so far before the glass is the wall, so deep is the sill, and so far below the middle the wall ends
uniform float Reach;    // half as wide as all of it
varying vec3 on;        // across, down, and out from the glass
varying vec3 way;       // the ray to there
varying vec3 world;
varying vec3 found;     // how much of the wall the game shows there
#ifndef FULL
varying vec3 light, on_sill;
#endif
void main() {
    on = vec3(in_Position.x * Reach, in_Position.y, Depths.x);
    world = Middle + Along * on.x + Down * on.y + Out * on.z;
    if (in_Position.z > 0.5) {
        float row = in_Position.y;
        on = vec3(in_Position.xy,-1.0);
        world = Middle + Along*in_Position.x*(7.0+row*6.0)+Down*(Depths.z-6.0);
        world += Out*(Depths.y+3.0+min(row,1.0)*9.0+max(row-2.0,0.0)*38.0);
        if (row > 1.5) world.z = row>2.5 ? 0.8 : 4.5;
    }
    found = shown_there(world.xy + Out.xy * 6.0, Out);
    gl_Position = gm_Matrices[4] * vec4(world, 1.0);
#ifdef AROUND
    vec3 ray = leaned(world) - EyeAt;
#else
    vec3 ray = world - EyeAt;
#endif
    way = vec3(dot(ray, Along), dot(ray, Down), dot(ray, Out));
#ifdef AROUND
    // Its wall has turned back before that eye (leaning.h). So the ray goes in there as steeply as it meets that.
    float turned = leaned_fold(world);
    way.yz = vec2(way.y * cos(turned) + way.z * sin(turned), way.z * cos(turned) - way.y * sin(turned));
#endif
#ifndef FULL
    float key = 0.5 * moonlight(world.xy + Out.xy * 12.0);
    light = limited(dull_light(world + Out * 3.0, Out, 0.8, key, 0.35));
    on_sill = limited(dull_light(world + Out * 3.0, vec3(0.0, 0.0, 1.0), 0.8, key, 0.35));
#endif
}
)";

constexpr const char* kTallWindowFragment = R"(
varying vec3 on;
varying vec3 way;
varying vec3 world;
varying vec3 found;
uniform vec3 Middle, Along, Down, Out;
uniform vec3 Depths;
uniform vec4 Body;      // how wide its frame is, half a pixel of the target, whether the storm stands behind it, and a number of its own
uniform vec3 Frame;     // what that is made of
uniform vec3 Low, High; // the sky behind it, at its foot and at its top
uniform vec4 SunFall;
uniform vec3 Sun;
uniform float Dark;     // how far the game keeps this room dark
uniform float Sheet;   // how bright the cloud is below a window of the fortress
uniform float Shed;     // how much light of its panes lies on the stone around it
uniform float There;    // how much of it is there
#ifndef FULL
varying vec3 light, on_sill;
#endif
vec3 lit_at(vec3 colour, vec3 place, vec3 normal, float open) {
    vec3 stone = toned(colour, vec3(0.8, 1.0, 1.0));
#ifdef FULL
    light_up(place, normal, open, 0.5 * moonlight(world.xy + Out.xy * 12.0), vec2(0.0), 0.35, 0.35);
    return finished(warmed(stone, vec4(0.8, 1.0, 1.0, 0.0), dull), normal, 0.25, 0.0);
#else
    vec3 here = mix(light, on_sill, clamp(normal.z, 0.0, 1.0));
    return shoulder(warmed(stone, vec4(0.8, 1.0, 1.0, 0.0), here) * here * open);
#endif
}
float random(vec2 cell) { return fract(sin(dot(cell, vec2(12.9898, 78.233)) + Body.w) * 437.5453); }
// The light of the storm on a stone inside of the opening: back from there to the glass, and through that if something comes in.
float storm_on(vec3 at, float level) {
    if (Body.z < 0.5) return 0.0;
    float aside = dot(SunFall.xy, Along.xy), forward = dot(SunFall.xy, Out.xy), high = max(at.z, 0.0) / max(forward, 0.05), grown = 1.0 + SunFall.z * high;
    float soft = (0.25 + Falling.z * high) / grown;
    vec2 pane = vec2(at.x - aside * high, at.y - high) / grown;
    return passes(pane, soft) * through_water(vec2(pane.x + Middle.x + Middle.y, pane.y), soft) * level;
}
vec3 sky_in(vec2 at) {
    if (Pane.x > 10.5) {
        // Most have no glass. Where there are panes of two colours each is a little uneven, too.
        vec3 there = mix(High, Low, smoothstep(-Pane.z, Pane.z, at.y));
        if (Pane.x > 17.5) {
            float drift = Falling.x*628.3185;
            float crest = 12.0+3.0*sin(0.45*at.x+drift*4.0)+1.2*sin(0.91*at.x+drift*7.0);
            float cloud = smoothstep(crest-2.0,crest+2.5,at.y);
            there += vec3(0.36,0.69,0.98)*cloud*(0.6+0.38*cos((at.y-crest)*0.46)+Sheet*0.75);
        }
        if (Others.a <= 0.0) return there;
        float own = random(vec2(floor((at.x - Cut.y) / Grid.x), floor((at.y - Pane.z) / Grid.z)));
        return there * stained(at) * (0.78 + 0.44 * fract(own * 7.3) + 0.10 * sin(at.x * 0.9 + at.y * 0.7 + own * 9.0));
    }
    vec2 pane = vec2(floor(at.x / 8.0 + 0.5), floor((at.y - Pane.z) / 9.5));
    float own = random(pane), up = clamp(0.5 - 0.5 * at.y / Pane.z, 0.0, 1.0);
    // Old glass: every pane is a little uneven.
    float waves = 0.10 * sin(at.x * 0.9 + at.y * 0.7 + own * 9.0) + 0.06 * sin(at.y * 1.9 - at.x * 0.5 + own * 23.0);
    return mix(Low, High, clamp(up + 0.30 * (own - 0.5), 0.0, 1.0)) * (0.88 + 0.24 * fract(own * 7.3) + waves);
}
void main() {
    if (on.z < 0.0) {
        float run = on.y, t = Falling.x*628.3185, side = on.x;
        float wave = run*4.4-t*5.0+Body.w;
        float centre = side + 0.23*sin(1.7*run+t*2.0) + 0.12*cos(wave*2.3+side*7.0);
        float lane = exp(-centre*centre*5.7);
        float fold = sin(wave+side*4.0+sin(7.0*side+run*4.0-t*7.0));
        float curls = 0.52+0.25*fold+0.20*sin(wave*2.0-9.0*centre);
        float mist = lane*curls*smoothstep(0.0,0.7,run)*(1.0-smoothstep(1.75,3.0,run));
        mist *= 0.60*(1.0-smoothstep(0.7,1.0,abs(side)))*There;
        gl_FragColor = vec4(vec3(0.45,0.63,0.94)*(0.81+0.42*Sheet)*mist*found,mist);
        return;
    }
    float edge = outside_of(on.xy), soft = Body.y;
    if (edge > Body.x) {
        float far = edge - Body.x, shade = 0.40 * (1.0 - smoothstep(0.0, 2.2, far));
        vec3 shed = mix(Low, High, clamp(0.5 - 0.5 * on.y / Pane.z, 0.0, 1.0)) * found * (Shed * exp(-0.22 * far) * (1.0 - smoothstep(9.0, 14.0, far)));
        // It goes out before the wall ends. What stands before that on the ledge would be cut in two.
        shed *= smoothstep(0.0, 9.0, Depths.z - on.y);
        if (Pane.x > 17.5) {
            float rise = 1.0-smoothstep(-16.0,23.0,on.y);
            float from_below = Sheet*rise*(1.0-smoothstep(0.0,14.0,far))*smoothstep(0.0,2.1,far);
            shed += vec3(0.19,0.36,0.61)*from_below;
        }
        gl_FragColor = vec4(shed * 0.8, shade) * There;
        return;
    }
    vec3 lit_colour = vec3(0.0), lit_place = world + Out * 2.0, lit_normal = Out;
    float lit_open = 1.0;
    int branch = 0;
    float glass = 0.0;
    vec3 extra = vec3(0.0), sky_there = vec3(0.0), sky = vec3(0.0);
    vec3 at = vec3(0.0);
    if (edge > 0.0) {
        // Its edges are worn, and a groove goes along it.
        vec2 rises = vec2(outside_of(on.xy + vec2(0.3, 0.0)) - outside_of(on.xy - vec2(0.3, 0.0)), outside_of(on.xy + vec2(0.0, 0.3)) - outside_of(on.xy - vec2(0.0, 0.3))) / 0.6;
        float part = edge / Body.x, turned = smoothstep(0.62, 1.0, part) - 1.0 + smoothstep(0.0, 0.38, part);
        float groove = 1.0 - smoothstep(0.0, 0.12, abs(part - 0.45));
        vec2 slope = rises * (turned * 0.9);
        lit_colour = Frame * (1.0 - 0.35 * groove);
        lit_normal = normalize(Out + Along * slope.x + Down * slope.y);
        lit_open = 1.0 - 0.25 * groove;
        branch = 0;
    } else {
        // How far the ray goes on to the glass, to the sill and to one of the sides
        float to_glass = on.z / max(-way.z, 0.001), to_sill = way.y > 0.001 ? (Pane.z - on.y) / way.y : 1000.0;
        float to_side = abs(way.x) > 0.001 ? ((way.x > 0.0 ? Pane.y : -Pane.y) - on.x) / way.x : 1000.0;
        float far = min(to_glass, min(to_sill, to_side));
        at = on + way * far;
        vec3 place = Middle + Along * at.x + Down * at.y + Out * at.z;
        sky = mix(Low, High, 0.4);
        vec3 stone = toned(Frame, vec3(0.8, 1.0, 1.0));
        float near = clamp(1.0 - at.z / Depths.y, 0.0, 1.0);  // 1 at the glass
        if (far < to_glass) {
            bool level = to_sill <= to_side;
            vec3 normal = level ? vec3(0.0, 0.0, 1.0) : Along * (way.x > 0.0 ? -1.0 : 1.0);
            // Where two of them meet it is darker.
            float corner = level ? min(Pane.y - abs(at.x), at.z + 1.0) : min(Pane.z - at.y, at.z + 1.0), open = 0.45 + 0.55 * smoothstep(0.0, 3.5, corner);
            lit_colour = Frame * (level ? 1.0 : 0.86);
            lit_place = place + normal * 2.0;
            lit_normal = normal;
            lit_open = open;
            // Whoever stands behind the glass keeps the sky from the sill, and from the foot of its sides.
            float kept = watched() * (1.0 - smoothstep(8.0, 20.0, Pane.z - at.y + Watcher.y));
            extra = stone * sky * ((level ? 0.16 + 0.42 * near : 0.12 + 0.34 * near) * open * (1.0 - 0.80 * kept));
            extra += stone * Sun * (storm_on(at, level ? 1.0 : 0.35) * 0.8);
            branch = 1;
        } else if (outside_of(at.xy) > 0.0) {
            lit_colour = Frame * 0.8;
            lit_open = 0.5;
            extra = stone * sky * 0.45;
            branch = 2;
        } else {
            glass = passes(at.xy, soft);
            if (Pane.x > 17.5) glass *= 1.0-0.95*watched()*past_edge(beside_watcher(at.xy),soft+0.12);
            // The brightest of it stays cold, or it would be the white of a summer day. That of an early sun stays warm.
            vec3 most = Low.r > Low.b ? vec3(1.30, 1.12, 0.82) : vec3(1.00, 1.15, 1.27);
            vec3 through = sky_in(at.xy) * through_water(vec2(at.x + Middle.x + Middle.y, at.y), soft);
            sky_there = min(through, most);
            // A coloured pane keeps its colour while it flashes behind it, and only gets a little paler. None is white: beside whoever stands there it would be a lamp in his hand.
            if (Others.a > 0.0) sky_there = mix(through * min(1.0 / max(max(through.r, max(through.g, through.b)), 0.01), 1.0), sky_there, 0.08);
            sky_there *= 0.25 + 0.75 * found;
            // Lead and iron, with a little of the light on their edges
            lit_colour = vec3(0.15, 0.14, 0.15);
            lit_open = 0.6;
            branch = 3;
        }
    }
    vec3 lit = vec3(0.0), dull_lit = vec3(0.0);
    bool need_dull = branch == 3 && Dark > 0.0 && glass > 0.0;
    bool skip_bars = branch == 3 && glass >= 1.0;
    for (int pass = 0; pass < 2; pass++) {
        if (pass == 0 && skip_bars) continue;
        if (pass == 1) {
            if (!need_dull) break;
            // In a dark room the panes only take a little of the light that is in there.
            vec2 pane = vec2(floor(at.x / 8.0 + 0.5), floor((at.y - Pane.z) / 9.5));
            float own = random(pane);
            vec2 slope = (vec2(fract(own * 7.3), fract(own * 13.7)) - 0.5) * 1.2;
            lit_colour = vec3(1.15, 1.05, 1.36) * (0.80 + 0.40 * own);
            lit_place = world + Out * 2.0;
            lit_normal = normalize(Out + Along * slope.x + Down * slope.y);
            lit_open = 1.0;
        }
        vec3 res = lit_at(lit_colour, lit_place, lit_normal, lit_open);
        if (pass == 0) lit = res;
        else dull_lit = res;
    }
    if (branch == 0) gl_FragColor = shown(lit * found, There);
    else if (branch == 1) gl_FragColor = shown(shoulder(lit + extra) * found, There);
    else if (branch == 2) gl_FragColor = shown((lit + extra) * found, There);
    else {
        vec3 bars = lit + sky * 0.07;
        vec3 colour = mix(bars * found, brighter(sky_there, 1.5, 1.0), glass);
        if (need_dull) colour += dull_lit * found * (glass * Dark);
        gl_FragColor = shown(colour, There);
    }
}
)";

}  // namespace beyond
