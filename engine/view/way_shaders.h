// The way behind the opening of a door. There is no model of it: a plane lies in the opening, and for each of its pixels this follows the
// eye's ray further on, to the floor of the way or to one of its sides. Only an eye that goes through it behind the player needs one (DoorDrawing).
#pragma once

namespace beyond {

constexpr const char* kWayVertex = R"(
attribute vec3 in_Position;
uniform mat4 gm_Matrices[5];
uniform vec3 Stands;    // the corner of the door's drawing. The opening is given from there
uniform vec4 Side;      // where the two sides of the way are, where it starts on the way out, and the height of its floor
uniform vec4 Out;       // the way out; whether the next room is lit, for an eye behind him up to 2 where its light falls through into this one; 1 if stairs go down there, 2 if the hero came up them
uniform vec2 Lintel;    // the edge of it at which the view into the way ends (Doorway::Edge)
varying vec3 from, way; // the place in the opening, and the ray to there
varying vec3 light;     // where the way starts
#ifndef AROUND
varying float ends;     // so deep one sees into it
#else
attribute vec2 in_TextureCoord;
attribute vec4 in_Colour;  // of the model, where a face looks: across the way and up. As the normals of solids. And 0 for the stone around it
uniform float Around;
uniform vec2 Meets;     // of a model of it: how lit the room at its other end is, and how far away that is
uniform vec3 Shine;     // and the daylight there, if it leads out of a house
varying vec3 looks;
varying vec3 dressed;  // distance along a stone course, across it, and floor (0), wall (1) or vault (2)
#endif
void main() {
    from = in_Position + Stands;
    gl_Position = gm_Matrices[4] * vec4(from, 1.0);
    way = from - EyeAt;
    vec2 along = abs(Out.yx);
#ifdef AROUND
    dressed = vec3(in_TextureCoord, in_Colour.a * 255.0);
    looks = vec3(floor(in_Colour.rg * 2.0 + 0.5) - 1.0, in_Colour.b);
    if (Around > 1.5 && Around < 3.5) {
        vec3 normal = vec3(along * looks.x, looks.y);
        if (Around > 2.5) {
            vec3 cut = (in_Colour.rgb * 255.0 - 128.0) / 127.0;
            normal = vec3(along * cut.x + Out.xy * cut.z, cut.y);
            looks = vec3(cut.xy, 1.0);
        }
        light = Shine;
        if (Around < 2.5 && looks.xy == vec2(0.0)) return;  // its end
        light = limited(dull_light(from + 2.0 * normal, normal, 0.80, 0.45, 0.55));
        // It is as dark as the game has it there, and gets light from the other end. The picture of its floor knows a part of that already.
        float deep = clamp((dot(from.xy, Out.xy) - Side.z) / Meets.y, 0.0, 1.0);
        vec3 there = mix(shown_there(from.xy, normal), vec3(1.0), Meets.x * deep * deep);
        light = light * (looks.y > 0.5 && looks.z > 0.5 ? mix(vec3(1.0), there, 0.6) : there) + Shine * (looks.y > 0.5 ? 0.9 : 0.6) * deep * deep;
        // From outside there is nothing of it.
        if (Around < 2.5 && dot(normal, way) > 0.0) gl_Position = vec4(0.0, 0.0, 9.0, 1.0);
        return;
    }
#endif
#ifdef AROUND
    // Its wall leans back before that eye (leaning.h), and the ray goes in there as steeply as it meets that. Over it one would see the floor before the door in here.
    way = leaned(from) - EyeAt;
    way.xy -= leaned_slope(from) * way.z;
#endif
    vec3 foot = vec3(along * (Side.x + Side.y) * 0.5 + Out.xy * (Side.z - 6.0), Side.w);
    light = limited(dull_light(foot, vec3(0.0, 0.0, 1.0), 0.80, 0.55, 0.35));
#ifndef AROUND
    ends = max(Lintel.x - Side.z + (Lintel.x - dot(EyeAt.xy, Out.xy)) * (Lintel.y - Side.w) / max(EyeAt.z - Lintel.y, 1.0), 4.0);
#endif
}
)";

