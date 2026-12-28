// The shaders of what rises over the walls of a hall (upper_storey.h) in the lighter qualities. It covers much of the picture, one face over the other, so nothing of it is left to a pixel but
// to be filled: all of it is worked out at the corners. That goes because each face has only one colour, which its corners bring along (storey_colours.h), because nobody throws a shadow as high up
// as that, and because no window shines there. Only water that runs down in it (cellar_water.h) has a pattern of its own. In the better qualities a storey is a body like all others (kBodyFull).
#pragma once

namespace beyond {

// How what glows in a storey beats, and its light on the stone beside it (storey_glow.h): how much of a beat has gone by at the row 0 of the room, and 1 more, what every
// row takes from that, what is always there, and what a swell adds. The better qualities have it for storeys and for bodies, and there all of it is 0 for these.
constexpr const char* kBeating = R"(
uniform vec4 Beat;
float beat_at(float row) {
    if (Beat.w <= 0.0) return Beat.z;
    float part = fract(Beat.x - row * Beat.y);
    return Beat.z + Beat.w * (smoothstep(0.0, BEAT_UP, part) * (1.0 - smoothstep(BEAT_UP, BEAT_DOWN, part)));
}
)";

// It needs kLight, kGameLight, kDull, kNight, kLeastLight, kFamily, kToned, kShoulder and kBeating. What it leaves out of kBodyVertex are cards, wind, the weathercock, what has its colours from the
// game's pictures, the village and its weather: none of that is up there.
constexpr const char* kStoreyVertex = R"(
attribute vec3 in_Position;
attribute vec4 in_Colour;        // the way it faces, how open it lies or how bright it is itself, and its matter with the flags of all bodies (solids.h)
attribute vec2 in_TextureCoord;  // red and green of its colour, and blue with how much of the light it gets that something beside it glows with. Of water its place on the way
uniform mat4 gm_Matrices[5];
uniform vec3 Stands;     // where what goes by is. 0 for all others
uniform vec3 FromGround; // what comes back from there by day
uniform vec3 ScreenHue;  // of what glows there (Hall::glow)
uniform float Flares;    // so much brighter than usual is what glows
uniform float Present;   // how much of its room is there, also of that
uniform float Gone;      // how much of it has dissolved (RoomModels::Passing)
uniform vec2 Shining[MATTERS];
varying vec4 seen;       // its colour in this light, and how much of what is behind it that hides. Below 0 it is water, and below -1.5 in a dark room
varying vec2 on;
varying float rock;         // where soft light has its middle and its end, and where water is on its way. 0 for whatever is solid
void main() {
    vec3 place = in_Position + Stands;
    gl_Position = gm_Matrices[4] * vec4(place, 1.0);
    vec2 first = floor(in_TextureCoord / 4096.0), second = in_TextureCoord - first * 4096.0, aside = (in_Colour.rg * 255.0 - 128.0) / 127.0;
    vec3 colour = vec3(first.x, second.x, first.y) / 2048.0, normal = vec3(aside, sqrt(max(1.0 - dot(aside, aside), 0.0)));
    float flags = floor(in_Colour.a * 255.0 + 0.5), kind = mod(flags, 32.0), more = step(127.5, flags), open = in_Colour.b;
    // A shade says at each corner how dark it is there. Soft light has as much of its colour as the game shows of the place.
    bool is_soft = kind == 26.0, is_water = kind == 4.0 && more > 0.5;
    on = is_soft ? aside : is_water ? in_TextureCoord - vec2(131072.0, 0.0) : vec2(0.0);
    rock = 0.0;
    if (Beat.y > 0.0 && kind < 0.5) {
        vec3 way = abs(normal);
        on = way.z > max(way.x, way.y) ? place.xy : vec2(way.x > way.y ? place.y : place.x, place.z);
        rock = 1.0;
    }
    if (is_water) {
        seen = vec4(limited(dull_light(place, normal, open, 0.0, 0.35)) * 0.4 + FROM_STORM * (open * (1.0 + Flares)), open > 0.01 ? -1.0 : -2.0);
        return;
    }
    if (is_soft && more < 0.5) {
        // The haze of the wood has its own colour and a broader falloff (shade_there). Move its centre past that of a gleam.
        if (second.y > 0.5) {
            on.x += 3.0;
            seen = shown(colour * Strength.x, open * (1.0 - Gone));
            return;
        }
        // One with an edge of its own is full up to 0.6 and ends at 1 (soft_shade). The form of that light, a little further away, is nearly the same.
        on = vec2(aside.x, aside.y > 0.25 ? 2.3 * aside.y - 1.3 : 0.0);
        seen = vec4(0.0, 0.0, 0.0, open * (1.0 - Gone));
        return;
    }
    vec3 there = is_soft ? shown_from(place.xy, 0.0, kNoWall, vec3(0.0, 0.0, 1.0)) : shown_high(place, normal);
    float beats = step(0.5, mod(floor(flags / 64.0), 2.0));
    if (is_soft) {
        if (beats > 0.5) there = 1.0 - 0.85 * there;  // some that is there in the dark, too (gleams_by)
        seen = vec4(colour * there * (open * (1.0 - Gone)), 0.0);
        return;
    }
    // A root fades into the wood. Each of its corners carries both numbers in the same byte (FadingRoot).
    float left = 1.0;
    if (kind == ROOTS && mod(floor(flags / 64.0), 2.0) > 0.5) {
        float both = floor(open * 255.0 + 0.5);
        open = floor(both / 16.0) / 15.0;
        left = mod(both, 16.0) / 15.0;
    }
    float key = 0.0;
    vec3 gleam = vec3(0.0);
    if (room_is_lit() > 0.0) {
        key = mix(open, 1.0, 0.5) * moonlight(place.xy);
        vec2 shines = Shining[int(kind + 0.5)];
        vec3 back = reflect(normalize(place - EyeAt), normal);
        float sun = max(dot(back, KeyShine), 0.0);
        gleam = Key * (key * sun / (shines.y - shines.y * sun + sun)) + Ambient * (0.16 * Strength.z * open * smoothstep(0.2, 1.0, back.z));
        gleam = (1.0 - exp(gleam * (fract(shines.x) * -4.0 * Strength.y))) * there;
    }
    vec3 light = limited(dull_light(place, normal, open, key, 0.35) + FromGround * (open * max(0.55 - 0.55 * normal.z, 0.0)) + least_on(normal)) * there;
    // What glows does so in the dark, too, and what stands beside it has some of that light.
    float beat = beat_at(place.y + place.x * BEAT_ACROSS);
    if (kind == 24.0) {
        light = vec3(beats > 0.5 ? 1.45 * open * mix(beat, 1.0, more) * Present : (1.0 + Flares) * Present);
        gleam = vec3(0.0);
    }
    vec3 lit = ScreenHue * (beat * second.y / 4095.0 * Present);
    light += lit * 3.0;
    gleam += lit * 0.30;
    find_family(kind);
    float spared = 1.0 / max(1.0 + 0.85 * family.w * max(dot(light, vec3(0.30, 0.59, 0.11)) - 1.0, 0.0), 0.7);
    light *= spared;
    light = shoulder(warmed(toned(colour, family.xyz), family, light) * light);
    seen = shown(light + (1.0 - 0.5 * light) * gleam * spared, (1.0 - Gone) * left);
}
)";

