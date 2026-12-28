// The shaders of the fog on the ground (ground_fog.h).
#pragma once

namespace beyond {

constexpr const char* kFogDense = R"(
// Where there is hardly any one sees the ground as clearly as without it, and banks are as thick as milk.
float dense_of(float thick) {
    float dense = max(thick - 0.05, 0.0);
    return dense * (0.69 + 1.38 * dense);
}
// It never gets white, however much light falls into it.
vec3 never_white(vec3 colour) { return colour / (1.0 + 0.7 * max(max(colour.r, max(colour.g, colour.b)) - 0.62, 0.0)); }
)";

constexpr const char* kGroundFogVertex = R"(
attribute vec2 in_Position;      // on the ground
attribute vec4 in_Colour;        // how much fog there is, how thick it lies, how far it faces the moon, and how much of that gets there
// Where its structure is at home, and 4096 more across for every quarter of a pixel that the ground lies high there, and 8192 more down for every eighth
// of that structure that is still to be seen.
attribute vec2 in_TextureCoord;
uniform mat4 gm_Matrices[5];
uniform vec4 Strip;    // from this row of the ground to that one, 1 / how soft its ends are, and how much of it is there after the title
uniform vec4 Swings;   // how far each of the two rows does it to both sides, and where in its line (GroundFog::Cut::at)
uniform vec4 Home;     // of the broad structure and of the fine one
uniform vec2 Torn;     // 1 where it lies in banks with clear ground between them, less where it has only just come out of something, and how much of it a lamp hides
uniform vec4 PourAt[3];     // the lights in what pours out somewhere (GroundFog::kLights): the place, and 1 / how far one sees it
uniform vec3 PourLight[3];
#ifdef AROUND
uniform vec3 SeenFrom;
uniform vec2 Skin;     // how far up in the fog this one lies, and how much of all of it is there
#endif
varying vec4 fog;      // its light from everywhere and from the moon, and how much of that comes from one side
varying vec4 lamp;     // what lamps throw into it, and how much that is
varying vec3 away;     // the way on the ground from them to here, and how much of it they leave
varying vec4 on;       // its place in the two structures
varying vec3 lies;     // the first three numbers of the corner
varying vec4 rows;     // how far it is from both ends, how much of it is there, and how much of its structure
vec3 lamps = vec3(0.0), gold = vec3(0.0);  // all light of lamps here, and what is close to one
vec2 aside = vec2(0.0);
void add_lamp(vec4 place, vec4 colour, vec3 at) {
    if (colour.a <= 0.0) return;
    vec3 way = place.xyz - at;
    float far = length(way), near = far * place.w, part = max(1.0 - near * near, 0.0);
    part *= part;
    part *= part;
    vec3 comes = colour.rgb * part;
    lamps += comes;
    gold += comes * part;
    aside -= way.xy * (dot(comes, vec3(0.30, 0.59, 0.11)) / (far + 12.0));
}
vec2 swing(float x) {
    vec4 way = abs(fract(vec4(x) * vec4(0.047, 0.129, 0.047, 0.129) + Swings.yyww * vec4(1.0, 1.7, 1.0, 1.7)) - 0.5) * vec4(2.4, 1.6, 2.4, 1.6);
    return Swings.xz * (way.xz + way.yw - 1.0);
}
void main() {
    lies = vec3(in_Colour.r * 1.6, in_Colour.g * 1.6, in_Colour.b * 2.0 - 1.0);
    float high = floor((in_TextureCoord.x + 2048.0) / 4096.0), calm = floor((in_TextureCoord.y + 4096.0) / 8192.0);
    vec3 at = vec3(in_Position, 1.0 + 0.25 * high + 4.5 * min(lies.y, 1.1));
#ifdef AROUND
    at.z -= 4.5 * min(lies.y, 1.1) * (1.0 - Skin.x);
#endif
    gl_Position = gm_Matrices[4] * vec4(at, 1.0);
    rows = vec4((in_Position.yy + swing(in_Position.x) - Strip.xy) * Strip.z, Strip.w, Torn.x * calm / 8.0);
#ifdef AROUND
    // The flatter one looks through it the more of it there is before what lies behind it.
    vec3 looks = SeenFrom - at;
    rows.z *= Skin.y * clamp(sqrt(0.3 * length(looks) / max(looks.z, 1.0)), 1.0, 1.9);
#endif
    on = (in_TextureCoord.xyxy - vec2(4096.0 * high, 8192.0 * calm).xyxy) / vec4(300.0, 170.0, 210.0, 116.0) + Home;
    // Light goes through it, so it does not matter from where it comes. Only the moon also gives it an upper side.
    float moon = moonlight(at.xy) * in_Colour.a;
    float broad = smoothstep(-0.2, 0.9, gap(at.xy));
    vec3 light = Ambient * (0.62 - 0.32 * step(0.001, Night.z) + 1.1 * Night.y) + Key * (moon * (0.27 + 0.38 * broad)), pours = vec3(0.0);
    for (int i = 0; i < 4; i++) add_lamp(LampAt[i], LampColour[i], at);
    for (int i = 0; i < 4; i++) add_lamp(LampAt[i + 4], LampColour[i + 4], at);
    for (int i = 0; i < 3; i++) {
        if (PourAt[i].w <= 0.0) break;
        float near = max(1.0 - length(PourAt[i].xyz - at) * PourAt[i].w, 0.0);
        pours += PourLight[i] * (near * near);
    }
    // Where there is little of it the meadow shines through.
    vec3 thin = mix(vec3(0.82, 0.92, 1.0), vec3(0.66, 1.0, 0.84), step(0.001, Night.z));
    fog = vec4(0.74 * limited(light * mix(thin, vec3(0.82, 0.92, 1.0), smoothstep(0.10, 0.60, lies.y))), 0.35 + 0.65 * moon * (0.7 + 0.8 * broad));
#ifdef AROUND
#ifndef SMALL
    // Flat before an eye its blue would be that of water.
    fog.rgb *= vec3(1.12, 1.03, 0.86);
#endif
#endif
    fog.rgb += pours * (Strength.x * (0.25 + 0.75 * Strength.z));  // In the dark little of it is left, or that would be a lamp itself.
    float much = dot(lamps, vec3(0.30, 0.59, 0.11));
    // Fog in the very colour of a flame looks like sand on the meadow. More yellow than that it is light.
    lamp = vec4(limited(gold) * vec3(0.95, 0.96, 0.55) * min(Torn.y * 1.2, 1.0), 1.0 - exp(-1.6 * much));
    away = vec3(aside / max(much, 0.05), 1.0 - Torn.y * lamp.a);
#ifdef SMALL
    // It has no folds there. So all that a pixel does not have to know is worked out here, as far as the picture (shown). No fold keeps light from it
    // either, and in the blue of the others it would look like water.
    fog.rgb = shown(never_white(fog.rgb * (1.0 + fog.a * (0.50 * lies.z + 0.25 * (lies.y - 0.6)))), 1.0).rgb * vec3(1.05, 1.0, 0.925);
    float left = exp(-dense_of(lies.y));
    lamp.rgb *= 0.32 * left * (1.0 - left);
#endif
}
)";

