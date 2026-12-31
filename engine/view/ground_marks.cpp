#include "view/ground_marks.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <iterator>

#include "view/ground_age.h"
#include "view/skin_painter.h"
#include "view/skin_texture.h"

namespace beyond {

namespace {

constexpr float kRound = 6.2831853f;
constexpr Paint kSoot = 0x17110f, kAsh = 0x9c938a, kRime = 0xc6e2fa, kNeedle = 0xeefaff;

float bright_of(const Paint& colour) { return 0.30f * colour.red + 0.59f * colour.green + 0.11f * colour.blue; }
uint8_t byte(float number) { return static_cast<uint8_t>(unit(number) * 255 + 0.5f); }
float roll(const GroundMark& mark, int number) { return static_cast<float>(chance(mark.seed, number, 811)); }

}  // namespace

GroundArea GroundArea::with(const GroundArea& other) const {
    if (!any()) return other;
    if (!other.any()) return *this;
    return {std::min(left, other.left), std::min(top, other.top), std::max(right, other.right), std::max(bottom, other.bottom)};
}

GroundArea GroundArea::within(int width, int height) const {
    return {std::clamp(left, 0, width), std::clamp(top, 0, height), std::clamp(right, 0, width), std::clamp(bottom, 0, height)};
}

// With a little more around it, where the light on its edges is another one.
GroundArea GroundMark::area() const {
    const float far = (kind == kPiece || kind == kPrint ? size + 2 : size * (kind == kStep ? 1.42f : 1.2f)) + 1;
    return {static_cast<int>(std::floor(x - far)), static_cast<int>(std::floor(y - far)), static_cast<int>(std::ceil(x + far)), static_cast<int>(std::ceil(y + far))};
}

// --- What lies there -------------------------------------------------------------------------------------------------

namespace {

// So many uneven numbers around a circle, and what lies between them. `at` counts from 0 to 1.
float around(int seed, int kind, int count, float at) {
    const float place = at * static_cast<float>(count);
    const int first = static_cast<int>(place) % count;
    const float part = soft_step(0, 1, place - std::floor(place));
    const auto own = [&](int number) { return static_cast<float>(chance(seed, number + 100 * kind, 812)); };
    return own(first) + (own((first + 1) % count) - own(first)) * part;
}

}  // namespace

// A blast throws its soot out, farther to some sides than to others, and in tongues that break up. Everything else has an edge that is only uneven.
void SootEdge::find(const GroundMark& mark) {
    for (int i = 0; i < kWays; i++) {
        const float at = static_cast<float>(i) / kWays, lobes = around(mark.seed, 0, 5, at), tongues = around(mark.seed, 1, 19, at), rays = around(mark.seed, 2, 47, at);
        torn[i] = mark.is_thrown ? 0.55f * tongues + 0.45f * rays : 0.3f + 0.4f * tongues;
        far[i] = mark.is_thrown ? 0.52f + 0.26f * lobes + 0.34f * tongues * (0.35f + 0.65f * rays) : 0.70f + 0.24f * lobes + 0.16f * tongues;
    }
}

void MarkPainter::take(const GroundMark& mark) {
    Laid& laid = laid_.emplace_back();
    laid.mark = &mark;
    laid.area = mark.area();
    laid.across = std::cos(mark.turn);
    laid.down = std::sin(mark.turn);
    if (mark.kind == GroundMark::kSoot || mark.kind == GroundMark::kFrost) laid.edge.find(mark);
    if (mark.kind == GroundMark::kFrost) grow(mark, laid);
    if (mark.kind != GroundMark::kCrumbs) return;
    laid.crumb_count = Crumb::count(mark.seed);
    for (int i = 0; i < laid.crumb_count; i++) laid.crumbs[i] = Crumb::of(mark.seed, i);
}

// Most of them lie near the middle, and only some are large enough to have a form.
Crumb Crumb::of(uint8_t seed, int number) {
    constexpr float kTurn = 2.4f, kFlat = 0.8f;  // One goes to another side than the last. They all fly to the north and the south, too, but less far.
    const auto roll = [&](int which) { return static_cast<float>(chance(seed, number + 32 * which, 813)); };
    const float way = kTurn * static_cast<float>(number) + 1.1f * roll(0) + static_cast<float>(seed), out = 0.14f + 0.84f * std::pow(roll(1), 0.7f);
    Crumb crumb;
    crumb.x = std::cos(way) * out;
    crumb.y = std::sin(way) * out * kFlat;
    crumb.size = 0.26f + 0.42f * roll(2) * roll(2);
    crumb.bright = 0.80f + 0.36f * roll(3);
    crumb.is_other = roll(4) < 0.2f;
    return crumb;
}

// A large flower in the middle, some around it whose arms reach out over the edge, and small ones between these.
void MarkPainter::grow(const GroundMark& mark, Laid& laid) {
    const int around_it = mark.size < 13 ? 4 : 5;
    laid.flower_count = 1 + 2 * around_it;
    for (int i = 0; i < laid.flower_count; i++) {
        IceFlower& flower = laid.flowers[i];
        const bool is_small = i > around_it;
        const float way = kRound * (static_cast<float>(i) + (is_small ? 0.5f : 0) + 0.45f * roll(mark, i + 30)) / static_cast<float>(around_it);
        const float out = i == 0 ? 0 : is_small ? 0.78f : 0.60f, turn = kRound * roll(mark, i + 60);
        flower.x = std::cos(way) * out * mark.size;
        flower.y = std::sin(way) * out * mark.size;
        flower.size = mark.size * (i == 0 ? 0.62f : (is_small ? 0.16f : 0.36f) + 0.14f * roll(mark, i + 45));
        flower.across = std::cos(turn);
        flower.down = std::sin(turn);
    }
}

// Its sixths look alike, so every place is turned and mirrored into the half of one along the first arm.
float IceFlower::depth_at(float right, float below, float line) const {
    constexpr float kSide = 0.5f, kUp = 0.8660254f;  // the sine and the cosine of a twelfth of a circle
    const float out = right - x, under = below - y, apart = 1.15f + 0.09f * size;
    if (out * out + under * under > size * size) return -1;
    float along = std::fabs(out * across + under * down), aside = std::fabs(under * across - out * down);
    if (const float over = aside * kUp - along * kSide; over > 0) {
        along += 2 * over * kSide;
        aside = std::fabs(aside - 2 * over * kUp);
    }
    const float arm = line * (1.15f - 0.75f * along / size) - aside;
    // The branch through here leaves the arm at this place, and is the shorter the farther out that is.
    const float leaves = along - aside * (kSide / kUp), number = std::max(std::floor(leaves / apart + 0.5f), 1.0f), run = aside / kUp;
    const float reach = 0.46f * (size - number * apart), branch = run < reach ? line * (0.85f - 0.5f * run / reach) - std::fabs(leaves - number * apart) * kUp : -1;
    return std::max(arm, branch);
}

namespace {

// What a stain looks like so far from its middle, on the way there.
struct Way {
    float right, below, far;           // in parts of its size
    float edge, torn;                  // of that way