// That light has the form of a ball without an edge, and so has a shade. It needs Time and kFilm.
constexpr const char* kStoreyFragment = R"(
varying vec4 seen;
varying vec2 on;
varying float rock;
uniform float Runs;  // how much of the water is there that runs down in this one, or 0: none does
float zigzag(float at) { return abs(fract(at) - 0.5) * 2.0; }
float broken(vec2 at) {
    float row = at.y * 0.15 + 0.55 * zigzag(at.x * 0.043) + 0.30 * zigzag(at.x * 0.117 + at.y * 0.02), layer = floor(row);
    float along = at.x * 0.065 + layer * 0.37 + 0.35 * zigzag(at.y * 0.05), piece = floor(along);
    vec2 part = vec2(along - piece, row - layer), near = min(part, 1.0 - part) * vec2(19.0, 8.3);
    float own = fract(layer * 0.618 + piece * (0.414 + 0.277 * layer));
    return (0.25 + 0.98 * own + 0.67 * part.y) * (0.5 + 0.5 * min(min(near.x, near.y), 1.0));
}
void main() {
    if (rock > 0.5) {
        gl_FragColor = vec4(seen.rgb * broken(on), seen.a);
        return;
    }
    if (Runs > 0.0 && seen.a < -0.5) {
        vec2 film = film_there(on, seen.a < -1.5);
        gl_FragColor = vec4(seen.rgb * (0.8 * film.x), film.y) * Runs;
        return;
    }
    if (on.x > 1.5) {
        vec2 at = on - vec2(3.0, 0.0);
        float inside = max(1.0 - dot(at, at), 0.0);
        gl_FragColor = seen * (inside * (2.0 - inside));
        return;
    }
    float near = max(1.0 - dot(on, on), 0.0);
    gl_FragColor = seen * (near * near);
}
)";

}  // namespace beyond
