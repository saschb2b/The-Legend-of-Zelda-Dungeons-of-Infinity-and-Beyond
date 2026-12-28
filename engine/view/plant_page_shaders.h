// The shaders of the nets and cards that show the pictures of plants and of the meadow (plant_page.h). They follow those of single leaves and
// blades, whose pieces they use.
#pragma once

namespace beyond {

// Where a corner of a net lies in the picture of its plant.
constexpr const char* kPlantNet = R"(
uniform vec4 Cells[19];  // of every kind: the first variant and the size of one on the canvas, from 0 to 1
vec2 seen_at() {
    vec4 cell = Cells[int(colours + 0.5)];
    return cell.xy + vec2(floor(own * 64.0 + 0.5) + across * 0.5 + 0.5, along) * cell.zw;
}
)";

constexpr const char* kPlantNetVertex = R"(
uniform vec3 Lean;       // what a pixel of height adds to the place of what stands like a card
uniform vec2 Shaded;     // how much of the main light walls keep from a thing, and how dark the way is that it stands in
uniform vec4 Drawn;      // the main light in the picture, and that of the surroundings
uniform vec4 Cards[2];   // of the meadow: the first picture and the way to the next one, the size of one, how many are side by side, and the flowers
uniform vec3 Hues[4];    // what the grass in the pictures is multiplied with for the coldest and the warmest blade, first the fresh ones, then the dry ones
varying vec2 on;
varying vec3 shed;       // the light on it
#ifndef SMALL
uniform vec4 OnFloor;    // a place in the room times the last two plus the first two is its place on a canvas of both floors, from 0 to 1
uniform float Level;     // whether a floor is there, and not the top of a wall
varying vec3 ground;     // of a blade: its root on that canvas, and 1
varying vec3 moonlit;    // and what falls on it through the crowns, which that canvas does not know
#endif
// The picture of a card of the meadow
void show_card() {
    vec3 at = unfold(Lean), root = in_Position + vec3(at.x - in_Position.x, 0.0, 2.0), tint = vec3(1.0 + 0.20 * sheen * corner.y);
    gl_Position = gm_Matrices[4] * vec4(at, 1.0);
    float which = floor((-1.0 - in_TextureCoord.y) * 0.5), open = in_Colour.g * Strength.z;
    // In the rain flowers are half closed.
    if (kind > 0.5 && kind < 1.5 && Rain > 0.5 && count < 1.5) which += Cards[1].w;
    float row = floor((which + 0.5) / Cards[1].z);
    on = Cards[0].xy + vec2(which - row * Cards[1].z, row) * Cards[0].zw + vec2(corner.x * 0.5 + 0.5, 1.0 - corner.y) * Cards[1].xy;
    // All pictures of grass have the same green, also those of dry grass.
    if (spread.z > 1.5) tint *= mix(Hues[2], Hues[3], in_Colour.r);
    else if (kind < 0.5 || (kind > 2.5 && kind < 3.5)) tint *= mix(Hues[0], Hues[1], in_Colour.r);
#ifndef SMALL
    // Where a room is dark, only the picture of a floor knows how far its light reaches. There a card finds that of the lamps itself.
    ground = vec3(OnFloor.xy + root.xy * OnFloor.zw, Level * step(0.5, Strength.z));
    shed = tint * (2.5 * open);
    moonlit = vec3(0.0);
    if (Night.z > 0.0) {
        shed *= dappled_card(vec2(at.x, root.y), Key * open, open, corner.y, moonlit) * mix(0.88, 1.0, corner.y);
        moonlit *= tint * (1.15 * Strength.x);
    }
    if (ground.z > 0.5) return;
#endif
    leveled = 1.0;
    vec3 light = dull_light(root, mix(vec3(0.0, 0.30, 0.954), vec3(0.0, 0.86, 0.51), hangs), open, mix(open, 1.0, 0.4) * moonlight(root.xy), 0.35) + sun_on(root);
    if (Night.z > 0.0) {
        // Here the canvas gives it no dark between the blades, so it gets darker towards its root.
        vec3 more;
        light *= dappled_card(vec2(at.x, root.y), Key * open, open, corner.y, more) * mix(0.68, 1.0, corner.y);
        light += more * 2.4;
    }
    shed = tint * 1.25 * limited(light);
    // The mushrooms of the mines keep their colour, and shine a little (kMeadowShape).
    if (kind > 3.5 && kind < 4.5 && count > 1.5) shed = mix(shed, vec3(dot(shed, vec3(0.30, 0.59, 0.11))), 0.8) + 0.20;
}
void main() {
    if (in_TextureCoord.y < 0.0) {
        show_card();
        return;
    }
    vec3 at = place();
    float left = at.z < 26.0 ? 1.0 - 0.6 * mark_above(at.xy) : 1.0;  // as in kPlantVertex
    at += Lean * high;
    gl_Position = gm_Matrices[4] * vec4(at, 1.0);
    on = seen_at();
    // The picture has its own light already, which is that of a day. Too little of it is left between its leaves at night. A gust that turns
    // them over makes them pale.
    float known = (Drawn.w + max(dot(normal, Drawn.xyz), 0.0)) * (1.0 - 0.22 * Night.z);
    leveled = 0.72;  // as in kPlantFull
    shed = limited(dull_light(at, normal, Strength.z, (1.0 - 0.75 * Shaded.x) * moonlight(at.xy), 0.35) + sun_on(at) + least_on(normal)) * ((1.0 - Shaded.y) * left * (1.0 + 0.45 * turned) / known);
#ifndef SMALL
    ground = moonlit = vec3(0.0);
#endif
}
)";
constexpr const char* kPlantNetFragment = R"(
varying vec2 on;
varying vec3 shed;
uniform sampler2D gm_BaseTexture;
uniform float There;     // how much of it one sees
#ifdef SMALL
uniform vec4 Veil;       // the light of the air before it, and how much of it that hides
#else
varying vec3 ground;
varying vec3 moonlit;
uniform sampler2D Light; // on the floors
#endif
void main() {
    vec4 seen = texture2D(gm_BaseTexture, on);
    vec3 much = shed;
#ifndef SMALL
    if (ground.z * seen.a > 0.0) much = much * texture2D(Light, ground.xy).rgb + moonlit;
#endif
    gl_FragColor = vec4(shoulder(seen.rgb * much) * 0.8, seen.a);
#ifdef SMALL
    gl_FragColor.rgb = gl_FragColor.rgb * (1.0 - Veil.a) + Veil.rgb * (Veil.a * seen.a);
#endif
    gl_FragColor *= There;
}
)";