constexpr const char* kWayFragment = R"(
varying vec3 from, way;
varying vec3 light;
#ifndef AROUND
varying float ends;
uniform vec3 Threshold; // the light on the ground at the mouth, without the lamps of this room
#endif
uniform vec4 Side, Out;
uniform vec2 Post;      // where the door's drawing starts beside the way, and its rows for a pixel of height
uniform vec4 Flat;      // the picture of the floor,
uniform vec2 Frames;    // and where that of the door is on the same canvas
uniform vec3 Next;      // the light of the next room
uniform vec4 Stair;     // the stone of the walls, and how much of it the game shows there
uniform sampler2D gm_BaseTexture;
const float kFalls = 0.5;  // of stairs
const float kJoints = 0.65, kWorn = 1.30;  // how dark a joint is in there, and how much of its skin the light quality shows
#ifdef AROUND
varying vec3 looks;
varying vec3 dressed;  // distance along a stone course, across it, and floor (0), wall (1) or vault (2)
uniform float Around;   // 1 plane, 2 model, 3 vault, 4 view into the vault before the crossing
uniform vec3 Gate;      // half the width between the jambs, the height to the beam and length of the way
uniform float Shut;     // how much there is of the plane while he goes through
uniform float Boards;   // 1 in a house: its sides are of wood
uniform float Broken;   // 1 for the hole in the castle's wall: its picture has no floor, and one walks over the stones of the wall
// The very same marks as on the wall outside, in world pixels. Wedges meet across the vault in staggered courses.
float gate_stone(vec2 at, vec2 size, float rough) {
    vec2 block = floor(at / size), inner = at - block * size;
    float seed = fract(dot(block, vec2(0.319, 0.731)) + 0.21 * block.x * block.y);
    vec4 worked = worked_stone(at + 64.0 * vec2(seed, seed * 3.7));
    vec2 distance_in = min(inner, size - inner);
    float seam = min(distance_in.x, distance_in.y) - rough * (0.12 * seed + 0.55 * worked.w);
    float joint = mix(0.32, 1.0, smoothstep(-0.02, 0.43, seam));
    float lip = smoothstep(0.02, 0.35, seam) * (1.0 - smoothstep(0.35, 0.91, seam));
    float bevel = lip * (inner.y > size.y * 0.5 ? 0.32 : -0.15);
    float grain = (1.35 * worked.z + dot(worked.xy, vec2(0.17, 0.32))) * rough;
    return (0.98 + (seed - 0.5) * 0.32 + grain + bevel) * joint;
}
// The floor and the two sides of the wall that is cut away before an eye stay, or one would look out of the room beside them.
#define CAN_OPEN (from.z > Opens.y + 0.5 && (looks.z > 0.5 || looks.y > 0.5))
#endif
const float kDeep = 0.11, kHalf = 0.24;  // so much of the light a way has in its darker half, and in the other one
void main() {
    vec2 aside = abs(Out.yx);
    float along = dot(from.xy, aside), turn = dot(way.xy, aside), leads = dot(way.xy, Out.xy), start = dot(from.xy, Out.xy) - Side.z;
    turn += turn < 0.0 ? -0.001 : 0.001;
    float falls = min(Out.w, 1.0) * kFalls;
#ifdef AROUND
    // From eye level the first treads are a landing. The winding flight drops out of view beyond them.
    if (Around < 1.5 && Out.w > 0.5) falls = 0.055;
#endif
    float to_floor = (Side.w - falls * start - from.z) / min(way.z + falls * leads, -0.001);
    float to_side = ((turn < 0.0 ? Side.x : Side.y) - along) / turn;
    bool lies = to_floor < to_side;
    vec3 at = from + way * min(to_floor, to_side);
#ifdef AROUND
    bool model = Around > 1.5 && Around < 3.5;
    if (model) at = from;
#endif
    float deep = max(dot(at.xy, Out.xy) - Side.z, 0.0), high = at.z - Side.w, across = dot(at.xy, aside);
#ifdef AROUND
    bool around = model && looks.z < 0.5, over = around && looks.y > 0.5;  // the stone around it, and that from above
    if (model) lies = looks.y > 0.5 && !over;
    if (Around > 2.5) {
        // Trace the two widths of the vault until he enters it. At its far end only the light may tell of another room.
        float d = dressed.x, h = dressed.y, wall = step(0.5, dressed.z), vault = step(1.5, dressed.z);
        vec3 direct = light;
        if (!model) {
            float outward = max(leads, 0.01), centre = (Side.x + Side.y) * 0.5;
            float ray = outward / abs(turn), offset = (along - centre) * sign(turn);
            float mouth = max((Gate.x - offset) * ray, 0.0), narrow = (10.5 - offset) * ray;
            float side = mouth < 5.0 ? mouth : narrow < 7.0 ? 6.0 : min(narrow + 6.5 * ray, max(Gate.z - 13.0, narrow));
            // With no light beyond it, carry the narrow return into shadow. Otherwise a single
            // pixel jumps from the near stones straight to the dark at the other end.
            if (Out.z < 0.5 && mouth >= 5.0) side = max(6.0, narrow);
            float top = (Gate.y - min(from.z - Side.w, Gate.y)) * outward / max(way.z, 0.001);
            if (top > 7.0) top += (57.0 - Gate.y) * outward / max(way.z, 0.001);
            float ground = max(to_floor * outward, 0.0);
            deep = min(ground, min(top, side));
            high = from.z - Side.w + way.z * min(deep, Gate.z) / outward;
            if (deep >= Gate.z) {
                // A plain stretch of masonry behind two courses of floor. No actual tile in that room can be seen.
                float past = min(ground - Gate.z, 21.0);
                float x = along + turn * (Gate.z + past) / outward - centre;
                float z = max(high + way.z * past / outward, 0.0);
                vec3 tint;
                if (past < 21.0) {
                    vec2 paving = vec2(x + 5.25 * mod(floor(past / 10.5), 2.0), past);
                    tint = vec3(0.42, 0.46, 0.54) * gate_stone(paving, vec2(10.5), 0.6) * (1.0 - 0.4 * smoothstep(12.0, 21.0, past));
                } else {
                    vec2 courses = vec2(x + 8.0 * mod(floor(z / 8.0), 2.0), z);
                    tint = toned(Stair.rgb, vec3(1.0)) * gate_stone(courses, vec2(16.0, 8.0), 1.0);
                    tint *= (0.46 + 0.35 * smoothstep(0.0, 6.0, z)) * (1.0 - 0.48 * smoothstep(18.0, 44.0, z));
                }
                gl_FragColor = vec4(shoulder(Next * tint * 0.73) * 0.8, 1.0) * Shut;
                return;
            }
            d = min(deep, Gate.z - deep);
            wall = ground > deep ? 1.0 : 0.0;
            vault = top < min(ground, side) ? 1.0 : 0.0;
            float lateral = along + turn * deep / outward - centre;
            h = wall > 0.5 && vault < 0.5 ? high : lateral;
            // Where a wall turns across the passage the course goes on along the return.
            if (wall > 0.5 && vault < 0.5 && (side == 6.0 || side == Gate.z - 13.0)) d += abs(lateral) - 10.5;
            direct *= Stair.a * (wall > 0.5 ? 0.50 : 0.85);
        }
        // The plinth and the impost continue the courses of the hall. Joints are measured in pixels of the room, including around the curve.
        vec2 place = vec2(d, h);
        float width = 16.0, height = 8.0;
        if (vault > 0.5) {
            // The ring has eight wedges. Alternate the joints by half a stone in each successive ring.
            width = 8.5;
            height = 6.676;
            // The six pixels just past the jambs rise by as many as thirty. Measure on the slope, or
            // every wedge above the far lintel stretches all the way from the spring to the crown.
            if (model && d < 13.0) {
                float rise = 40.0 + 17.0 * sin(h / 17.0) - Gate.y;
                place.x -= (length(vec2(6.0, rise)) - 6.0) * clamp((13.0 - d) / 6.0, 0.0, 1.0);
            }
            place.x += 0.9;
            place.y += height * 0.5 * mod(floor(place.x / width), 2.0);
        }
        else if (wall > 0.5) {
            if (h < 4.25) height = 4.25;
            else if (h < 11.9) height = 7.65, place.y += height - 4.25;
            else if (h < 23.12) height = 11.22, place.y += 2.0 * height - 11.9;
            else if (h < 34.0) height = 10.88, place.y += 3.0 * height - 23.12;
            else height = 6.0, place.y += 4.0 * height - 34.0;
        } else {
            width = 10.0;
            height = 10.5;
            if (d < 7.0) width = 7.0, height = 2.0 * Gate.x, place.y += Gate.x;
        }
        if (vault < 0.5) place.x += width * (0.5 * mod(floor(place.y / height), 2.0)) * step(7.0, d);
        if (Broken > 0.5) {
            vec4 cut = worked_stone(place * 0.45);
            place += cut.xy * 2.4;
        }
        float rib = (1.0 - Broken) * smoothstep(0.5 * Gate.z - 3.0, 0.5 * Gate.z - 1.6, d);
        float wear = gate_stone(place, vec2(width, height), wall > 0.5 ? 1.0 : 0.55);
        wear = mix(wear, 1.04 + 0.3 * worked_stone(place).z, rib * wall);
        if (Broken < 0.5 && wall > 0.5) wear *= 1.0 - 0.65 * (smoothstep(5.0, 5.5, d) - smoothstep(6.3, 7.0, d));
        vec3 stone = toned(Stair.rgb, vec3(1.0));
        if (wall < 0.5) stone = vec3(0.265, 0.28, 0.33);
        float joint_light = wall > 0.5 ? smoothstep(0.0, 5.0, high) : smoothstep(0.0, 4.0, mix(10.5, 17.0, smoothstep(7.0, 13.0, d)) - abs(h));
        float entry = exp2(-0.078 * d), from_room = 0.60 + 0.86 * entry;
        vec3 lit = direct * from_room + vec3(0.083, 0.086, 0.10) * Stair.a;
        if (!model) {
            // In the dark even the last return of the jambs must disappear before it can outline a rectangle.
            if (Out.z > 0.5) lit = mix(lit, Next * (0.31 + 0.82 * entry), smoothstep(0.34 * Gate.z, Gate.z - 4.0, deep));
            else lit *= exp2(-0.14 * max(0.0, deep - 5.0));
        }
        // While the model still spans both halves, its last jambs would draw a sharp frame around the dark.
        // Once both rooms are present each supplies just its own half, up to the rib.
        if (model && Out.z < 0.5) lit *= 1.0 - smoothstep(wall > 0.5 ? Gate.z - 13.0 : 0.55 * Gate.z, Gate.z - 6.0, deep);
        if (Broken > 0.5 && !model) lit *= 1.0 - smoothstep(Gate.y - 2.0, Gate.y, from.z - Side.w);
        gl_FragColor = vec4(shoulder(stone * lit * wear * (0.5 + 0.5 * joint_light)) * 0.8, 1.0) * (model ? 1.0 : Shut);
        return;
    }
#endif
    // The game has a floor there too, two by two tiles. The sides go on with the stones of the posts.
    float tile = Post.x + 8.2 + (across - Side.x) / (Side.y - Side.x) * 15.6;
    vec2 spot = aside * tile + Out.xy * (Side.z + clamp(mod(deep, 16.0), 0.6, 15.4)) - Flat.xy + Flat.zw;
    // The picture of the floor has no black lines. How deep the joints are and how worn the plates says its skin, as in the room. That of the smallest quality
    // has the shade of the door's frame in it, too (structure.h). So its ways do without.
    float worn = 1.0;
    if (lies) {
#ifndef SMALL
        spot = read_skin(spot);
#ifdef FULL
        worn = skin.a * 2.0 * (1.0 - kJoints * depth_there());
#else
        worn = mix(1.0, skin_tone, kWorn);
#endif
#endif
    } else {
        float stone = 1.0 + mod(deep, 5.0);
        spot = aside * (Post.x + (turn < 0.0 ? stone : 32.0 - stone)) + Out.xy * (Side.z + high * Post.y) - Flat.xy + Frames;
    }
    vec4 pixel;
#ifdef AROUND
    // Who goes through stands on it, and no pixel of it is as large as a hand there: each goes over into those beside it.
    if (model && lies) {
        vec2 first = aside * (Post.x + 8.0) + Out.xy * Side.z, corner = min(first, first + aside * 16.0 + Out.xy * 16.0) - Flat.xy + Flat.zw;
        vec2 on = spot - 0.5, part = fract(on), rest = 1.0 - part;
        on -= part;
        vec2 before = (rest * rest * rest + 4.0 - 6.0 * part * part + 3.0 * part * part * part) / 6.0, after = 1.0 - before;
        vec2 low = on - 0.5 + (4.0 - 6.0 * part * part + 3.0 * part * part * part) / (6.0 * before), high = on + 1.5 + part * part * part / (6.0 * after);
        low = clamp(low, corner + 0.5, corner + 15.5) * Canvas.xy;
        high = clamp(high, corner + 0.5, corner + 15.5) * Canvas.xy;
        pixel = (texture2D(gm_BaseTexture, low) * before.x + texture2D(gm_BaseTexture, vec2(high.x, low.y)) * after.x) * before.y +
                (texture2D(gm_BaseTexture, vec2(low.x, high.y)) * before.x + texture2D(gm_BaseTexture, high) * after.x) * after.y;
#ifdef FULL
        vec4 marks = worked_stone(vec2(across, deep));
        pixel.rgb *= 1.0 + (1.0 - Boards) * (0.7 * marks.z + 0.20 * marks.y - 0.14 * marks.x);
#endif
    } else
#endif
    pixel = texture2D(gm_BaseTexture, sharp_at(spot, Canvas.zw) * Canvas.xy);
    vec3 colour = toned(mix(vec3(0.20, 0.18, 0.20), pixel.rgb / max(pixel.a, 0.004), step(0.5, pixel.a)), vec3(1.0)) * worn;
#ifdef AROUND
    if (Around > 0.5 && (!lies || Broken > 0.5)) {
        // Its ceiling goes on with them.
        float up = lies ? across - Side.x : high;
        if (model && abs(looks.y) > 0.5) up = 24.0 + (over ? max(Side.x - across, across - Side.y) : min(across - Side.x, Side.y - across));
        float wide = 14.0 + 3.0 * Boards, board = 8.0 - 3.0 * Boards, row = floor(up / board), stone = deep / wide + 0.5 * mod(row, 2.0) + 0.3, near = smoothstep(120.0, 40.0, length(way));
        // How high a course is in the picture, as an angle. An eye that has climbed sees the sides almost along their stones, down to the end of the stairs.
        if (!model) near = lies ? 1.0 : smoothstep(0.008, 0.02, 8.0 * abs(turn) * length(vec2(leads, way.z)) / (max(abs(way.z), 0.001) * (1.0 + min(to_floor, to_side)) * dot(way, way)));
        vec2 inner = vec2(fract(stone) * wide, up - row * board);
        float edge = min(min(inner.x, wide - inner.x), min(inner.y, board - inner.y)), kind = fract(sin(dot(vec2(floor(stone), row), vec2(12.99, 78.23))) * 437.5);
        float grain = Boards * 0.07 * sin(inner.y * 4.0 + kind * 9.0 + 1.5 * sin(deep * 0.21 + kind * 5.0)), soft = 0.9 - 0.4 * Boards, joint = 0.25, worn = 0.3 * smoothstep(board - 2.0, board - 1.0, inner.y);
#ifdef FULL
        // Whoever goes through stands right beside them. Joints are as sharp as they are near. Those of stones are not straight, their edges are worn, and a mason
        // has left his marks, which have the light of the room behind him.
        if (model) {
            float close = 1.0 - smoothstep(40.0, 90.0, length(way));
            vec2 own = vec2(deep, up) + kind * vec2(237.0, 389.0);
            vec4 worked = worked_stone(own) * (close * (1.0 - Boards));
            soft = mix(soft, clamp(0.012 * length(way), 0.16, 0.9), close);
            joint = mix(joint, 0.40, close * (1.0 - Boards));  // Mortar lies in it, and no eye is near enough to a hole that is black.
            edge -= 0.35 * worked.w * worked.w;
            worn += close * (1.0 - Boards) * 0.16 * (1.0 - smoothstep(0.7, 1.9, edge)) + 0.8 * worked.z + 0.34 * worked.y - 0.26 * worked.x;
            grain = mix(grain, 0.5 * (grain_at(own / 64.0).g - 0.5), close * Boards);
        }
#endif
        // Far away and seen from the side its joints would only flicker.
        colour = toned(Stair.rgb, vec3(1.0)) * (model ? 1.0 : Stair.a) * mix(0.95, (0.85 + 0.35 * kind + grain) * mix(joint, 1.0, smoothstep(0.2, 0.2 + soft, edge)) * (1.0 + worn), near);
    }
#endif
    // Little light gets where floor and sides meet, and the less the deeper.
    float corner = lies ? min(across - Side.x, Side.y - across) : max(high, 0.0);
    float open = 0.45 + 0.55 * smoothstep(0.0, 5.0, corner);
#ifndef AROUND
    // Without a spill it is the ground of the room and nearly black. As in the drawing only the last two of its sixteen rows are lit: the far ones where light falls in from the next room, and
    // else the near ones, by this one. So a door tells whether it is lit behind it, and nobody takes a way for a pane or for a leaf in the floor's colour.
    bool lit_there = Out.z > 0.5;
    float part = min(deep / ends, 1.0), row = lit_there ? part : 1.0 - part;
    vec3 here = light / max(max(light.r, max(light.g, light.b)), 1.0), comes = lit_there ? Next : here;
    vec3 lit = mix(here, comes, row) * mix(kDeep, kHalf, smoothstep(0.48, 0.64, row)) + comes * (smoothstep(0.83, 0.92, row) * (lies ? mix(1.0, 1.0 / open, 0.5) : 0.40));
    if (lies && lit_there && Out.w < 0.5) {
        // On the floor the light at the mouth runs back to the far sill. The joints and the shade under the posts still belong to the stone.
        vec3 sill = min(Threshold * 1.8, comes * (1.0 + kHalf));
        lit = max(lit, mix(Threshold * 0.84, sill, smoothstep(0.0, 1.0, part)));
    }
#else
    // An eye that is as low as he is sees all of the way, and the floor behind it. That is half as light as it will be, or the opening would be a pane. Where light falls
    // through, the near end stays dark.
    float fade = 0.70 * exp2(deep * -0.26), far = deep / 26.0, through = max(Out.z - 1.0, 0.0);
    vec3 lit = (light * fade * (1.0 - 0.75 * through) + Next * (min(Out.z, 1.0) * min(far * far * (0.7 + 0.6 * through), 0.5 + 0.4 * through))) * (lies ? 1.0 : 0.80);
    if (model) {
        // Both rooms light it from their ends, and what is in its middle nobody has to see but as the way between them.
        corner = min(min(across - Side.x, Side.y - across) + (abs(looks.x) > 0.5 ? 9.0 : 0.0), min(high + (lies ? 9.0 : 0.0), 24.0 - high + (looks.y < -0.5 ? 9.0 : 0.0)));
        lit = light * mix(0.95, 0.68, smoothstep(0.0, 34.0, deep)) + vec3(0.065, 0.07, 0.085);
        // From above, where a wall leans back, one sees into solid stone.
        open = over ? 0.22 : around ? 0.6 : 0.45 + 0.55 * smoothstep(0.0, 5.0, corner);
        // At its end it is dark, or one sees that it is day outside, and brighter over the ground there.
        if (max(abs(looks.x), abs(looks.y)) < 0.5) colour = vec3(1.0), lit = light * (0.62 + 0.38 * smoothstep(3.0, 11.0, high)), open = 1.0;
    }
#endif
    // As in the drawing they wind down to the left, and those that he came up to the right: each step is a wedge with a pale worn edge, and the next one
    // begins in its shadow. Of a way to the south one sees no more than its first eleven pixels. So its steps are narrow, turn around a place far
    // behind the post, and keep their light.
    if (Out.w > 0.5 && lies) {
        bool ahead = Out.y > 0.5, right = (Out.y > Out.x) ^^ (Out.w > 1.5);
        float turns = ahead ? 0.11 : 0.42, behind = ahead ? 14.0 : 1.0;
        vec2 from_post = vec2((right ? Side.y - across : across - Side.x) + behind, deep + (ahead ? 0.0 : 1.5));
        float wide = length(from_post), turned = atan(from_post.y, from_post.x) / turns, stair = floor(turned), part = turned - stair, pale = min(1.1, 0.42 * turns * wide);
        float edge = 1.0 - smoothstep(pale - 0.2, pale + 0.2, (1.0 - part) * turns * wide + (ahead ? 0.12 : 0.25) * sin(wide * 1.9 + stair * 4.0));
        vec3 stone = toned(Stair.rgb, vec3(1.0));
        colour = mix(stone * mix(1.0, 0.35 + 0.65 * smoothstep(0.05, 0.45, part), min(stair, 1.0)), mix(stone, vec3(dot(stone, vec3(0.30, 0.59, 0.11))), 0.4) * 1.7, edge);
        lit = light * (Stair.a * (ahead ? exp2(-0.2 * stair) : 0.8 * exp2(-0.8 * stair)));
#ifdef AROUND
        lit *= 1.0 - smoothstep(9.0, 27.0, deep);
#endif
        open = 1.0;
    }
    gl_FragColor = vec4(shoulder(colour * lit * open) * 0.8, 1.0);
#ifdef AROUND
    if (Around > 0.5 && !model) gl_FragColor *= Shut;
#endif
}
)";

}  // namespace beyond
