// Stone in the shaders: what a mason has left on it, and all about the stones of a wall that is finer than their faces.
#pragma once

namespace beyond {

// That of plain bodies and of walls (made_pictures.h). `at` counts the pixels of the game to the right and up. How it falls there, how much lighter
// it is, and how far its edges have chipped.
constexpr const char* kWorkedStone = R"(
vec4 worked_stone(vec2 at) {
    vec4 stone = pattern_at(at / 64.0, 3.0);
    return vec4((stone.rg * 2.0 - 1.0) * 1.6, stone.b - 0.5, stone.a);
}
// A place on a face that looks there, in its real lengths to the right and up. What goes over all faces at once is drawn out into smears on some.
#ifdef AROUND
// An eye behind the player also sees from close by what turns to a corner of the room, and where a face goes far back below a rounded edge and hardly rises. So its marks
// lie along the nearest of eight ways, and what it goes back counts as well as what it rises: on what hangs over `over` is 1, on what leans back -1, and on an upright
// face it is the same.
vec2 on_face(vec3 place, vec3 way, float over) {
    vec3 much = abs(way);
    if (much.z > max(much.x, much.y)) return place.xy;
    vec2 to = normalize(step(0.38, much.xy / length(way.xy)) * sign(way.xy)), along = much.x > much.y ? vec2(-to.y * sign(to.x), abs(to.x)) : vec2(abs(to.y), -to.x * sign(to.y));
    return vec2(dot(place.xy, along), place.z + over * dot(place.xy, to));
}
// The corners of a wall cannot say that they look down (WallCourses::told). What hangs over there is level for them, but for what is lost in a byte.
vec2 on_face(vec3 place, vec3 way) { return on_face(place, way, way.z < 0.15 ? 1.0 : -1.0); }
// How well that eye sees them on a body: on a face that it only just sees they would be drawn out into hair, and where their place goes over from one way to the next one
// they would jump. A worn edge has none.
float shows_marks(vec3 way, vec3 back) {
    vec3 much = abs(way);
    float wide = max(much.x, much.y), aside = min(much.x, much.y) / max(length(way.xy), 0.001);
    return smoothstep(0.08, 0.30, dot(way, back)) * smoothstep(0.0, 0.10, abs(much.z - wide)) * max(step(wide, much.z), smoothstep(0.0, 0.10, abs(aside - 0.38)));
}
// Right before that eye the marks on a stone are as large as a hand, and blurred. There finer ones lie on them, which nobody sees who is further away.
float close_by(float far) { return 1.0 - smoothstep(45.0, 110.0, far); }
vec4 finer_stone(vec2 at, float far) {
    float near = close_by(far);
    return near > 0.0 ? worked_stone(at * 4.3 + 17.0) * near : vec4(0.0);
}
vec4 worked_from(vec2 at, float far) { return worked_stone(at) + finer_stone(at, far) * vec4(0.55, 0.55, 0.40, 0.30); }
// Where a face turns from the one to the other its marks go over into each other.
vec4 worked_there(vec3 place, vec3 way, vec2 own, float far) {
    float leans = abs(way.z) > max(abs(way.x), abs(way.y)) ? 1.0 : smoothstep(0.10, 0.30, way.z);
    vec4 worked = leans < 1.0 ? worked_from(on_face(place, way, 1.0) + own, far) * (1.0 - leans) : vec4(0.0);
    return leans > 0.0 ? worked + worked_from(on_face(place, way, -1.0) + own, far) * leans : worked;
}
#else
vec2 on_face(vec3 place, vec3 way) {
    vec3 much = abs(way);
    return much.z > max(much.x, much.y) ? place.xy : vec2(much.x > much.y ? place.y : place.x, place.z);
}
#endif
// What falls to the right and up on an upright one, as `tilted` takes it
vec2 slope_on(vec3 way, vec2 fall) { return abs(way.x) > abs(way.y) ? vec2(way.x > 0.0 ? -fall.y : fall.y, fall.x) : vec2(fall.x, way.y < 0.0 ? fall.y : -fall.y); }
// How a hand has spread the plaster of a wall: long bent strokes, some rising and some falling, with smooth places between them. How it falls there, and how
// much lighter it is. Whoever stands right before the wall sees them, and nobody who is further away.
vec3 trowelled(vec2 at, float far) {
    float near = 1.0 - smoothstep(60.0, 110.0, far);
    if (near <= 0.0) return vec3(0.0);
    float which = sin(at.x / 14.0 + 1.7 * sin(at.y / 11.2 + 0.9)) + 0.9 * sin(at.y / 8.7 - at.x / 26.6 + 1.3 * sin(at.x / 19.6)), other = step(which, 0.0);
    vec2 way = mix(vec2(0.853, 0.523), vec2(0.905, -0.426), other), on = vec2(dot(at, way), dot(at, vec2(-way.y, way.x)));
    on.y += 2.2 * sin(on.x / 13.0 + 2.0 * other + 0.7 * sin(on.y / 9.0));
    // Fine marks, drawn out to ten times their length
    float high = (grain_at((on * vec2(0.1, 1.0) + other * vec2(29.0, 17.0)) / 64.0).r - 0.5) * smoothstep(0.0, 0.45, abs(which)) * near;
    return vec3(way.y, -way.x, 0.13) * (0.45 * high);
}
)";

