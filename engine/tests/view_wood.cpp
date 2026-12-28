// The wood of trees and tubs (view/wood.h): roots, trunks, posts, and how their bark lies on them.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "system_checks.h"
#include "view/bark_picture.h"
#include "view/plant_shaders.h"
#include "view/plants.h"
#include "view/vector.h"
#include "view/wood.h"
#include "view/wood_maker.h"
#include "view/wood_plans.h"
#include "view/wood_shaders.h"
#include "view/wood_stock.h"

using namespace beyond;

namespace {

constexpr double kPi = 3.14159265358979;
constexpr PlantSight kAbove{}, kBelow{0.256, 0.967}, kAround{kAbove.cosine, kAbove.sine, true};  // the game's camera, about that of the title, and one that goes around them
constexpr PlantSight kCoarse{kAbove.cosine, kAbove.sine, true, true};                             // the last one in the lighter qualities

bool is_near(double a, double b, double far) { return std::fabs(a - b) <= far; }

// Takes a corner apart in the same way as the shader (kWoodCorner).
struct Unpacked {
    double around, way, moss, there, high, fold, folded, light;
    int kind;
    Vector normal, along;
};
Unpacked unpack(const Corner& corner) {
    const auto take = [](double& from, int most) {
        const double rest = std::floor(from / most), part = from - rest * most;
        from = rest;
        return part;
    };
    Unpacked found{};
    double numbers = static_cast<double>(corner.u);
    found.around = take(numbers, 1024) * 0.125;
    found.way = take(numbers, 1024) * 0.125;
    found.moss = numbers / 15;
    numbers = static_cast<double>(corner.v);
    const double turn = take(numbers, 128) * kPi / 64;
    found.kind = static_cast<int>(take(numbers, 8));
    found.there = take(numbers, 8) / 7;
    found.high = take(numbers, 16) * 0.25;
    found.fold = (take(numbers, 16) / 7 - 1) * 1.6;
    found.folded = numbers / 7;
    found.light = (corner.colour >> 16 & 0xff) / 255.0;
    Vector& normal = found.normal = {((corner.colour & 0xff) - 128.0) / 127, ((corner.colour >> 8 & 0xff) - 128.0) / 127, 0};
    normal.z = std::sqrt(std::max(1 - normal.x * normal.x - normal.y * normal.y, 0.0));
    if (found.kind == 7) found.kind = 0, normal.z = -normal.z;
    const double part = 1 / std::max(1 + normal.z, 0.001), both = -normal.x * normal.y * part;
    found.along = Vector{1 - normal.x * normal.x * part, both, -normal.x} * std::cos(turn) + Vector{both, 1 - normal.y * normal.y * part, -normal.y} * std::sin(turn);
    return found;
}
Vector place_of(const Corner& corner) { return {static_cast<double>(corner.x), static_cast<double>(corner.y), static_cast<double>(corner.z)}; }
bool is_bark(const Corner& corner) { return is_wood(corner) && kind_of_wood(corner) == WoodKind::kBark; }

WoodCorner some_corner() {
    WoodCorner corner;
    corner.at = {3, 4, 5};
    corner.normal = unit({0.3, 0.5, 0.7});
    corner.along = unit(cross(corner.normal, {0.2, -1, 0.4}));
    corner.light = 0.4;
    corner.around = 41.5;
    corner.way = 77.25;
    corner.moss = 0.6;
    corner.high = 2.5;
    corner.fold = -0.7;
    corner.folded = 0.43;
    corner.there = 0.8;
    corner.kind = WoodKind::kBark;
    return corner;
}

void test_packing() {
    const WoodCorner corner = some_corner();
    const Corner packed = corner.packed();
    const Unpacked found = unpack(packed);
    check(is_wood(packed) && kind_of_wood(packed) == WoodKind::kBark && found.kind == 0, "wood is known as such");
    check(is_near(found.around, 41.5, 0.07) && is_near(found.way, 77.25, 0.07), "its place on the bark comes out as it went in");
    check(is_near(found.moss, 0.6, 0.04) && is_near(found.high, 2.5, 0.13) && is_near(found.fold, -0.7, 0.13) && is_near(found.folded, 0.43, 0.08) && is_near(found.there, 0.8, 0.08) &&
              is_near(found.light, 0.4, 0.01),
          "and all else almost");
    check(length(found.normal - corner.normal) < 0.03 && length(found.along - corner.along) < 0.06, "so do its ways");
    check(packed.u < 1 << 24 && packed.v < 1 << 24, "a float holds them exactly");
    WoodCorner below = corner;
    below.normal = unit({0.3, 0.5, -0.7});
    below.along = unit(cross(below.normal, {0.2, -1, 0.4}));
    const Unpacked under = unpack(below.packed());
    check(length(under.normal - below.normal) < 0.03 && length(under.along - below.along) < 0.06 && kind_of_wood(below.packed()) == WoodKind::kBark, "what faces the ground says so");
    WoodCorner tall = corner;
    tall.high = 30;
    const double open = unpack(tall.packed()).high;
    tall.is_closed = true;
    check(open <= 3.5 && unpack(tall.packed()).high > 3.7, "the shader knows a tall trunk that nothing may shine through");
    WoodCorner knot = corner;
    knot.is_knot = true;
    const Corner first = knot.packed();
    Corner mirrored = first;
    mirror_wood(mirrored);
    check(corner.fold < 1.65 && found.fold < 1.65 && unpack(first).fold > 1.75, "and a knot");
    check(is_near(unpack(mirrored).around + unpack(first).around, 2 * WoodCorner::kHeart, 0.2) && is_near(unpack(mirrored).way, unpack(first).way, 0.01), "which turns around its middle");
    check(part_of(packed) == PlantPart::kStem && high_of(packed) == 0, "whoever only knows plants takes it for a stem that stands still");
}

// The shaders know each kind by its number. What only throws shadows is the last of them, and all others are drawn.
void test_kinds() {
    const std::string before_last = std::to_string(static_cast<int>(WoodKind::kPlain) - 1);
    const std::string drawn = "if (on.z > 0.95 && on.z < 1." + before_last + "5) {";
    check(std::strstr(kPlantVertex, ("if (wooden.x > " + before_last + ".5) at = vec3(0.0);").c_str()) != nullptr, "what only throws shadows is not in the picture");
    check(std::strstr(kPlantFullMain, drawn.c_str()) != nullptr && std::strstr(kPlantPlainMain, drawn.c_str()) != nullptr, "and all other wood is");
}

void test_moving() {
    const WoodCorner corner = some_corner();
    const Corner packed = corner.packed();
    Corner twice = packed;
    twice.colour = (twice.colour & ~0xffu) | (256 - (twice.colour & 0xff));
    mirror_wood(twice);
    const Unpacked before = unpack(packed), mirrored = unpack(twice);
    check(is_near(mirrored.along.x, -before.along.x, 0.05) && is_near(mirrored.along.y, before.along.y, 0.05) && is_near(mirrored.along.z, before.along.z, 0.05), "turned around, its furrows go the other way");
    check(is_near(mirrored.way, before.way, 0.01) && is_near(mirrored.around + before.around, 64, 0.01), "along the same bark");
    twice.colour = (twice.colour & ~0xffu) | (256 - (twice.colour & 0xff));
    mirror_wood(twice);
    check(twice.u == packed.u && twice.v == packed.v, "and twice is as before");
    std::vector<Corner> plant{packed};
    turn_plant(plant, 0, 90);
    const Vector turned = unpack(plant[0]).along;
    check(is_near(std::fabs(turned.x), std::fabs(before.along.y), 0.06) && is_near(std::fabs(turned.y), std::fabs(before.along.x), 0.06) && is_near(turned.z, before.along.z, 0.06), "a turn takes the way of the furrows with it");
    Corner stretched = packed;
    stretch_wood(stretched, 1.5, 0.5);
    check(is_near(unpack(stretched).around, before.around * 1.5, 0.1) && is_near(unpack(stretched).way, before.way * 0.5, 0.1), "what is made wider and lower has more bark around and less along it");
    bool fits = true;
    for (int number = 0; number < 200; number++) {
        Corner numbered = packed;
        number_wood(numbered, number, false);
        Corner tall = packed;
        number_wood(tall, number, true);
        const Unpacked found = unpack(numbered);
        fits = fits && found.moss == before.moss && is_near(found.around - before.around, number * 37 % 64, 0.01) && is_near(found.way - before.way, number * 23 % 32, 0.01) && unpack(tall).around == found.around && unpack(tall).way == before.way;
    }
    check(fits, "the bark of every tree begins somewhere else, that of a tall one only around it, and nothing else changes");
}

// --- Trees -----------------------------------------------------------------------------------------------------------

std::string name_of(int variant, const PlantSight& sight) { return "tree " + std::to_string(variant) + (sight.coarse ? " from all sides in few quads" : sight.around ? " from all sides" : sight.is_low() ? " from below" : ""); }

void test_bark(int variant, const PlantSight& sight) {
    const std::string name = name_of(variant, sight);
    const std::vector<Corner>& wood = WoodStock::all().wood(variant, sight);
    WoodMaker maker(large_tree(), variant, sight);
    int steps = 1;
    while (maker.step()) steps++;
    const std::vector<Corner> again = maker.take();
    const bool is_same = std::equal(wood.begin(), wood.end(), again.begin(), again.end(), [](const Corner& a, const Corner& b) { return a.x == b.x && a.y == b.y && a.z == b.z && a.u == b.u && a.v == b.v && a.colour == b.colour; });
    check(is_same, name + " is the same every time");
    check(steps > 150, name + " grows in small steps: " + std::to_string(steps));
    check(wood.size() % 4 == 0 && wood.size() < 4 * (sight.coarse ? 2600 : sight.around ? 5400 : sight.is_low() ? 2300 : 2200), name + " has not too many quads: " + std::to_string(wood.size() / 4));

    // Nothing is stretched: a way over the wood is as long on its bark as in the game. Only where a strand swells its bark is pressed together a little.
    int laid = 0, stretched = 0, pressed = 0, under = 0, outside = 0;
    double longest = 0;
    for (size_t i = 0; i < wood.size(); i += 4) {
        for (size_t k = 0; k < 4; k++) {
            const Corner &from = wood[i + k], &to = wood[i + (k + 1) % 4];
            under += from.z < -0.001f;
            if (!is_bark(from) || unpack(from).light < 0.035) continue;
            const Unpacked here = unpack(from), there = unpack(to);
            const bool is_knot = here.fold > 1.7;
            outside += is_knot ? std::hypot(here.around - WoodCorner::kHeart, here.way - WoodCorner::kHeart) > 12 : here.around > 64.01 || here.way > (sight.around ? 127.9 : 96.01);
            if (!is_knot) longest = std::max(longest, here.way);
            const double real = length(place_of(to) - place_of(from)), shown = std::hypot(there.around - here.around, there.way - here.way);
            if (real < 0.6) continue;
            laid++;
            stretched += shown < real * 0.45 - 0.2;
            pressed += shown > real * 1.8 + 0.2;
        }
    }
    check(stretched * (sight.coarse ? 32 : sight.is_low() ? 40 : 75) < laid && pressed * 16 < laid, name + " has its bark by real lengths: of " + std::to_string(laid) + " edges " + std::to_string(stretched) + " are stretched and " + std::to_string(pressed) + " pressed");
    check(under == 0 && outside == 0, name + " is all over the ground, and its bark on the picture");
    if (sight.around) check(longest > 100, name + " has bark in one piece from its foot to its forks: " + std::to_string(longest));
}

// What throws the shadow is the same tree in a few quads, and the picture itself shows none of them.
void test_plain(int variant, const PlantSight& sight) {
    const std::string name = name_of(variant, sight);
    const std::vector<Corner>&wood = WoodStock::all().wood(variant, sight), &plain = WoodStock::all().plain(variant, sight);
    const auto is_plain = [](const Corner& corner) { return is_wood(corner) && kind_of_wood(corner) == WoodKind::kPlain; };
    check(std::all_of(plain.begin(), plain.end(), is_plain) && std::none_of(wood.begin(), wood.end(), is_plain), name + " has its plain wood apart");
    check(plain.size() % 4 == 0 && plain.size() > 4 * 50 && plain.size() < wood.size() / (sight.coarse ? 6 : 9), name + " has only a few of them: " + std::to_string(plain.size() / 4));
    double left = 0, right = 0, front = 0, ends[3] = {};
    for (const Corner& corner : wood) {
        if (is_bark(corner)) left = std::min(left, place_of(corner).x - large_tree().middle), right = std::max(right, place_of(corner).x - large_tree().middle), front = std::max(front, place_of(corner).y + large_tree().stands);
    }
    size_t outside = 0;
    for (const Corner& corner : plain) {
        const Vector at = place_of(corner) + Vector{-large_tree().middle, large_tree().stands, 0};
        ends[0] = std::min(ends[0], at.x), ends[1] = std::max(ends[1], at.x), ends[2] = std::max(ends[2], at.y);
        double high = 0;
        for (double y = -2; y <= 2; y++) {
            for (double x = -2; x <= 2; x++) high = std::max(high, wood_over(variant, false, at.x + x, at.y + y));
        }
        outside += at.z > high + 1.2;
    }
    if (sight.is_low() || sight.around) return;
    check(outside * 50 < plain.size(), name + " and its plain wood are alike: " + std::to_string(outside) + " of " + std::to_string(plain.size()) + " corners stand out");
    check(is_near(left, ends[0], 3) && is_near(right, ends[1], 3) && is_near(front, ends[2], 3), "and reach as far");
}

// Blades of grass stand beside the wood and low before it, and in winter none of them is there.
void test_grass(int variant) {
    const std::string name = name_of(variant, kAbove);
    const std::vector<Corner>& wood = WoodStock::all().wood(variant, kAbove);
    const auto is_blade = [](const Corner& corner) { return is_wood(corner) && kind_of_wood(corner) == WoodKind::kBlade; };
    int blades = 0, inside = 0, high = 0, outside = 0;
    for (size_t i = 0; i + 3 < wood.size(); i += 4) {
        if (!is_blade(wood[i])) continue;
        const Vector root = (place_of(wood[i + 2]) + place_of(wood[i + 3])) * 0.5 + Vector{-large_tree().middle, large_tree().stands, 0};
        blades++;
        inside += wood_over(variant, false, root.x, root.y) > 0.8;
        high += length(place_of(wood[i]) - place_of(wood[i + 3])) > 6.5;
        outside += std::fabs(root.x) > 28 || root.y > 20.4 || part_of(wood[i]) != PlantPart::kNothing;
    }
    check(blades > 40 && blades < 200 && inside * 25 < blades && high == 0 && outside == 0, name + " has " + std::to_string(blades) + " blades of grass at its foot, " + std::to_string(inside) + " of them in its wood");
    std::vector<Corner> winter = wood;
    clear_grass(winter);
    check(winter.size() == wood.size() - 4 * static_cast<size_t>(blades) && std::none_of(winter.begin(), winter.end(), is_blade), name + " has none in winter");
}

// The boughs of the title's trees are the same tree once more, made much thinner. Larger quads are enough for that.
void test_rough() {
    const std::vector<Corner>&wood = WoodStock::all().wood(0, kBelow), &rough = WoodStock::all().wood(0, kBelow, true);
    const auto wide = [](const std::vector<Corner>& all) {
        const auto ends = std::minmax_element(all.begin(), all.end(), [](const Corner& a, const Corner& b) { return (is_bark(a) ? a.x : 32.0f) < (is_bark(b) ? b.x : 32.0f); });
        return static_cast<double>(ends.second->x - ends.first->x);
    };
    check(rough.size() % 4 == 0 && rough.size() > 4 * 300 && rough.size() * 2 < wood.size(), "a bough of the title has " + std::to_string(rough.size() / 4) + " quads instead of " + std::to_string(wood.size() / 4));
    check(is_near(wide(wood), wide(rough), 5), "and is as wide as a trunk before it is made thinner");
}

// For an eye that goes around, a tree is whole: wherever that stands, the outermost wood faces it, from the ground up into the crown.
void test_sides(int variant, const PlantSight& sight) {
    const std::vector<Corner>& wood = WoodStock::all().wood(variant, sight);
    constexpr int kSides = 12, kSteps = 14;
    double out[kSides][kSteps], high = 0;
    for (auto& side : out) std::fill(std::begin(side), std::end(side), -100.0);
    for (size_t i = 0; i < wood.size(); i++) {
        if (!is_bark(wood[i])) continue;
        const Vector at = place_of(wood[i]) + Vector{-large_tree().middle, large_tree().stands, 0};
        high = std::max(high, at.z);
        for (int side = 0; side < kSides; side++) {
            const Vector way{std::sin(side * 2 * kPi / kSides), std::cos(side * 2 * kPi / kSides), 0};
            const int step = std::min(static_cast<int>(at.z / 4), kSteps - 1);
            if (dot(unpack(wood[i]).normal, way) > 0.5) out[side][step] = std::max(out[side][step], dot(at, way));
        }
    }
    int gaps = 0;
    for (int side = 0; side < kSides; side++) {
        for (int step = 0; step < kSteps; step++) gaps += out[side][step] + out[(side + kSides / 2) % kSides][step] < 11;  // from one side to the other one
    }
    check(gaps == 0 && high > 75, name_of(variant, sight) + " has all its sides: " + std::to_string(gaps) + " gaps, and it is " + std::to_string(high) + " high");
}

// A root dives into the soil. It is no thorn: it is still broad right before its end, and high enough to be seen over short grass. But no blunt end of it
// stands on the ground, except where another one goes on beside it.
void test_ends(int variant) {
    const TreePlan& plan = kTreePlans[variant];
    int blunt = 0;
    for (int i = 0; i < plan.roots; i++) {
        const Root& root = plan.root[i];
        const double turn = root.turn * kPi / 180, far = root.far - 3.2;
        int broad = 0;
        double high = 0, last = 0;
        for (double y = -4; y <= 4; y += 0.5) {
            for (double x = -4; x <= 4; x += 0.5) {
                const double there = std::hypot(x, y) > 4 ? 0 : wood_over(variant, false, std::sin(turn) * far + x, std::cos(turn) * far + y);
                broad += there > 0.6;
                high = std::max(high, there);
            }
        }
        for (double aside = -3; aside <= 3; aside += 0.5) last = std::max(last, wood_over(variant, false, std::sin(turn) * root.far + std::cos(turn) * aside, std::cos(turn) * root.far - std::sin(turn) * aside));
        blunt += last > 1.2;
        check(broad * 0.25 > 9 && high > 1.4, "root " + std::to_string(i) + " of tree " + std::to_string(variant) + " is broad up to its end: " + std::to_string(broad * 0.25) + " square pixels, " + std::to_string(high) + " high");
    }
    check(blunt <= 1, "the roots of tree " + std::to_string(variant) + " go down into the soil: " + std::to_string(blunt) + " do not");
}

void test_over() {
    bool ends = true, stands = true, turned = true, soft = true;
    for (int variant = 0; variant < kTreeVariants; variant++) {
        stands = stands && wood_over(variant, false, 0, 0) > 15;
        for (double y = -30; y <= 30; y += 1.5) {
            for (double x = -40; x <= 40; x += 1.5) {
                const double here = wood_over(variant, false, x, y);
                ends = ends && (here == 0 || (std::fabs(x) < 28 && y < 19.5));
                turned = turned && is_near(wood_over(variant, true, -x, y), here, 1e-6);
                soft = soft && here >= 0 && here < 24;
            }
        }
    }
    check(stands, "the trunk stands where it is said to");
    check(ends && soft, "and there is no wood past the ends of the roots");
    check(turned, "a tree that is turned around has it on the other side");
}

// The camera sees each of them from the south: it has to be whole there, up to its end.
void test_stake() {
    std::vector<Corner> stake;
    const Vector foot{10, 20, 0}, top{10.4, 19.8, 7};
    add_stake(stake, foot, top, 1.5, 3);
    double high = 0, broad = 0;
    int cut = 0;
    bool close = true;
    for (const Corner& corner : stake) {
        const Vector at = place_of(corner), way = top - foot, there = at - foot;
        const double part = std::clamp(dot(there, way) / dot(way, way), 0.0, 1.0), out = length(there - way * part);
        close = close && out < 1.5 * 1.25;
        broad = std::max(broad, out);
        high = std::max(high, at.z);
        cut += kind_of_wood(corner) == WoodKind::kCut;
    }
    check(stake.size() % 4 == 0 && stake.size() < 4 * 60 && cut >= 4 * 4, "a stake is made of a few quads, and some of them are its end");
    check(close && broad > 1.4 && is_near(high, 7, 0.4), "it is as thick and as high as meant");
}

void test_picture() {
    Pixels bark;
    for (int part = 0; part < kBarkParts; part++) make_bark(bark, part);
    check(bark.width == kBarkAround * kBarkFine && bark.height == kBarkAlong * kBarkFine, "the picture of the bark is as large as it says");
    const auto at = [&](int x, int y, int channel) { return static_cast<int>(bark.rgba[static_cast<size_t>(((y + bark.height) % bark.height * bark.width + (x + bark.width) % bark.width) * 4 + channel)]); };
    int deep = 0, high = 0, jumps = 0, inner = 0;
    for (int y = 0; y < bark.height; y++) {
        for (int x = 0; x < bark.width; x++) deep += at(x, y, 2) < 70, high += at(x, y, 2) > 150;
        jumps += std::abs(at(-1, y, 2) - at(0, y, 2)) > 60;
        inner += std::abs(at(99, y, 2) - at(100, y, 2)) > 60;
    }
    const int all = bark.width * bark.height;
    check(deep * 12 > all && high * 4 > all, "it has deep furrows and high plates");
    check(jumps <= inner * 2 + 12, "and goes on over its edges: " + std::to_string(jumps) + " jumps there, " + std::to_string(inner) + " elsewhere");
}

}  // namespace

int main() {
    test_packing();
    test_kinds();
    test_moving();
    for (int variant = 0; variant < kTreeVariants; variant++) {
        test_bark(variant, kAbove);
        test_bark(variant, kBelow);
        test_plain(variant, kAbove);
        test_grass(variant);
        test_plain(variant, kBelow);
        for (const PlantSight& sight : {kAround, kCoarse}) {
            test_bark(variant, sight);
            test_plain(variant, sight);
            test_sides(variant, sight);
        }
        test_ends(variant);
    }
    test_rough();
    test_over();
    test_stake();
    test_picture();
    return result();
}