    Way(const GroundMark& mark, const SootEdge& ends, float x, float y) : right((x - mark.x) / mark.size), below((y - mark.y) / mark.size) {
        far = std::sqrt(right * right + below * below);
        const float at = (std::atan2(below, right) * (1 / kRound) + 1) * SootEdge::kWays;
        const int first = static_cast<int>(at), one = first % SootEdge::kWays, next = (first + 1) % SootEdge::kWays;
        const float part = at - static_cast<float>(first);
        edge = ends.far[one] + (ends.far[next] - ends.far[one]) * part;
        torn = ends.torn[one] + (ends.torn[next] - ends.torn[one]) * part;
    }
};

// How it gets thinner on its way out: from its pale middle over the blackest ring to its edge, and in rays where it was thrown. `out` is that way, a little uneven.
float soot_on(const Way& way, float out, float thrown) {
    const float middle = 0.30f + 0.70f * soft_step(0.06f, 0.36f, out), thin = 1 - soft_step(way.edge * 0.32f, way.edge * 1.02f, out);
    return middle * thin * (1 + thrown * (1.5f * way.torn - 0.80f) * soft_step(0.28f, 0.75f, way.far));
}
float thrown_of(const GroundMark& mark) { return mark.is_thrown ? 1.0f : 0.35f; }

}  // namespace

float SootEdge::much_at(const GroundMark& mark, float x, float y) const {
    const Way way(mark, *this, x, y);
    return way.far > 1.2f ? 0 : unit(soot_on(way, way.far, thrown_of(mark))) * mark.much;
}

// In its middle the fire has burned or blown everything away, and some pale ash is left. Around that it is blackest, and the stones below are still to be
// seen: it takes their light away, has little of its own colour, and lies a little thicker in their joints. Farther out there are only specks. Where another
// fire was as well it only gets as black as one alone can make it: a floor is never as dark as a hole.
void MarkPainter::lay_soot(const Laid& laid, const GroundPlace& here, GroundTexel& texel) {
    constexpr float kTakes = 0.64f, kCovers = 0.36f;
    const GroundMark& mark = *laid.mark;
    const Way way(mark, laid.edge, here.at_x, here.at_y);
    if (way.far > 1.2f) return;
    const float grain = 0.70f * here.rough + 0.35f * here.fine, out = way.far + 0.05f * here.rough + 0.04f * here.wide, thrown = thrown_of(mark);
    const float deep = 1 - 0.24f * std::clamp(texel.high, -0.8f, 0.8f);
    const float specks = soft_step(0.25f, 1.0f, here.rough + 0.20f * here.wide) * (1 - soft_step(way.edge * 0.85f, way.edge * 1.25f, way.far)) * soft_step(0.3f, 0.6f, out) * 0.26f * thrown;
    const float own = unit(std::max(soot_on(way, out, thrown) * deep * (1 + 0.45f * grain), specks)) * mark.much, before = soot_;
    soot_ += own * (1 - before);
    const float much = soot_ - before;
    texel.darken((1 - kTakes * soot_) / (1 - kTakes * before));
    texel.cover(kSoot, kCovers * much);
    texel.gloss *= 1 - 0.85f * much;
    texel.metal *= 1 - 0.85f * much;
    const float ash = (1 - soft_step(0.03f, 0.34f, out)) * unit(0.70f + 0.7f * grain) * mark.much;
    texel.cover(kAsh, 0.34f * ash);
    texel.gloss *= 1 - 0.7f * ash;
}

namespace {

// The sole of a boot: its ball, and the heel behind that. 1 is its edge
float far_from_sole(const GroundMark& mark, float across, float down, const GroundPlace& here) {
    const float right = (here.at_x - mark.x) / mark.size, below = (here.at_y - mark.y) / mark.size, along = right * across + below * down, aside = below * across - right * down;
    if (std::max(std::fabs(along), std::fabs(aside)) > 1.6f) return 9;
    const auto far_from = [&](float middle, float length, float width) { return std::sqrt(square((along - middle) / length) + square(aside / width)); };
    return std::min(far_from(0.33f, 0.68f, 0.50f), far_from(-0.60f, 0.42f, 0.42f)) + 0.08f * here.rough;
}

// Water makes stone darker, and it shines.
void make_wet(GroundTexel& texel, float wet, float takes) {
    texel.darken(1 - takes * wet);
    texel.gloss += (0.90f - texel.gloss) * 0.9f * wet;
}

}  // namespace

// Where he treads the dust is gone: the film that lies on everything (ground_age.h), what fills the hollows, and with it the depth of what is carved there.
// All of that comes back. What is left is trodden into the stone, which gets darker by it, and some of it lies around the edge. Where many steps lie over
// each other the first one took it, and there is no more. On a floor that is dusty all over a step is the one clean place: there the stone has a clearer
// colour than anywhere else, is hardly darker, or it would be wet, and has a thin pale edge, also where one saw hardly any dust before. Otherwise his way
// would end there.
void MarkPainter::lay_step(const Laid& laid, const GroundPlace& here, GroundTexel& texel) {
    struct Leaves {
        float darker, least_dark, clearer, rim, least_rim, pale;
    };
    constexpr Leaves kDirt{0.36f, 0, 0, 0.60f, 0, 1.25f}, kClean{0.18f, 0.10f, 0.50f, 0.90f, 0.25f, 1.35f};
    const GroundStyle::Dust& kind = laid.mark->dust;
    const Leaves& leaves = kind.open > 0 ? kClean : kDirt;
    const Paint& dust = kind.colour;
    const float far = far_from_sole(*laid.mark, laid.across, laid.down, here), film = film_of(laid.mark->much);
    const float sole = 1 - soft_step(0.86f, 1.04f, far), edge = (1 - soft_step(1.08f, 1.42f, far)) * (1 - sole);
    if (sole <= 0 && edge <= 0) return;
    if (trodden_ <= 0) dusty_ = {texel.red, texel.green, texel.blue}, level_ = texel.high;
    if (sole > trodden_) {
        const float deep = level_ / (1 - kind.dry * film), veil = kind.veil * film * bare_hollow(deep, kind.dry), clear = sole * veil / (1 - veil);
        const float more = sole * film / (1 - film), light = dusty_.light() / dust.light(), dark = 1 - std::clamp(leaves.darker * 2.4f * film, leaves.least_dark, leaves.darker) * sole;
        const auto without = [&](float mixed, float own) {
            const float stone = mixed + (mixed - own * light) * more;
            return unit((stone + (stone - own) * clear) * dark);
        };
        const Paint stone{without(dusty_.red, dust.red), without(dusty_.green, dust.green), without(dusty_.blue, dust.blue)};
        const auto clearer = [&, grey = stone.light()](float own) { return unit(own + (own - grey) * leaves.clearer * sole); };
        texel.red = clearer(stone.red), texel.green = clearer(stone.green), texel.blue = clearer(stone.blue);
        texel.high += (deep - level_ - 0.16f * film) * (sole - trodden_);
        trodden_ = sole;
    }
    texel.cover(lighter(dust, leaves.pale), leaves.rim * std::max(film, leaves.least_rim) * edge * (1 - trodden_));
    texel.high += 0.14f * film * edge * (1 - trodden_);
}

void MarkPainter::lay_print(const Laid& laid, const GroundPlace& here, GroundTexel& texel) const {
    make_wet(texel, (1 - soft_step(0.70f, 1.10f, far_from_sole(*laid.mark, laid.across, laid.down, here))) * laid.mark->much, 0.33f);
}

// A thin white skin, and flowers of ice in it that reach over its edge. It shrinks, and where it was the stone is wet and shines, until that has dried from
// its edge.
void MarkPainter::lay_frost(const Laid& laid, const GroundPlace& here, GroundTexel& texel) const {
    const GroundMark& mark = *laid.mark;
    const Way way(mark, laid.edge, here.at_x, here.at_y);
    if (way.far > 1.2f) return;
    const float left = 1 - unit(mark.melted), dry = unit(mark.melted - 1), uneven = 0.05f * here.rough + 0.05f * here.wide;
    const float reach = way.edge * (0.10f + 0.90f * left), wide = way.edge * (1.02f - 0.75f * dry), here_far = way.far + uneven;
    const float there = mark.much * std::min(left * 4, 1.0f);
    const float skin = left > 0 ? (1 - soft_step(reach * 0.74f, reach * 0.98f, here_far)) * there : 0;
    float deep = -1;
    const float line = 0.22f + 0.10f * left, right = here.at_x - mark.x, below = here.at_y - mark.y;
    if (left > 0) {
        for (int i = 0; i < laid.flower_count; i++) deep = std::max(deep, laid.flowers[i].depth_at(right, below, line));
    }
    const float flower = soft_step(-0.10f, 0.16f, deep) * (1 - soft_step(reach * 1.02f, reach * 1.22f, way.far)) * there;
    const float wet = (1 - soft_step(wide * 0.80f, wide, here_far)) * std::min(mark.melted * 3, 1.0f) * (1 - dry * dry) * mark.much * (1 - std::max(skin, flower));
    make_wet(texel, wet, 0.27f);
    if (skin <= 0 && flower <= 0) return;
    texel.cover(kRime, skin * unit(0.36f + 0.11f * here.rough + 0.07f * here.fine));
    texel.cover(kNeedle, flower * 0.58f);
    texel.gloss += (0.55f - texel.gloss) * std::max(skin, flower);
    texel.high += 0.07f * flower;
}

// Some stalks that were cut off, on bare earth
void MarkPainter::lay_stubble(const Laid& laid, const GroundPlace& here, GroundTexel& texel) const {
    constexpr int kStalks = 9;
    const GroundMark& mark = *laid.mark;
    const float right = here.at_x - mark.x, below = here.at_y - mark.y, far = std::sqrt(right * right + below * below * 1.7f) / mark.size;
    if (far > 1.15f) return;
    texel.darken(1 - 0.30f * mark.much * (1 - soft_step(0.35f, 1.0f, far + 0.16f * here.rough)));
    for (int i = 0; i < kStalks; i++) {
        const float way = kRound * (static_cast<float>(i) + 0.7f * roll(mark, i)) / kStalks, out = 0.72f * mark.size * std::sqrt(roll(mark, i + 10)), size = 1.1f + 0.8f * roll(mark, i + 20);
        const float x = right - std::cos(way) * out, y = below - std::sin(way) * out * 0.75f, lean = 0.5f * std::cos(way);
        // From its foot it goes up in the picture, and leans away from the middle.
        const float along = unit(-y / size), aside = std::fabs(x - lean * along * size), from_end = std::max(std::max(y, -y - size), 0.0f);
        const float in = 1 - std::sqrt(square(aside) + square(from_end)) / 0.46f;
        if (in <= -1) continue;
        if (in <= 0) {
            texel.darken(1 - 0.20f * mark.much * (1 + in));
            continue;
        }
        const float shown = soft_step(0, 0.5f, in) * mark.much;
        texel.cover(mixed(mark.colour, mark.other, unit(along * 1.2f - 0.1f)), 0.92f * shown);
        texel.high += 0.45f * along * shown;
        texel.gloss *= 1 - 0.8f * shown;
    }
}

// Bits of clay, with corners, a side in the light, which comes from the top left, and a shadow on the other
void MarkPainter::lay_crumbs(const Laid& laid, const GroundPlace& here, GroundTexel& texel) const {
    constexpr float kShade = 0.34f, kSoft = 0.17f;  // so far away its shadow lies, and so soft its edge is, in pixels
    constexpr float kFuller = 1.35f;                // The picture has one colour for a pixel. One crumb is smaller, so its own is made stronger.
    const GroundMark& mark = *laid.mark;
    for (int i = 0; i < laid.crumb_count; i++) {
        const Crumb& crumb = laid.crumbs[i];
        const float right = here.at_x - mark.x - crumb.x * mark.size, below = here.at_y - mark.y - crumb.y * mark.size;
        if (std::max(std::fabs(right), std::fabs(below)) > crumb.size + 1) continue;
        // Between a square and one that stands on its tip, turned another way each time
        const float lean = 0.7f * (roll(mark, i + 90) - 0.5f);
        const auto in = [&](float x, float y) {
            const float along = std::fabs(x + lean * y), aside = std::fabs(y - lean * x);
            return crumb.size - std::max(std::max(along, aside), (along + aside) * 0.74f);
        };
        texel.darken(1 - 0.42f * mark.much * soft_step(-0.30f, 0.20f, in(right - kShade, below - kShade)));
        const float shown = soft_step(-kSoft, kSoft, in(right, below)) * mark.much;
        if (shown <= 0) continue;
        // It is broken, not round: one face of it is turned to the light, and the other one away.
        const float bright = crumb.bright * (right + (1 + lean) * below < 0.15f * crumb.size ? 1.08f : 0.74f), grey = bright_of(crumb.is_other ? mark.other : mark.colour);
        const Paint& colour = crumb.is_other ? mark.other : mark.colour;
        const auto full = [&](float part) { return std::max(grey + (part - grey) * kFuller, 0.0f) * bright; };
        texel.cover({full(colour.red), full(colour.green), full(colour.blue)}, 0.96f * shown);
        texel.high += 0.26f * crumb.size * shown;
        texel.gloss += (0.04f - texel.gloss) * shown;
        texel.metal *= 1 - shown;
    }
}

namespace {

// What a piece looks like at a place of its own, along it and across, in parts of its size.
struct PieceLook {
    float in = -9;                     // how deep that is within it, in pixels. Below 0 it is outside.
    float bright = 1, high = 0.4f, gloss = 0.1f, metal = 0;
    bool is_other = false;             // it has the other colour there