// Its shadow on a floor, away from the main light. For that it stands upright. Blades throw none.
constexpr const char* kPlantNetShadeVertex = R"(
uniform vec4 From;       // the way of the shadow for one pixel of height
uniform float Floor;     // its height
varying vec2 on;
void main() {
    if (in_TextureCoord.y < 0.0) {
        gl_Position = vec4(2.0, 2.0, 2.0, 1.0);
        on = vec2(0.0);
        return;
    }
    vec3 at = place();
    // Seen from the light it is a little larger than for the eye.
    at.xy += From.xy * (at.z - Floor + high * 1.15) + vec2(across, along * 2.0 - 1.0) * (high * 0.09);
    gl_Position = gm_Matrices[4] * vec4(at.xy, 0.0, 1.0);
    on = seen_at();
}
)";
constexpr const char* kPlantNetShadeFragment = R"(
varying vec2 on;
uniform sampler2D gm_BaseTexture;
uniform vec4 Shade;
void main() { gl_FragColor = Shade * texture2D(gm_BaseTexture, on).a; }
)";

// For the pictures themselves: a card of the meadow that fills its place on the canvas, without any light.
constexpr const char* kMeadowPictureVertex = R"(
uniform vec2 Size;
varying vec4 on;
varying vec4 card;
void main() {
    unfold(vec3(0.0));
    on = spread;
    card = sizes;
    gl_Position = gm_Matrices[4] * vec4(in_Position.xy + vec2(corner.x * 0.5, -corner.y) * Size, 0.0, 1.0);
}
)";
constexpr const char* kMeadowPictureFragment = R"(
void main() {
    vec4 seen = drawn();
    gl_FragColor = shown(toned(seen.rgb, vec3(1.0 - 0.75 * keeps, 1.0, 1.0)), seen.a);
}
)";

}  // namespace beyond