// How thick it lies for the numbers of the two structures. GroundFog works out the same: whoever changes one changes the other.
constexpr const char* kFogForm = R"(
float fog_form(float broad, float fine, float torn) {
    float body = smoothstep(0.32, 0.80, 0.62 * broad + 0.38 * fine), thread = max(1.0 - abs(2.0 * fine - 1.0) * 1.7, 0.0);
    return mix(0.75, 0.02 + body + 0.22 * thread * thread, torn);
}
)";

constexpr const char* kGroundFogFragment = R"(
varying vec4 fog;
varying vec4 lamp;
varying vec3 away;
varying vec4 on;
varying vec3 lies;
varying vec4 rows;
void main() {
    vec2 ends = clamp(rows.xy, 0.0, 1.0);
    float there = rows.z * (ends.x - ends.y);
#ifdef SMALL
    float wisps = rows.w * lies.x * (0.25 + 0.77 * lies.y * max(1.5 - lies.y, 0.0));
    if (lies.y + 0.5 * wisps < 0.07) there = 0.0;  // One would not see any of it (GroundFog::build).
#endif
    if (there <= 0.0) {  // A strip has whole cells, and beyond its ends the next one goes on.
        gl_FragColor = vec4(0.0);
        return;
    }
#ifdef SMALL
    float thick = lies.y;
    if (wisps > 0.0) thick = max(thick + (noise(on.zw * vec2(1.9, 2.2)).g - 0.5) * wisps, 0.0);
#else
    vec2 at = on.zw;
    float broad = 0.0, fine = 0.0, form = 0.75;
#ifndef FULL
    if (rows.w > 0.0)  // What pours has no structure here (GroundFog::put_all).
#endif
    {
        broad = noise(on.xy).r;
        at.x += 0.25 * broad;
        fine = noise(at).g;
        form = fog_form(broad, fine, rows.w);
    }
    float thick = lies.x * form, relief = 0.0;
#ifdef FULL
    // Its folds have a side that is turned to the moon: there it grows thicker away from it.
    // Beside a lamp it is that lamp.
    float next = noise(at + mix(vec2(3.0, 2.4), away.xy * 12.0, lamp.a) / vec2(210.0, 116.0)).g;
    relief = lies.x * (fog_form(broad, next, rows.w) - form);
    // That light runs out softly to both sides of a fold, or the crests behind somebody's steps are like drawn rings.
    float side = 0.7 * (next - fine), folds = 0.5 * lies.x * rows.w * (side + sqrt(side * side + 0.01));
    // Wisps: what is thin is torn, and what is thick has folds.
    float wisp = noise(on.zw * vec2(2.7, 3.1) + vec2(0.35 * fine, 0.22 * broad)).r;
    thick = max(thick + (wisp - 0.5) * rows.w * rows.w * min(4.0 * lies.x, 1.0) * (0.25 + thick * max(1.3 - thick, 0.0)), 0.0);
#endif
#endif
    // Light that falls straight on it goes through, and one sees the ground. What it leaves there is gold, at the rims of its swirls and on their side
    // to the lamp. What lies thicker than all around it is nearer to the light.
    float dense = dense_of(thick), veil = 1.0 - exp(-dense * there * away.z);
#ifdef SMALL
    gl_FragColor = vec4(fog.rgb * veil + lamp.rgb * there, veil);
#else
    vec3 colour = never_white(fog.rgb * (1.0 + fog.a * (0.50 * lies.z + 0.9 * relief + (thick - lies.y) + 0.25 * (lies.y - 0.6))));
    float whole = 1.0 - exp(-dense), rim = 4.0 * whole * (1.0 - whole) * there;
#ifdef FULL
    float gold = 0.07 + 0.9 * folds / (1.0 + 1.6 * folds);
#else
    float gold = 0.08;
#endif
    gl_FragColor = shown(colour, veil) + vec4(lamp.rgb * (rim * gold), 0.0);
#endif
}
)";

}  // namespace beyond