    PieceLook(const GroundMark& mark, float along, float aside, float fine) {
        const float size = mark.size, far = std::fabs(aside);
        switch (mark.what) {
            case GroundMark::kPlate:
            case GroundMark::kChip: {
                constexpr int kSides = 5;
                in = 4;
                for (int i = 0; i < kSides; i++) {
                    const float way = kRound * (static_cast<float>(i) + 0.55f * roll(mark, i)) / kSides;
                    in = std::min(in, 0.62f + 0.30f * roll(mark, i + 5) - std::cos(way) * along - std::sin(way) * aside * 1.25f);
                }
                in *= size;
                const bool is_plate = mark.what == GroundMark::kPlate;
                // It is bent, and has a band of its glaze.
                is_other = is_plate && std::fabs(aside + 0.25f * along * along - 0.35f + 0.5f * roll(mark, 12)) < 0.20f;
                bright = is_plate ? 1 - 0.16f * aside : 1 + 0.12f * fine;
                high = is_plate ? 0.55f : 0.80f * std::sqrt(unit(in / size * 1.6f));
                gloss = is_plate ? 0.42f : 0.08f;
                break;
            }
            case GroundMark::kLeaf: {
                const float wide = 0.50f * std::max(1 - along * along * (0.85f + 0.15f * along), 0.0f), bent = aside - 0.22f * (roll(mark, 1) - 0.5f) * (1 - along * along);
                in = std::min(wide - std::fabs(bent), 1 - std::fabs(along)) * size;
                bright = (bent < 0 ? 1.10f : 0.86f) * (1 - 0.25f * bell(bent / 0.07f));
                high = 0.30f, gloss = 0.14f;
                break;
            }
            case GroundMark::kStick:
                in = std::min(0.40f - far * size, (1 - std::fabs(along)) * size);
                bright = 1 + 0.06f * fine;
                break;
            case GroundMark::kPoint: {
                // The iron is a small cross at the end of its shaft.
                constexpr float kIron = 0.40f;
                const float head = std::min((1 - along) * size * 0.75f, (along - kIron) * size + 0.2f) - far * size * 0.55f;
                is_other = head > 0;
                in = std::max(head, std::min(0.40f - far * size, std::min(along + 1, 0.9f - along) * size));
                high = 0.5f, gloss = is_other ? 0.65f : 0.1f, metal = is_other ? 0.8f : 0;
                break;
            }
            case GroundMark::kFeathers: {
                constexpr float kBegins = -0.05f;  // of the vanes, which are longer at their edges
                const float vane = far * size, shaft = std::min(0.38f - vane, std::min(along + 1, 0.75f - along) * size);
                in = std::max(shaft, std::min(1.30f - vane, std::min(along - kBegins - 0.10f * far, 0.72f + 0.30f * far - along) * size));
                is_other = shaft > 0;
                bright = is_other ? 1 : 1 - 0.20f * static_cast<float>(static_cast<int>((along + 1 + 0.4f * far) * 5) % 2);
                high = 0.35f;
                break;
            }
        }
    }
};

}  // namespace

// They lie flat and are small, and have the colour of what they were broken from: nothing to pick up. What tells them from a crack is that they have a side
// towards the light and one away from it, and a shadow only there.
void MarkPainter::lay_piece(const Laid& laid, const GroundPlace& here, GroundTexel& texel) const {
    constexpr float kAside = 0.34f;    // of the light, which comes from the top left
    const GroundMark& mark = *laid.mark;
    const float right = here.at_x - mark.x, below = here.at_y - mark.y;
    if (std::max(std::fabs(right), std::fabs(below)) > mark.size * 1.2f + 1.5f) return;
    const auto look = [&](float x, float y) { return PieceLook(mark, (x * laid.across + y * laid.down) / mark.size, (y * laid.across - x * laid.down) / mark.size, here.fine); };
    const PieceLook own = look(right, below), nearer = look(right - kAside, below - kAside), farther = look(right + kAside, below + kAside);
    const float shown = soft_step(-0.12f, 0.24f, own.in) * mark.much, shade = soft_step(-0.55f, 0.25f, look(right - 0.62f, below - 0.62f).in) * mark.much;
    texel.darken((1 - 0.46f * shade) * (1 - 0.16f * mark.much * soft_step(-0.9f, 0, own.in)));
    if (shown <= 0) return;
    const float lit = std::clamp((farther.in - nearer.in) * 1.1f, -1.0f, 1.0f) * (1 - soft_step(0.3f, 1.0f, own.in)), bright = own.bright * (1 + (lit > 0 ? 0.30f : 0.34f) * lit);
    const Paint& colour = own.is_other ? mark.other : mark.colour;
    texel.cover({colour.red * bright, colour.green * bright, colour.blue * bright}, 0.96f * shown);
    texel.high += own.high * shown;
    texel.gloss += (own.gloss - texel.gloss) * shown;
    texel.metal += (own.metal - texel.metal) * shown;
}

void MarkPainter::lay(const Laid& laid, const GroundPlace& here, GroundTexel& texel) {
    switch (laid.mark->kind) {
        case GroundMark::kStep: return lay_step(laid, here, texel);
        case GroundMark::kSoot: return lay_soot(laid, here, texel);
        case GroundMark::kPrint: return lay_print(laid, here, texel);
        case GroundMark::kFrost: return lay_frost(laid, here, texel);
        case GroundMark::kStubble: return lay_stubble(laid, here, texel);
        case GroundMark::kCrumbs: return lay_crumbs(laid, here, texel);
        case GroundMark::kPiece: return lay_piece(laid, here, texel);
    }
}

// --- On the ground that is there -------------------------------------------------------------------------------------

void MarkPainter::begin(const GroundArea& area, int fine, bool is_small, Result& to) const {
    const size_t pixels = static_cast<size_t>(area.width()) * static_cast<size_t>(area.height()), texels = pixels * static_cast<size_t>(fine * fine);
    to.area = area;
    to.picture.resize(pixels * 4);
    to.skin.resize(is_small ? 0 : texels * 4);
    to.small.resize(is_small ? texels : 0);
}

void MarkPainter::read(const Pixels& picture, int left, int top, int width, int height) {
    const size_t all = static_cast<size_t>(width) * static_cast<size_t>(height);
    before_.resize(all);
    is_there_.resize(all);
    is_changed_.assign(all, 0);
    for (int y = 0; y < height; y++) {
        const uint8_t* from = &picture.rgba[(static_cast<size_t>(top + y) * static_cast<size_t>(picture.width) + static_cast<size_t>(left)) * 4];
        for (int x = 0; x < width; x++, from += 4) {
            const size_t at = static_cast<size_t>(y * width + x);
            before_[at] = {static_cast<float>(from[0]) * (1 / 255.0f), static_cast<float>(from[1]) * (1 / 255.0f), static_cast<float>(from[2]) * (1 / 255.0f)};
            is_there_[at] = from[3] < 255;
        }
    }
    sums_ = before_;
}

void MarkPainter::paint(const Pixels& picture, const GroundSkin& skin, const std::vector<GroundMark>& marks, int first, int last, Result& to) {
    const int fine = skin.width / picture.width;
    const bool is_small = !skin.small.empty();
    const float part = 1 / static_cast<float>(fine * fine), high = static_cast<float>(fine) / 2.2f / GroundPainter::kBump;
    const GroundArea rows{to.area.left, to.area.top + first, to.area.right, to.area.top + last};
    // The neighbours of every pixel say how bright its texels have to be, so one more is painted on each side, and for these two more are read.
    const GroundArea painted = GroundArea{rows.left - 1, rows.top - 1, rows.right + 1, rows.bottom + 1}.within(picture.width, picture.height);
    const GroundArea known = GroundArea{painted.left - 1, painted.top - 1, painted.right + 1, painted.bottom + 1}.within(picture.width, picture.height);
    if (!rows.any()) return;
    laid_.clear();
    for (const GroundMark& mark : marks) {
        if (mark.much > 0 && mark.area().meets(painted)) take(mark);
    }
    const int width = known.width(), texels = painted.width() * fine;
    read(picture, known.left, known.top, width, known.height());
    const size_t all = static_cast<size_t>(texels) * static_cast<size_t>(painted.height() * fine);
    more_.assign(all, 1);
    if (is_small) high_.assign(all, 0);
    else bytes_.resize(all * 3);
    const auto pixel_at = [&](int x, int y) { return static_cast<size_t>((y - known.top) * width + x - known.left); };
    const auto texel_at = [&](int x, int y) { return static_cast<size_t>((y - painted.top * fine) * texels + x - painted.left * fine); };
    // A colour of the picture between the middles of its pixels, as everybody reads it
    const auto read_at = [&](const std::vector<Paint>& colours, int column, int row, int right, int below) {
        const float across = (static_cast<float>(right) + 0.5f) / static_cast<float>(fine) - 0.5f, down = (static_cast<float>(below) + 0.5f) / static_cast<float>(fine) - 0.5f;
        const size_t own = pixel_at(column, row);
        const auto beside = [&](int x, int y) {
            const size_t at = x < known.left || y < known.top || x >= known.right || y >= known.bottom ? own : pixel_at(x, y);
            return colours[is_there_[at] ? at : own];
        };
        if (std::fabs(across) < 0.01f && std::fabs(down) < 0.01f) return colours[own];
        const int next_column = column + (across < 0 ? -1 : 1), next_row = row + (down < 0 ? -1 : 1);
        const Paint upper = mixed(colours[own], beside(next_column, row), std::fabs(across)), lower = mixed(beside(column, next_row), beside(next_column, next_row), std::fabs(across));
        return mixed(upper, lower, std::fabs(down));
    };

    for (int row = painted.top; row < painted.bottom; row++) {
        for (int column = painted.left; column < painted.right; column++) {
            const size_t pixel = pixel_at(column, row);
            const GroundArea own{column, row, column + 1, row + 1};
            if (!is_there_[pixel] || std::none_of(laid_.begin(), laid_.end(), [&](const Laid& laid) { return laid.area.meets(own); })) continue;
            Paint sum;
            for (int i = 0; i < fine * fine; i++) {
                GroundPlace here;
                here.column = column, here.row = row, here.right = i % fine, here.below = i / fine;
                here.x = column * fine + here.right, here.y = row * fine + here.below;
                here.at_x = (static_cast<float>(here.x) + 0.5f) / static_cast<float>(fine), here.at_y = (static_cast<float>(here.y) + 0.5f) / static_cast<float>(fine);
                here.wide = *grit_.row(Grit::kWide, here.x, here.y), here.rough = *grit_.row(Grit::kRough, here.x, here.y), here.fine = *grit_.row(Grit::kFine, here.x, here.y);
                const uint32_t drawn = skin.texel(here.x, here.y);
                const float red = static_cast<float>(drawn & 255) / 255, green = static_cast<float>(drawn >> 8 & 255) / 255;
                const Paint colour = read_at(before_, column, row, here.right, here.below);
                GroundTexel texel;
                texel.paint(colour, static_cast<float>(drawn >> 24) / 128);
                texel.high = (static_cast<float>(drawn >> 16 & 255) / 255 - 0.5f) / high;
                texel.gloss = std::max((red - 0.6f) / 0.4f, 0.0f), texel.metal = std::max((green - 0.6f) / 0.4f, 0.0f);
                const GroundTexel was = texel;
                // A floor that moves would carry it away.
                soot_ = trodden_ = 0;
                if (is_small || red > 0.4f) {
                    for (const Laid& laid : laid_) {
                        if (laid.area.meets(own)) lay(laid, here, texel);
                    }
                }
                const Paint now{unit(texel.red), unit(texel.green), unit(texel.blue)}, old{was.red, was.green, was.blue};
                sum.red += now.red * part, sum.green += now.green * part, sum.blue += now.blue * part;
                const size_t at = texel_at(here.x, here.y);
                more_[at] = bright_of(now) / std::max(bright_of(old), 0.004f);
                if (is_small) high_[at] = texel.high - was.high;
                else {
                    // What is loose stays loose, and what glows goes on, unless something else lies there.
                    bytes_[at * 3] = texel.gloss == was.gloss ? static_cast<uint8_t>(drawn & 255) : byte(0.6f + 0.4f * unit(texel.gloss));
                    bytes_[at * 3 + 1] = texel.metal == was.metal ? static_cast<uint8_t>(drawn >> 8 & 255) : byte(0.6f + 0.4f * unit(texel.metal));
                    bytes_[at * 3 + 2] = texel.high == was.high ? static_cast<uint8_t>(drawn >> 16 & 255) : byte(0.5f + texel.high * high);
                }
                if (texel.red != was.red || texel.green != was.green || texel.blue != was.blue || texel.gloss != was.gloss || texel.high != was.high) is_changed_[pixel] = 1;
            }
            if (is_changed_[pixel]) sums_[pixel] = sum;
        }
    }

    const float steep = 0.15f * static_cast<float>(fine);
    const auto is_near_change = [&](int column, int row) {
        for (int y = std::max(row - 1, painted.top); y <= std::min(row + 1, painted.bottom - 1); y++) {
            for (int x = std::max(column - 1, painted.left); x <= std::min(column + 1, painted.right - 1); x++) {
                if (is_changed_[pixel_at(x, y)]) return true;
            }
        }
        return false;
    };
    // How much light from the top left there is on what the marks have raised, in the lighter qualities.
    const auto light_at = [&](int x, int y) {
        const auto high_at = [&](int right, int below) {
            return high_[texel_at(std::clamp(x + right, painted.left * fine, painted.right * fine - 1), std::clamp(y + below, painted.top * fine, painted.bottom * fine - 1))];
        };
        return 1 + std::clamp(steep * (high_at(1, 0) - high_at(-1, 0) + high_at(0, 1) - high_at(0, -1)), -0.26f, 0.20f);
    };
    for (int row = rows.top; row < rows.bottom; row++) {
        for (int column = rows.left; column < rows.right; column++) {
            const size_t pixel = pixel_at(column, row), place = static_cast<size_t>((row - to.area.top) * to.area.width() + column - to.area.left);
            const uint8_t* const drawn = &picture.rgba[(static_cast<size_t>(row) * static_cast<size_t>(picture.width) + static_cast<size_t>(column)) * 4];
            uint8_t* const shown = &to.picture[place * 4];
            const Paint& now = sums_[pixel];
            const bool is_changed = is_changed_[pixel] != 0;
            shown[0] = is_changed ? byte(now.red) : drawn[0], shown[1] = is_changed ? byte(now.green) : drawn[1], shown[2] = is_changed ? byte(now.blue) : drawn[2];
            shown[3] = static_cast<uint8_t>(255 - drawn[3]);
            const bool is_near = is_there_[pixel] && is_near_change(column, row);
            for (int i = 0; i < fine * fine; i++) {
                const int x = column * fine + i % fine, y = row * fine + i / fine;
                const size_t from = static_cast<size_t>(y) * static_cast<size_t>(skin.width) + static_cast<size_t>(x);
                const size_t target = static_cast<size_t>(y - to.area.top * fine) * static_cast<size_t>(to.area.width() * fine) + static_cast<size_t>(x - to.area.left * fine);
                float more = 1;
                if (is_near) {
                    const float old = bright_of(read_at(before_, column, row, i % fine, i / fine)), next = bright_of(read_at(sums_, column, row, i % fine, i / fine));
                    more = more_[texel_at(x, y)] * std::max(old, 0.004f) / std::max(next, 0.004f) * (is_small ? light_at(x, y) : 1);
                }
                if (is_small) {
                    const uint32_t bright = is_near ? static_cast<uint32_t>(std::clamp(static_cast<float>(wide_texel(skin.small[from]) >> 24) * more, 0.0f, 255.0f) + 0.5f) : 0;
                    to.small[target] = is_near ? small_texel((SkinPainter::kLevel & 0xffffff) | std::min<uint32_t>(bright, 255u) << 24) : skin.small[from];
                    continue;
                }
                uint8_t* const texel = &to.skin[target * 4];
                std::memcpy(texel, &skin.rgba[from * 4], 4);
                if (is_changed) std::memcpy(texel, &bytes_[texel_at(x, y) * 3], 3);
                if (is_near) texel[3] = static_cast<uint8_t>(std::min(static_cast<float>(texel[3]) * more, 255.0f) + 0.5f);
            }
        }
    }
}

}  // namespace beyond
