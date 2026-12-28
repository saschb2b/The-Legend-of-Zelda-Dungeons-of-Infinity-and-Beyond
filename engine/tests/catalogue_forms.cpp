// What measures the bodies (catalogue/mesh.h, likeness.h, outline.h, shapes.h), asked of a few boxes whose faults everybody can count.
#include <algorithm>
#include <cmath>
#include <functional>
#include <string>
#include <vector>

#include "catalogue/judge.h"
#include "catalogue/likeness.h"
#include "catalogue/mesh.h"
#include "catalogue/outline.h"
#include "catalogue/portraits.h"
#include "catalogue/shapes.h"
#include "system_checks.h"

using namespace beyond;

namespace {

constexpr double kSize = 10;  // of a box, in pixels of the game

Corner corner_of(const Vector& at, const Vector& way, Matter::Kind matter = Matter::kStone) {
    const auto part = [](double value) { return static_cast<uint32_t>(std::lround(128 + value * 127)); };
    Corner out;
    out.x = static_cast<float>(at.x), out.y = static_cast<float>(at.y), out.z = static_cast<float>(at.z);
    out.colour = part(way.x) | part(way.y) << 8 | 200u << 16 | static_cast<uint32_t>(matter) << 24;
    out.u = 3, out.v = 5;
    return out;
}
// 0 and 3 lie across from each other. What looks away from the camera of the game has a list of its own.
void add_face(Built& to, const Vector& a, const Vector& b, const Vector& c, const Vector& d, const Vector& way, Matter::Kind matter = Matter::kStone) {
    for (const Vector& at : {a, b, c, d}) (way.y * 0.56 + way.z * 0.83 > 0.01 ? to.seen : to.behind).push_back(corner_of(at, way, matter));
}
enum Side { kTop = 1, kUnder = 2, kAroundIt = 4, kWhole = 7 };
// One with these three edges
void add_block(Built& to, const Vector& at, const Vector& x, const Vector& y, const Vector& z, int sides = kWhole) {
    const Vector right = unit(cross(y, z)), south = unit(cross(z, x)), up = unit(cross(x, y));
    if (sides & kTop) add_face(to, at + z, at + x + z, at + y + z, at + x + y + z, up);
    if (sides & kUnder) add_face(to, at, at + x, at + y, at + x + y, up * -1);
    if (!(sides & kAroundIt)) return;
    add_face(to, at + z, at + x + z, at, at + x, south * -1), add_face(to, at + y + z, at + x + y + z, at + y, at + x + y, south);
    add_face(to, at + z, at + y + z, at, at + y, right * -1), add_face(to, at + x + z, at + x + y + z, at + x, at + x + y, right);
}
void add_box(Built& to, const Vector& at, const Vector& size, int sides = kWhole) { add_block(to, at, {size.x, 0, 0}, {0, size.y, 0}, {0, 0, size.z}, sides); }
// One that is turned back by so many degrees around its foot
void add_leaning_box(Built& to, const Vector& at, const Vector& size, double degrees) {
    const double turn = degrees * 3.14159265 / 180, sine = std::sin(turn), cosine = std::cos(turn);
    add_block(to, at, {size.x, 0, 0}, {0, size.y * cosine, size.y * sine}, {0, -size.z * sine, size.z * cosine});
}
const Vector kBox{kSize, kSize, kSize};

Mesh measured(const std::function<void(Built&)>& build, Body::Place place = Body::kStands) {
    Body body;
    body.place = place;
    Built built;
    if (place == Body::kHangs) built.ground = {{0, 0, 0}, {1, 0, 0}, {0, 0, -1}};  // a wall that looks to the south
    build(built);
    return measure(body, built, nullptr, Level::kNear);
}
void expect(const Mesh& mesh, int number, int count, const std::string& what) { check_same(mesh.numbers[number], count, what + ", " + kMeshLimits[number].name); }
int marked(const Mesh& mesh, Mesh::Mark what) {
    return static_cast<int>(std::count_if(mesh.marks.begin(), mesh.marks.end(), [&](uint16_t mark) { return mark & what; }));
}

void test_a_clean_box() {
    const Mesh box = measured([](Built& to) { add_box(to, {}, kBox); });
    check(box.triangles == 12 && box.faces == 6 && box.parts == 1, "a box has 12 triangles in one part");
    expect(box, Mesh::kHidden, 2, "a box on the floor shows nobody its underside");
    check(share_of(box, Mesh::kHidden) == 0, "one or two triangles are no fault");
    for (int number = Mesh::kHidden + 1; number < Mesh::kNumbers; number++) {
        if (number != Mesh::kDense) expect(box, number, 0, "a box");
    }
    expect(box, Mesh::kDense, 4, "of a box the game sees the top and the front");
    const double tilt = 56 * 3.14159265 / 180, covered = kSize * kSize * (std::sin(tilt) + std::cos(tilt));
    check(std::fabs(box.covered - covered) < covered * 0.03, "a box covers " + std::to_string(box.covered) + " and not " + std::to_string(covered));
    check(box.hanging == 0, "nothing of a box on the floor hangs");
    check(most_of(box, Level::kNear, Mesh::kDense) * box.covered > 499 && most_of(box, Level::kFar, Mesh::kDense) * box.covered > 159, "a small thing may have 500 triangles and 160");
}

void test_what_nothing_holds() {
    const Mesh high = measured([](Built& to) { add_box(to, {0, 0, 5}, kBox); });
    expect(high, Mesh::kFloating, 1, "a box over the floor");
    check(std::fabs(high.hanging - kSize * kSize) < 1, "its underside hangs free: " + std::to_string(high.hanging));
    check(marked(high, Mesh::kIsFloating) == 6 && marked(high, Mesh::kHangs) == 1, "all of its faces are marked, and the one below");
    const auto two = [](double gap) {
        return measured([gap](Built& to) { add_box(to, {}, kBox), add_box(to, {2, 2, kSize + gap}, {5, 5, 5}); });
    };
    expect(two(0.3), Mesh::kFloating, 0, "a box that nearly touches the one below it");
    check(two(0.3).hanging == 0, "what is close below counts as held");
    expect(two(1.5), Mesh::kFloating, 1, "a box over another one");
    const auto lamp = [](double off) {
        return measured([off](Built& to) { add_box(to, {0, off, 0}, kBox); }, Body::kHangs);
    };
    expect(lamp(0), Mesh::kFloating, 0, "a box at the wall");
    expect(lamp(0), Mesh::kHidden, 2, "its back at the wall");
    expect(lamp(3), Mesh::kFloating, 1, "a box before the wall");
}

void test_what_others_are_in_the_way_of() {
    const Mesh through = measured([](Built& to) { add_box(to, {}, kBox), add_box(to, {5, 5, 4}, kBox); });
    check(through.numbers[Mesh::kThrough] == 6 && marked(through, Mesh::kIsThrough) == 6, "of two boxes in each other six faces meet, and not " + std::to_string(through.numbers[Mesh::kThrough]));
    check_same(through.parts, 2, "these have no corner in common");
    expect(measured([](Built& to) { add_box(to, {}, kBox), add_box(to, {kSize, 0, 0}, kBox); }), Mesh::kThrough, 0, "two boxes side by side");
    const Mesh upon = measured([](Built& to) { add_box(to, {}, kBox), add_box(to, {3, 3, kSize}, {4, 4, 0}, kTop); });
    expect(upon, Mesh::kTwice, 2, "a plate on the top of a box");
    expect(measured([](Built& to) { add_box(to, {}, kBox), add_box(to, {3, 3, kSize + 0.2}, {4, 4, 0}, kTop); }), Mesh::kTwice, 0, "a plate over it");
    const Mesh inside = measured([](Built& to) { add_box(to, {}, kBox), add_box(to, {3, 3, 3}, {2, 2, 2}); });
    expect(inside, Mesh::kHidden, 14, "a box in a box");
    check(share_of(inside, Mesh::kHidden) > most_of(inside, Level::kNear, Mesh::kHidden), "that is too much");
}

void test_what_could_go() {
    // The top of a box in four pieces
    const auto divided = [](Matter::Kind last, double up) {
        return measured([last, up](Built& to) {
            add_box(to, {}, kBox, kUnder | kAroundIt);
            for (int i = 0; i < 4; i++) {
                const Vector at{(i % 2) * 5.0, (i / 2) * 5.0, kSize}, middle = Vector{0, 0, up};
                const auto place = [&](double x, double y) { return at + Vector{x, y, 0} + (at.x + x == 5 && at.y + y == 5 ? middle : Vector{}); };
                add_face(to, place(0, 0), place(5, 0), place(0, 5), place(5, 5), {0, 0, 1}, i == 3 ? last : Matter::kStone);
            }
        });
    };
    expect(divided(Matter::kStone, 0), Mesh::kSpare, 6, "a flat field in four pieces");
    check_same(marked(divided(Matter::kStone, 0), Mesh::kIsSpare), 4, "all four are marked");
    expect(divided(Matter::kStone, 1), Mesh::kSpare, 0, "a pointed roof");
    expect(divided(Matter::kGold, 0), Mesh::kSpare, 2, "three pieces around a golden one");
}

void test_corners_with_many_faces() {
    const auto roof = [](int sides) {
        return measured([sides](Built& to) {
            const auto at = [&](int i) { return Vector{8 * std::cos(i * 6.2831853 / sides), 8 * std::sin(i * 6.2831853 / sides), 0}; };
            for (int i = 0; i < sides; i++) add_face(to, at(i), at(i + 1), {0, 0, 9}, {0, 0, 9}, unit(at(i) + at(i + 1)));
        });
    };
    expect(roof(12), Mesh::kFans, 1, "twelve faces in one point");
    expect(roof(12), Mesh::kEmpty, 12, "each has three corners");
    expect(roof(10), Mesh::kFans, 0, "ten faces in one point");
}

void test_what_is_smaller_than_a_pixel() {
    const auto strip = [](int count, double wide, double deep) {
        return measured([=](Built& to) {
            for (int i = 0; i < count; i++) add_box(to, {i * wide, 0, i % 2 * 0.01}, {wide, deep, 0}, kTop);
        });
    };
    const Mesh small = strip(30, 0.5, 0.5), thin = strip(30, 0.2, 30), fine = strip(30, 3, 3);
    expect(small, Mesh::kSmall, 60, "tiles of half a pixel");
    expect(small, Mesh::kThin, 0, "they are not thin");
    check(thin.numbers[Mesh::kThin] > 50, "strips of a fifth of a pixel are thin");
    expect(fine, Mesh::kSmall, 0, "tiles of three pixels");
    expect(fine, Mesh::kDense, 60, "one sees all of them");
}

void test_what_leans() {
    constexpr double kGame = 56;  // degrees, as the camera of the game sees a drawing
    const Vector statue{10, 4, 16}, step{10, 12, 6};
    const auto leans = [](const std::function<void(Built&)>& build, Body::Place place = Body::kStands) { return measured(build, place).leans[0]; };
    const auto turned = [&](double degrees) { return leans([&](Built& to) { add_leaning_box(to, {}, statue, degrees); }); };
    check_same(turned(0), 0, "a statue stands");
    check_same(turned(4), 0, "four degrees are none");
    check_same(turned(kGame), 56, "one that lies in the plane of its drawing");
    check_same(turned(20), 20, "one that leans back");
    check_same(turned(-20), -20, "and one that leans forward");
    check(share_of(measured([&](Built& to) { add_leaning_box(to, {}, statue, -20); }), Mesh::kLeans) == 20, "both are off by twenty degrees");
    // Only its back does, or only a small thing on it.
    const auto seat = [&](double degrees, const Vector& back) { return leans([&](Built& to) { add_box(to, {}, step), add_leaning_box(to, {0, 2, 6}, back, degrees); }); };
    check_same(seat(0, statue), 0, "the steps of a throne");
    check_same(seat(20, statue), 20, "a throne whose back leans");
    check_same(seat(kGame, {4, 2, 4}), 56, "a small back in the plane of the drawing");
    check_same(seat(20, {4, 2, 4}), 0, "a small back that leans in another way");
    check_same(seat(kGame, {2, 1, 2}), 0, "a small thing on a step");
    // Edges to both sides, to one side, and around a pipe that lies there
    const auto hill = [&](double south, double north) {
        return leans([=](Built& to) {
            const Vector x{10, 0, 0}, ridge{0, north, 10}, foot{0, north + south, 0};
            add_face(to, ridge, ridge + x, foot, foot + x, unit(cross(x, foot - ridge))), add_face(to, ridge, ridge + x, {}, x, unit(cross(x, ridge)));
        });
    };
    check_same(hill(8, 8), 0, "a roof");
    check_same(hill(8, 0), 39, "a ramp");
    const auto pipe = [&](double first, int sides = 8) {
        return leans([=](Built& to) {
            const auto at = [&](int i) { const double turn = (first + i * 45) * 3.14159265 / 180; return Vector{0, 5 * std::cos(turn), 5 + 5 * std::sin(turn)}; };
            for (int i = 0; i < sides; i++) add_face(to, at(i), at(i) + Vector{20, 0, 0}, at(i + 1), at(i + 1) + Vector{20, 0, 0}, unit(at(i) + at(i + 1) - Vector{0, 0, 10}));
        });
    };
    check_same(pipe(0), 0, "a pipe with eight sides");
    check_same(pipe(12), 0, "the same, turned a little");
    check_same(pipe(12, 4), 0, "and only that half of it which the game draws");
    // A wall that leans back a third as far as it goes up, and one beside which something stands
    constexpr double kBack = 1 / 3.0, kDown = 17 / 12.0, kWall = 13.24;
    const auto on_wall = [&](double degrees, bool hangs) {
        return leans([=](Built& to) {
            if (hangs) to.ground = {{0, 0, 34}, {1, 0, 0}, {0, kBack, -kDown}};
            else to.ground.up = unit({0, -kBack, kDown});
            add_leaning_box(to, {}, statue, degrees);
        }, hangs ? Body::kHangs : Body::kStands);
    };
    Built in_the_west;
    in_the_west.ground.up = unit({-kBack, 0, kDown});
    check(std::lround(side_of_front({}, in_the_west)) == -90 && std::lround(sight_of(kBeside, {}, in_the_west).around) == 0, "a door in the western wall looks to the east, and from the south one sees it from the side");
    for (const bool hangs : {true, false}) {
        const std::string where = hangs ? "on a wall" : "before a wall";
        check_same(on_wall(kWall, hangs), 0, "as far as it " + where);
        check_same(on_wall(0, hangs), 0, "upright " + where);
        check_same(on_wall(kWall + 20, hangs), 20, "further than it " + where);
    }
    // Only what holds a body counts: no studs on it, and not the level bowl of a lamp, however large, before its plate.
    const auto studded = [&](double degrees, int studs) {
        return leans([=](Built& to) {
            add_box(to, {}, {10, 8, 16});
            for (int i = 0; i < studs; i++) add_leaning_box(to, {1.0 + i % 3 * 3, 8.5, 2.0 + i / 3 * 4}, {2, 1, 2}, degrees);
        });
    };
    check_same(studded(20, 8), 0, "eight studs");
    check_same(studded(20, 40), 20, "so many that nobody sees the board");
    const auto lamp = [&](double degrees) {
        return leans([=](Built& to) {
            to.ground = {{0, 0, 34}, {1, 0, 0}, {0, kBack, -kDown}};
            add_leaning_box(to, {0, 0.2, 10}, {8, 1, 10}, degrees), add_box(to, {-10, 9, 20}, {26, 26, 6});
        }, Body::kHangs);
    };
    check_same(lamp(kWall), 0, "a lamp whose plate lies on its wall");
    check_same(lamp(kWall + 20), 20, "one whose plate leans further");
    // Half a bowl on a wall gets narrower to all sides that it has. A board that leans forward does so only to its front.
    const auto bowl = [&](bool round) {
        return leans([=](Built& to) {
            const auto at = [&](double turn, double wide, double z) { return Vector{wide * std::sin(turn), wide * std::cos(turn), z}; };
            constexpr double kPart = 3.14159265 / 8;
            for (int i = -4; i < 4; i++) {
                const double from = i * kPart, to_there = from + kPart, middle = from + kPart / 2;
                if (!round && (i < -2 || i > 1)) continue;
                add_face(to, at(from, 8, 12), at(to_there, 8, 12), at(from, 4, 4), at(to_there, 4, 4), unit(Vector{std::sin(middle), std::cos(middle), -0.5}));
            }
        }, Body::kHangs);
    };
    check_same(bowl(true), 0, "half a bowl on a wall");
    check(bowl(false) < -15, "its front alone leans forward: " + std::to_string(bowl(false)));
    // What the game draws is another form than what stands there for an eye that goes around it.
    Built stands, drawn;
    add_box(stands, {}, statue), add_leaning_box(drawn, {}, statue, kGame);
    const Mesh both = measure({}, stands, &drawn, Level::kNear);
    check(both.leans[0] == 0 && both.leans[1] == 56 && both.numbers[Mesh::kLeans] == 56, "it leans where the game draws it");
    check(share_of(both, Mesh::kLeans) > most_of(both, Level::kNear, Mesh::kLeans), "and that is too much");
    // It may be higher there. Its camera is measured with that form.
    Built low, high;
    add_box(low, {}, statue), add_box(high, {}, {statue.x, statue.y, statue.z * 1.5});
    const double covered = measure({}, high, nullptr, Level::kNear).covered;
    check(std::fabs(measure({}, low, &high, Level::kNear).covered - covered) < 0.01 && measure({}, low, nullptr, Level::kNear).covered < covered * 0.8, "it covers as much as what the game draws");
    // Leaves alone have no form that could be measured.
    Built leaves;
    leaves.plants.resize(4);
    check(measure({}, leaves, &leaves, Level::kNear).triangles == 0 && measure({}, low, &leaves, Level::kNear).covered > 0, "leaves alone are not measured");
}

void test_shapes_that_are_read_again() {
    Built built;
    add_box(built, {-3.25, 4.5, 0}, kBox), add_box(built, {20, 4.5, 2}, {3, 4, 5});
    const std::vector<uint16_t> marks(built.faces(), Mesh::kIsTwice);
    Pixels drawing{2, 1, {255, 0, 0, 255, 0, 255, 0, 128}}, again;
    const std::vector<uint8_t> script = script_of("aa", shape_of(built, {}, marks), drawing);
    Built read;
    check(read_script({script.data(), script.size()}, read, again), "a shape can be read again");
    check(read.seen.size() == built.seen.size() && read.behind.size() == built.behind.size() && read.plants.empty(), "it has the same faces");
    check(again.width == 2 && again.rgba == drawing.rgba, "and the same drawing");
    bool same = true;
    for (size_t i = 0; i < std::min(read.seen.size(), built.seen.size()); i++) {
        const Corner &one = read.seen[i], &other = built.seen[i];
        same = same && one.x == other.x && one.y == other.y && one.z == other.z && one.colour == other.colour && one.u == other.u && one.v == other.v;
    }
    check(same, "at the same places, in the same light");
    for (size_t size = 0; size < script.size(); size += 7) {
        Built broken;
        const std::vector<uint8_t> part(script.begin(), script.begin() + static_cast<std::ptrdiff_t>(size));
        check(!read_script({part.data(), part.size()}, broken, again), "half a shape is none");
    }
}

void test_outlines() {
    Built box, wider;
    add_box(box, {}, kBox), add_box(wider, {-1, 0, 0}, {kSize + 3, kSize, kSize});
    for (const Moved& one : compare_outlines(box, box, box, box)) check(one.shared == 1 && one.out == 0 && one.behind == 0, "the same outline has not moved");
    const Moved seen = compare_outlines(box, wider, box, wider)[0], back = compare_outlines(wider, box, wider, box)[0];
    check(std::fabs(seen.out - 2) < 0.3 && seen.behind == 0, "it reaches out by two pixels: " + std::to_string(seen.out));
    check(std::fabs(back.behind - 2) < 0.3 && back.out == 0, "it stays behind by two pixels: " + std::to_string(back.behind));
    check(std::fabs(seen.shared - kSize / (kSize + 3)) < 0.03, "both share " + std::to_string(seen.shared));
    const auto other = compare_outlines(box, wider, box, box), higher = compare_outlines(box, box, box, wider);
    check(other[0].shared == 1 && std::fabs(other[1].out - 2) < 0.3, "from elsewhere one sees another form than the camera of the game does");
    check(std::fabs(higher[0].out - 2) < 0.3 && higher[1].shared == 1, "and the other way round");
    // A bush has leaves alone, whose corners go around them.
    const auto grown = [](const Built& from) {
        Built bush;
        for (const std::vector<Corner>* const faces : {&from.seen, &from.behind}) {
            for (size_t first = 0; first < faces->size(); first += 4) {
                for (const size_t which : {0u, 1u, 3u, 2u}) bush.plants.push_back((*faces)[first + which]), bush.plants.back().u = 0;
            }
        }
        return bush;
    };
    const Built leaves = grown(box), more = grown(wider);
    const Moved bush = compare_outlines(leaves, more, leaves, more)[0], cut = compare_outlines(more, box, more, box)[0];
    check(std::fabs(bush.out - 2) < 0.3 && bush.behind == 0, "so does a bush: " + std::to_string(bush.out));
    check(std::fabs(cut.behind - 2) < 0.3 && cut.out == 0, "one that becomes solid is compared, too: " + std::to_string(cut.behind));
    // A drawing as large as the box looks for the camera of the game, and one half as wide
    const auto drawn = [&](int wide) { return fit_of({}, box, {wide, 17, std::vector<uint8_t>(static_cast<size_t>(wide) * 17 * 4, 255)}); };
    check(drawn(10) > 0.95 && std::fabs(drawn(5) - 0.5) < 0.05, "it covers its drawing: " + std::to_string(drawn(10)) + ", " + std::to_string(drawn(5)));
}

// A green box and a red one before it, whose faces come later, as they should, or first
void test_the_order_of_drawing() {
    const Paints paints(Pixels{2, 1, {0, 255, 0, 255, 255, 0, 0, 255}});
    const auto build = [](bool right) {
        Built two;
        for (const bool is_red : {!right, right}) {
            const size_t first = two.seen.size();
            add_box(two, {0, is_red ? kSize : 0, 0}, kBox);
            for (size_t i = first; i < two.seen.size(); i++) two.seen[i].u = is_red ? 1.5f : 0.5f, two.seen[i].v = 0.5f;
        }
        return two;
    };
    const Built good = build(true), bad = build(false);
    Portrait how;
    how.side = 96, how.scale = 3, how.middle = extent_of(good).middle();
    const Sight game{0, 56};
    // One sees a top and the front of the green one's, which lies behind the red one's top, then that and its front.
    const double tilt = 56 * 3.14159265 / 180, front = std::cos(tilt), top = std::sin(tilt), wrong = disorder(bad, paints, how, game);
    check(disorder(good, paints, how, game) == 0, "nothing behind is drawn later");
    check(std::fabs(wrong - 100 * front / (2 * top + front)) < 4, "a front that is hidden is drawn over a top: " + std::to_string(wrong));
    const auto later = [](const Built& body) { return share_of(measure({}, body, &body, Level::kNear), Mesh::kLater); };
    check(later(good) == 0, "a mesh with nothing that comes later");
    check(std::fabs(later(bad) - wrong) < 3, "and one with that front, also without its colours: " + std::to_string(later(bad)));
    const auto picture = [&](const Built& body, bool in_order) {
        Pixels out{how.side, how.side, std::vector<uint8_t>(static_cast<size_t>(how.side * how.side) * 4)};
        how.in_order = in_order;
        take_portrait(body, paints, how, game, out, 0, 0);
        return out.rgba;
    };
    check(picture(good, true) == picture(good, false), "in the right order it is the same picture");
    check(picture(bad, false) == picture(good, false), "the nearest is seen in any order");
    check(picture(bad, true) != picture(bad, false), "without a depth buffer the last one is seen");
}

// A grey disc with stripes, or without. One pixel of the game has six.
Pixels disc(double moved, int strength, int light) {
    constexpr int kSide = 144, kFull = 60;
    Pixels out{kSide, kSide, std::vector<uint8_t>(static_cast<size_t>(kSide * kSide) * 4)};
    for (int y = 0; y < kSide; y++) {
        for (int x = 0; x < kSide; x++) {
            uint8_t* const pixel = &out.rgba[static_cast<size_t>(y * kSide + x) * 4];
            const bool on = std::hypot(x - kSide / 2, y - kSide / 2) < kFull;
            std::fill(pixel, pixel + 3, static_cast<uint8_t>(on ? light + static_cast<int>(std::lround(strength * std::sin((x + moved) * 6.2831853 / 18))) : 90));
            pixel[3] = on ? 255 : 0;
        }
    }
    return out;
}
Likeness likeness(Pixels was, Pixels now) { return compare_pictures(was, now, 6); }
void test_what_is_lost() {
    const Pixels striped = disc(0, 50, 130), plain = disc(0, 0, 130);
    const Likeness same = likeness(striped, striped), gone = likeness(striped, plain), come = likeness(plain, striped), aside = likeness(striped, disc(3, 50, 130)), far = likeness(striped, disc(9, 50, 130));
    check(same.lost < 0.01 && same.added < 0.01 && same.tone < 0.01, "nothing of the same picture is lost");
    check(gone.lost > 90 && come.added > 90, "without its stripes all is lost: " + std::to_string(gone.lost) + ", " + std::to_string(come.added));
    check(aside.lost < 5, "half a pixel beside its place it is still there: " + std::to_string(aside.lost));
    check(far.lost > 60, "light where shade was is another thing: " + std::to_string(far.lost));
    check(likeness(plain, disc(0, 0, 160)).tone > 5, "a lighter one has another tone");
    Pixels was = striped, now = plain;
    compare_pictures(was, now, 6);
    const size_t middle = static_cast<size_t>(72 * 144 + 72) * 4;
    check(was.rgba[middle] > was.rgba[middle + 1] + 50, "the picture has pink where something is lost");
    check(now.rgba[middle] == plain.rgba[middle] && now.rgba[middle + 2] == plain.rgba[middle + 2], "and no blue where nothing is new");
}

}  // namespace

int main() {
    test_a_clean_box();
    test_what_nothing_holds();
    test_what_others_are_in_the_way_of();
    test_what_could_go();
    test_corners_with_many_faces();
    test_what_is_smaller_than_a_pixel();
    test_what_leans();
    test_shapes_that_are_read_again();
    test_outlines();
    test_the_order_of_drawing();
    test_what_is_lost();
    return result();
}