// Where on its stone a place of a wall is (WallCourses::kPlain): from 0 to 1 along it, pixels above its upper edge or behind that, pixels to the
// next joint, and to the next edge.
constexpr const char* kOnStone = R"(
uniform float Laid;  // 1: something is at the foot of every stone, not on its ledge
uniform vec3 OneHue;     // Stones differ from each other (StoneVariety): so much more of each colour does one have at most,
uniform vec4 OtherHue;   // and in another way. The last number: so much wider is a joint at most
uniform vec3 WholeHue;   // So much more or less than the colour of the drawing do all of them have,
uniform vec3 TimberHue;  // and what is of wood between them
uniform vec2 StoneKind;  // whether this piece has bricks, and whether it has hewn beams
// A brick is known by its light, which is less than that of any stone. Where it stands in a wall it gets that back: its paint is dark enough.
bool is_a_brick() { return StoneKind.x > 0.0 && shade.y > 0.53 && shade.y < 0.71; }
float light_of_bricks(bool crown) { return !crown && is_a_brick() ? 1.5 : 1.0; }
// The number of a stone is its light. What has no stones has all of that, and the pale edge of a wall less than any stone. Cut stones are chosen by what follows from it here
// (Tint, wall_masonry.cpp).
vec2 dice_of_stone() { return fract(floor(shade.y * 255.0 + 0.5) * vec2(0.6180340, 0.7548777)); }
float is_a_stone() { return step(0.53, shade.y) * step(shade.y, 0.986); }
// A beam without joints has a number that says which way it lies, and whether it is hewn (WallCourses::kTimberAside).
bool lies_across() { return mod(floor(shade.y * 255.0 + 0.5), 2.0) > 0.5; }
bool is_hewn() { return StoneKind.y > 0.0 && shade.y > 0.986 && shade.y < 0.994; }
// The strokes of the axe on that run along it, short and a little aslant, as the game draws them. So much is this the lower end of one, where the next one lies deeper.
// `up` is that of on_stone().
float stroke(float up, float wide) {
    float along = lies_across() ? world.x : world.y, way = 0.1875 * along + 0.28 * up + 0.15 * sin(0.21 * along), number = floor(way), on = way - number;
    float there = smoothstep(-0.45, 0.45, sin(0.62 * along + 2.4 * number));  // each ends somewhere else, in a point
    wide = max(wide * there, 0.02);
    return smoothstep(0.0, 0.06, on) * (1.0 - smoothstep(0.3 * wide, wide, on)) * there * smoothstep(0.0, 1.5, -up) * smoothstep(-10.0, -8.0, up);
}
vec3 hue_of_stone() {
    vec2 dice = (dice_of_stone() * 2.0 - 1.0) * is_a_stone();
    return (1.0 + WholeHue) * (1.0 + OneHue * dice.x + OtherHue.rgb * dice.y);
}
// How much wider the joint at this end of it is
float loose_there(float along) { return OtherHue.w > 0.0 ? OtherHue.w * fract(dice_of_stone().x * 5.0 + 0.37 * step(0.5, along)) * is_a_stone() : 0.0; }
vec4 on_stone(bool crown) {
    vec2 on = (fract(drawn.xy) - 0.04) / 0.92;
    float side = (0.5 - abs(on.x - 0.5)) * 16.0;
    // A brick that lies on the wall around a lower floor (wall_tops.cpp) has a joint and an edge on all of its sides.
    if (is_a_brick()) {
        side = min(side, (0.5 - abs(on.y - 0.5)) * 8.0);
        return vec4(on.x, on.y * 8.0, side, max(side - 1.0, 0.0));
    }
    float up = on.y * 2.0 - 1.0, ledge = crown ? 19.0 : 4.0, over = up < 0.0 ? up * 10.0 : up * ledge;
    return vec4(on.x, over, min(side, min((up + 1.0) * 10.0, (1.0 - up) * ledge)), abs(over));
}
vec2 its_pixel() { return floor(drawn.xy) + 0.5 + at.xy - drawn.xy; }
)";

// The game draws the cliffs of the village light on all sides. So those that turn their back to the late sun have what the warm ground throws back.
constexpr const char* kShadeOfCliffs = R"(
uniform float Crag;   // how light it is where no mason has laid it (crags.h), and 0 for stones
vec3 in_its_shade(vec3 normal) { return Crag > 1.2 ? mix(vec3(1.0), vec3(1.80, 1.38, 0.92), smoothstep(0.1, 0.8, normal.x)) : vec3(1.0); }
)";

// The joints are deep and not straight, edges have chipped, and here and there something grows or lies.
constexpr const char* kStoneOfWall = R"(
uniform vec4 Growth;  // its colour against that of the stones, and how much there is
uniform float Rough;  // 1 as from the quarry, 0 smooth
const float kLying = 1.12;  // so light is at most what lies on top, where the sun falls on it
float rubbed = 0.0;         // how much it is an edge that hands and time have rubbed smooth: there it shines like silk
float whole = 1.0;          // how much of its upper edge has not chipped, so that light finds it
float stands = 1.0;         // Of a rough stone only what stands out shines, so much. Its hollows and its joints are dull.
// A place on wood, along its fibres and across them. Boards stand upright, and a beam lies along its wall.
vec2 on_timber(vec3 way) {
    if (is_a_stone() > 0.5) return vec2(world.z, abs(way.x) > abs(way.y) ? world.y : world.x);
    return lies_across() ? vec2(world.x, world.y + world.z) : vec2(world.y, world.x + world.z);
}
// In plaster there are a few specks of sand, one to three pixels long.
float speck(vec2 place) {
    const vec2 kCell = vec2(11.0, 6.0);
    vec2 cell = floor(place / kCell), dice = fract((cell.x + 17.0 * cell.y) * vec2(0.6180340, 0.7548777));
    vec2 away = place - (cell + 0.5) * kCell - (dice - 0.5) * vec2(8.0, 3.5);
    return step(dice.x, 0.5) * (1.0 - smoothstep(0.55, 1.0, length(away * vec2(0.75, 1.1)) / mix(0.5, 1.2, dice.y)));
}
// How the stone falls to the right and down. A course may be of wood or of plaster instead: `other` says how much of it is.
vec2 work_stone(bool crown, float uneven, vec2 other, inout vec3 colour, inout vec3 normal, inout float open) {
    vec4 on = on_stone(crown);
    // Every stone has marks of its own. Over a course without joints they go on (StoneCut::seamless). A trowel leaves broad ones.
    bool wooden = other.x > 0.5, plastered = other.y > 0.5;
    float coarse = wooden || plastered ? 0.0 : Rough;
    vec2 own = floor(shade.y * 255.0 + 0.5) * vec2(23.7, 38.9), joint = vec2(-0.1, 0.5 + 0.4 * coarse);
    vec4 worked;
#ifdef AROUND
    if (!wooden && !plastered) {
        float far = length(world - EyeAt);
        worked = worked_there(world, normal, own, far);
        if (Crag < 0.5) joint = mix(joint, vec2(0.5 * (joint.x + joint.y)), 0.7 * close_by(far));  // and the edge of a joint is as sharp as it is near
        else worked.w *= 0.35;  // Rock has no joints, and where a corner of it is gone there is no hole.
    } else
#endif
    {
        vec2 place = wooden ? on_timber(normal) : on_face(world, normal) * (plastered ? 0.42 : 1.0);
        vec4 seen = pattern_at((place + own) / 64.0, wooden ? 0.0 : 3.0);
        // On the narrow edge of a beam a dark fibre would be a stain.
        float grain = (seen.g - 0.5) * (is_hewn() && on.y > -0.2 ? 0.4 : 1.0);
        worked = wooden ? vec4(0.0, -0.9 * grain, 0.8 * grain, 0.0) : vec4((seen.rg * 2.0 - 1.0) * 1.6, seen.b - 0.5, seen.a);
    }
    worked.w *= 0.15 + 0.85 * coarse;
    float gap = on.z - worked.w * 1.1 * coarse - loose_there(on.x), deep = 1.0 - smoothstep(joint.x, joint.y, gap), edge = on.w;
    float bite = smoothstep(0.0, 0.45, worked.w * 3.2 - 0.9 - edge) * (1.0 - deep), worn = (1.0 - smoothstep(0.2, 1.6, edge)) * (1.0 - bite);
    float rough = min(uneven, 1.2) * (wooden ? 1.0 : plastered ? 0.35 : Rough);
    if (Crag > 0.5) {
        colour *= in_its_shade(normal) * (crown ? min(Crag, kLying) : Crag);
        rough *= 0.65;  // its faces are drawn smooth
#ifdef AROUND
        // On those that turn their back to a low sun it would light up the rim of every mark.
        rough *= mix(0.3, 1.0, smoothstep(-0.10, 0.25, dot(normal, KeyFrom)));
#endif
    }
    colour *= (1.0 + (plastered ? 0.5 : 1.35) * rough * worked.z) * (1.0 - 0.68 * deep) * (1.0 + 0.12 * bite);
    // Right below the beam plaster lies in its shade.
    if (plastered) colour *= mix(vec3(1.0), vec3(0.87, 0.83, 0.72), 0.8 * speck(on_face(world, normal) + 1.5 * worked.xy)) * (1.0 - 0.45 * smoothstep(-1.8, 0.0, on.y));
    float hewn = is_hewn() ? stroke(on.y, 0.30) : 0.0;
    colour *= 1.0 - 0.28 * hewn;
    // Where it has chipped it is dull as well, so of its edge a broken line is left, and a lamp breaks into short streaks.
    float unbroken = 1.0 - smoothstep(0.30, 0.65, worked.w);
    rubbed = worn * (1.0 - deep) * mix(1.0, unbroken, coarse);
    stands = (1.0 - deep) * mix(1.0, 0.15 + 2.4 * unbroken * smoothstep(0.02, 0.12, worked.z), coarse);
    whole = mix(1.0, (1.0 - 0.8 * bite) * mix(0.55, 1.1, dice_of_stone().y), step(0.001, OtherHue.w) * is_a_stone());
    rubbed *= min(whole, 1.0) * (plastered ? 0.0 : wooden ? 0.5 : 1.0);
    colour *= (wooden ? 1.0 + TimberHue : hue_of_stone()) * light_of_bricks(crown);
    float grey = dot(colour, vec3(0.3, 0.6, 0.1)), damp = sin(world.x * 0.13 + 1.7 * sin(world.y * 0.11 + world.z * 0.09)) * sin(world.y * 0.17 - world.z * 0.12 + 1.3 * sin(world.x * 0.08));
    float level = mix(smoothstep(-1.0, 1.0, on.y), 1.0 - smoothstep(-9.0, -3.0, on.y), Laid), grown = smoothstep(0.30, 0.65, 0.45 * damp + 0.40 * level + 0.45 * (1.0 - smoothstep(0.0, 2.6, gap)) + 0.35 * worked.w);
    grown *= Growth.a * (1.0 - 0.6 * deep) * (crown && OtherHue.w > 0.0 ? 0.4 : 1.0);  // On a top in the light of its room moss would be all that one sees.
    colour = mix(colour, Growth.rgb * (grey * (1.0 + 0.8 * worked.z)), grown);
    open *= 1.0 - 0.4 * deep;
    vec2 fall = worked.xy * (0.85 * rough * (1.0 - deep) * (1.0 - 0.5 * grown)) - vec2(0.5, 0.86) * (0.6 * hewn);
    // Nor is the edge beside a joint a line of another colour: it is round, and looks to its side. Where stones differ from each other their faces are flat up to there.
    float worn_wide = OtherHue.w > 0.0 ? 0.6 : 1.0;
    fall.x += (on.x < 0.5 ? -0.55 : 0.55) * (1.0 - smoothstep(0.5 * worn_wide, 1.5 * worn_wide, (0.5 - abs(on.x - 0.5)) * 16.0 - worked.w * 1.1 * coarse)) * (1.0 - deep);
    vec2 slope = normal.z < 0.75 ? slope_on(normal, fall) : vec2(fall.x, normal.y < 0.0 ? fall.y : -fall.y);
    normal = normalize(normal + vec3(0.0, 0.0, 0.8 * bite + 0.45 * coarse * rubbed));
    return slope;
}
)";
// The light of these rooms comes from above, and so does the dust in them. So the stone of a wall is lighter where it looks up than right beside that, and paler, and the
// more so the more of that gets there: high up, at 34 pixels, where the lip is, and on a ledge before nothing keeps it away. The game draws that as a line on every ledge,
// 1.4 times as bright as the stone below it, and as the palest one around the whole room, twice as bright.
constexpr const char* kFromAbove = R"(
uniform float Swept;  // so much of that dust is gone from the walls of a house in which somebody lives (wall_swept)
float of_height(float high) { high = clamp(high / 34.0, 0.0, 1.0); return high * high; }
// On a course that is so high above the floor and lies so open. Only the uppermost one of a wall has nothing over it (WallCourses).
float comes_there(float high, float open) { return max(of_height(high), smoothstep(0.62, 1.0, open)) * mix(0.6, 1.0, smoothstep(0.94, 1.0, open)); }
float dusted = 0.0;  // so much lighter it is
vec3 from_above(vec3 colour, float up, float comes) {
    float much = smoothstep(0.35, 0.85, up) * comes;
    dusted = 1.1 * much;
    return mix(colour, vec3(dot(colour, vec3(0.30, 0.59, 0.11))), 0.4 * much) * (1.0 + dusted);
}
// Right beside a lamp there is no room for that: all of it would be one pale band without a grain. There it is as light as this, a good half of the way from the stone below it,
// which `lit` is the light of, to the lightest that there is. `gain` is all that such a pale stone is lighter. An edge in the shade may be darker, and stays as it is.
float beside_lamps(vec3 lit, float gain) {
    float light = max(max(lit.r, max(lit.g, lit.b)), 0.01), most = max(gain, 1.0);
    return clamp((0.4 * light + 0.5) / light, 1.0, most) / most;
}
// Whether a paint is one of the box. For a camera behind the player the pictures of the game lie below that on the canvas (Atlas::around).
bool is_boxed(vec2 paint) { return abs(paint.y - PAINT_BOX - 4.0) < 4.0; }
// A body in the paint of that place is cut from it (own_paint), and is lighter where it looks up, too. It says so with 2.25, or with 1.5 beside what glows (StoreyMason::lit).
// With 1.75 it stands out into the light from the windows of a hall (open_paint).
vec3 own_stone(vec3 colour, vec2 paint, float up, float high) {
    float mark = mod(paint.x, 4.0), comes = (0.45 + 0.55 * of_height(high)) * (abs(mark - 1.75) < 0.12 ? 1.6 : 1.0);
    return is_boxed(paint) && abs(mark - 1.875) < 0.475 ? from_above(colour, up, comes) : colour;
}
// Right beside a flame a stone has so much of its light that it is the palest one of the wall, cream in the castle and white in the prison. Its corners say how much
// (column_by_light). That is light and no colour of the stone, so it comes after toned(), which takes from what is pale by itself.
vec3 beside_flames(vec3 colour, vec2 paint) {
    float mark = mod(paint.x, 4.0), much = clamp(1.25 * mark - 3.25, 0.0, 1.0);
    return is_boxed(paint) && abs(mark - 3.0) < 0.45 ? mix(colour, vec3(dot(colour, vec3(0.30, 0.59, 0.11))), 0.8 * much) * (1.0 + 1.5 * much) : colour;
}
)";
// Of all that the lighter qualities have the joints and the lighter edges.
constexpr const char* kStoneOfWallPlain = R"(
uniform float Rough;
uniform float Crag;
const float kLying = 1.12;
float rubbed = 0.0;  // how much it is what is left of the edge of a rough stone: there a lamp is seen in it
float worked_stone(bool crown) {
    vec4 on = on_stone(crown);
    float soft = 1.0;
    bool aside = !crown && is_a_brick() && abs(face.x) > abs(face.y);
    if (aside) {
        // At the side of a room one looks along the wall. There the joint between two rows is thinner than a pixel and would be a pattern of dots, so it is a soft shade.
        soft = 0.72 + 0.28 * smoothstep(0.0, 3.0, 4.0 - abs(on.y - 4.0));
        on.z = (0.5 - abs(on.x - 0.5)) * 16.0;
        on.w = max(on.z - 1.0, 0.0);
    }
    // Slow and uneven waves along a joint: what comes back at every pixel would look like the teeth of a saw.
    float chipped = 0.0;
    if (Rough > 0.0) {
#ifdef SMALL
        // On smooth stone the nicks are narrower than a pixel. One wave keeps the joints uneven.
        if (Rough < 0.5) chipped = Rough * (0.5 + 0.27 * sin(on.y * 0.9 + on.x * 13.0 + shade.y * 900.0));
        else
#endif
        chipped = (0.5 + 0.27 * sin(on.y * 0.9 + 1.6 * sin(on.y * 0.43 + shade.y * 500.0) + shade.y * 900.0) + 0.23 * sin(on.x * 13.0 + 1.6 * sin(on.x * 7.0) + shade.y * 1700.0)) * Rough;
    }
    float edge = 1.0 - smoothstep(0.2, 1.6, on.w), stone = 0.36 + 0.64 * smoothstep(-0.1, 0.5 + 0.4 * Rough, on.z - 0.8 * chipped - loose_there(on.x));
    // Only along its upper edge, or a rough stone would look like a cushion of silk.
    rubbed = !aside && Rough > 0.0 ? (1.0 - smoothstep(0.2, 1.1, abs(on.y))) * Rough * (1.0 - smoothstep(0.35, 0.60, chipped)) : 0.0;
    if (is_hewn()) stone *= 1.0 - 0.24 * stroke(on.y, 0.50);
    return stone * soft * (1.0 + 0.22 * mix(edge, rubbed, Rough)) * light_of_bricks(crown) * clamp(Crag, 1.0, crown ? kLying : 2.0);
}
)";

}  // namespace beyond
