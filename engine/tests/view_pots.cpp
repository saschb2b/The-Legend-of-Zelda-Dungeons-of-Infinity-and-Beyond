// Clay pots (view/pot_form.h, pots.h, painted_shaders.h): all of them are the same one, closed on all sides, and where its painted fields end belongs to its line. Only which tooth of
// its belt is in front is a pot's own, and stays so.
//
//   test_view_pots
#include <algorithm>
#include <cmath>
#include <map>
#include <set>
#include <string>
#include <tuple>
#include <vector>

#include "draw_context.h"
#include "system_checks.h"
#include "tests/model_pack.h"
#include "view/forms.h"
#include "view/painted_shaders.h"
#include "view/pots.h"
#include "view/rocking.h"
#include "view/shader_set.h"
#include "view/shader_tools.h"
#include "view/solid_things.h"
#include "view/solids.h"

using namespace beyond;

namespace {

constexpr int kFloors[] = {1, 2, 3, 5, 6, 8, 9};  // where the game has some

// --- Forms -----------------------------------------------------------------------------------------------------------

void test_forms() {
    std::set<int> names, sides;
    int places = 0;
    for (int column = 0; column < 60; column++) {
        for (int row = 0; row < 45; row++) {
            const double x = 16 * column + 8, y = 16 * row + 8;
            const PotForm form = PotForm::of(1, x, y), again = PotForm::of(1, x + 3, y - 2);
            check(form.name == again.name && form.turned == again.turned, "the same tile has the same pot");
            check(form.turned >= 0 && form.turned < PotForm::kSides, "one of its sides is in front");
            names.insert(form.name);
            sides.insert(form.turned);
            places++;
        }
    }
    check(static_cast<int>(names.size()) == places, "each has a name of its own");
    check(static_cast<int>(sides.size()) == PotForm::kSides, "and they are turned in all ways");
}

void test_wall() {
    for (double way = 1.2; way < 10; way += 0.1) {
        const PotLine::Spot outside = PotLine::at(way), inside = PotLine::at(PotLine::inside_of(way));
        // Around its foot it is thicker, as the floor inside is level.
        const double thick = std::hypot(outside.wide - inside.wide, outside.high - inside.high);
        check(thick > 0.55 && thick < (way < 2.5 ? 1.7 : 1.25), "its wall is " + std::to_string(thick) + " thick at " + std::to_string(way));
        check(inside.wide < outside.wide, "and is inside of it");
    }
    double widest = 0, at = 0, tall = 0;
    for (double way = 0; way < PotLine::kAll; way += 0.05) {
        const PotLine::Spot spot = PotLine::at(way);
        if (spot.wide > widest) widest = spot.wide, at = spot.high;
        tall = std::max(tall, spot.high);
    }
    check(std::fabs(2 * widest - 12.5) < 0.2 && at > 0.28 * tall && at < 0.42 * tall, "it is a ball 12.5 wide, and widest at a good third of its height, not " + std::to_string(2 * widest) + " and " + std::to_string(at));
}

// What one knows it by: from its foot to its mouth a red belly, teeth, a belt, a dark neck as deep as nothing else of it, and a lip of gold.
void test_fields() {
    constexpr double kEnds[] = {PotLine::kFoot, PotLine::kTeeth, PotLine::kGaps, PotLine::kBelt, PotLine::kLip, PotLine::kTop, PotLine::kMouth, PotLine::kBlack, PotLine::kAll};
    check(std::is_sorted(std::begin(kEnds), std::end(kEnds)), "its fields follow each other");
    check(PotLine::kNeck > PotLine::kBelt && PotLine::kNeck < PotLine::kLip, "the neck is dark where it is deepest");
    check(PotLine::kTeeth > PotLine::kWidest - 0.2, "one sees all of its teeth from above");
    check(PotLine::kGleam > PotLine::kGaps && PotLine::kGleam < PotLine::kBelt, "and the gleam is on the belt");
    const PotLine::Spot neck = PotLine::at(PotLine::kNeck);
    check(neck.wide < PotLine::at(PotLine::kWidest).wide * 0.6 && neck.wide < PotLine::at(12.46).wide - 1, "its neck is narrow");
    // From above the lip hides none of the gleam.
    const PotLine::Spot gleam = PotLine::at(PotLine::kGleam), lip = PotLine::at(12.0);
    check(gleam.wide * kTowardsZ - gleam.high * kTowardsY > lip.wide * kTowardsZ - lip.high * kTowardsY, "the lip hides the gleam");
}

// --- Bodies ----------------------------------------------------------------------------------------------------------

using Spot = std::tuple<long, long, long>;
Spot spot_of(const Corner& corner) { return Spot{std::lround(corner.x * 200), std::lround(corner.y * 200), std::lround(corner.z * 200)}; }

// Each edge of something closed belongs to two faces, which go along it in opposite ways.
int open_edges(const std::vector<Corner>& corners) {
    std::map<std::pair<Spot, Spot>, int> edges;
    for (size_t i = 0; i + 3 < corners.size(); i += 4) {
        constexpr size_t kAroundIt[] = {0, 1, 3, 2};
        for (size_t k = 0; k < 4; k++) {
            const Spot from = spot_of(corners[i + kAroundIt[k]]), to = spot_of(corners[i + kAroundIt[(k + 1) % 4]]);
            if (from != to) edges[{from, to}]++;
        }
    }
    int open = 0;
    for (const auto& [edge, count] : edges) {
        const auto back = edges.find({edge.second, edge.first});
        open += count != 1 || back == edges.end() || back->second != 1;
    }
    return open;
}

// In the colours of the paint box
void test_bodies() {
    for (const bool fine : {true, false}) {
        SolidPlace where;
        where.rows = 16;
        ShapeFaces shape;
        add_pot(where, PotForm::of(1, 8, 40), fine, shape);
        std::vector<Corner> corners = shape.seen;
        corners.insert(corners.end(), shape.behind.begin(), shape.behind.end());
        const std::string who = fine ? "the fine one " : "the coarse one ";
        check(open_edges(corners) == 0, who + "is closed, but " + std::to_string(open_edges(corners)) + " edges are not");
        check(corners.size() / 2 <= (fine ? 760 : 190), who + "has " + std::to_string(corners.size() / 2) + " triangles");
    }
}

struct Way {
    Vector eye;
    double strays;
    const char* name;
};

Vector way_of(const Corner& corner) {
    const auto part = [&](int bits) { return static_cast<double>(corner.colour >> bits & 255) / 127.5 - 1; };
    return {part(0), part(8), part(16)};
}

// For the shader that paints it: how much it is, and that each corner lies on its line and says where
void test_painted() {
    for (const Way& way : {Way{{}, 0, "all of it"}, Way{{0, kTowardsY, kTowardsZ}, 0.3, "from above"}, Way{{0.3, 0.2, -0.9}, 0.3, "upside down"}}) {
        for (const bool fine : {true, false}) {
            const std::vector<Corner> corners = paint_pot(way.eye, way.strays, fine);
            const std::string who = std::string(way.name) + (fine ? ": " : ", coarse: ");
            const size_t triangles = corners.size() / 2;
            check(triangles > (fine ? 300u : 70u) && triangles <= (fine ? 760u : 170u), who + std::to_string(triangles) + " triangles");
            double least = 1e9, most = 0;
            int wrong = 0, away = 0, inside_out = 0;
            for (size_t i = 0; i < corners.size(); i++) {
                const Corner& corner = corners[i];
                const double x = static_cast<double>(corner.x) - kPotX, y = static_cast<double>(corner.y) - kPotY, on_line = static_cast<double>(corner.v), to = static_cast<double>(corner.u) * 0.7853981633974483;
                least = std::min(least, on_line), most = std::max(most, on_line);
                if (on_line < PotLine::kMouth) {
                    const PotLine::Spot spot = PotLine::at(on_line);
                    wrong += std::hypot(std::hypot(x, y) - spot.wide, static_cast<double>(corner.z) - spot.high) > 0.01;
                    away += std::hypot(x - std::sin(to) * spot.wide, y - std::cos(to) * spot.wide) > 0.01;
                }
                check(std::fabs(length(way_of(corner)) - 1) < 0.02, who + "a way is as long as 1");
                check(static_cast<int>(corner.colour >> 24) == PaintedPart::alpha(PaintedPart::kWall, fine ? PaintedPart::kWhole : PaintedPart::kFewRows), who + "it is a wall with all of its light");
            }
            // Its faces go around their corners so that one sees them from outside.
            for (size_t i = 0; i + 3 < corners.size(); i += 4) {
                const auto at = [&](size_t k) { return Vector{static_cast<double>(corners[i + k].x), static_cast<double>(corners[i + k].y), static_cast<double>(corners[i + k].z)}; };
                const Vector out = cross(at(1) - at(0), at(2) - at(0)) + cross(at(3) - at(1), at(2) - at(1));
                Vector faces;
                for (size_t k = 0; k < 4; k++) faces = faces + way_of(corners[i + k]);
                inside_out += dot(out, faces) > 0;
            }
            check(wrong == 0 && away == 0, who + std::to_string(wrong) + " corners are not on its line, and " + std::to_string(away) + " are somewhere else around it");
            check(inside_out == 0 || inside_out == static_cast<int>(corners.size() / 4), who + std::to_string(inside_out) + " of " + std::to_string(corners.size() / 4) + " faces are turned over");
            check(least == 0 && most > PotLine::kBlack, who + "from its foot down into its mouth");
        }
    }
}

// Look at the same turned pot twice. In between, the player has lifted another one so far that we see straight into it.
// That view has fewer faces. Leaving its count on the first one lets the black inside show through the near side of the gold.
void test_rim() {
    constexpr int kSide = 120;
    Graphics graphics;
    std::string error;
    if (!test::open_context(kSide, kSide) || !graphics.start(test::find, error)) return check(false, "a drawing of a pot: " + error);
    ShaderSet shaders(graphics);
    shaders.choose(Quality::kFull);
    const int canvas = graphics.add_surface(kSide, kSide);
    const auto& shape = PotLine::profile();
    const auto& ring = shape.ring;
    const auto setting = [](double x) { return static_cast<float>(x); };
    TiltedCamera camera;
    KeptCells kept;
    std::vector<Stand> stands(1);
    Stand& pot = stands.front();
    pot.form = &*std::find_if(std::begin(kFormTable), std::end(kFormTable), [](const Form& form) { return form.shape == ThingShape::kPot; });
    pot.left = 2;
    pot.spot.y = 20;
    const PotForm own = PotForm::of(1, 120, 134);
    pot.pot = &own;
    SolidThings bodies(graphics);
    const auto draw = [&](Turn turn) {
        pot.turn = turn;
        bodies.lay(stands, camera, kept);
        graphics.set_target(canvas);
        graphics.clear(0);
        graphics.set_view(0, 0, 20, 20, {0, 0, kSide, kSide});  // six screen pixels for one of the game
        Matrix tilt;
        tilt.at[5] = setting(kTowardsZ);
        tilt.at[9] = -setting(kTowardsY);
        graphics.set_matrix(Graphics::kWorld, tilt);
        graphics.set_shader(shaders[ShaderSet::kPaintedThing]);
        put(graphics, "EyeAt", {10, 560, 830});
        put(graphics, "Pixels", {60, 2, 1});
        put(graphics, "Strength", {1, 1, 1, 0});
        put(graphics, "Least", {0, 0, 0, 1});
        put(graphics, "PotBall", {setting(shape.ball.high), setting(shape.ball.across), setting(shape.ball.across / shape.ball.up)});
        put(graphics, "PotRing", {setting(ring.wide), setting(ring.high), setting(ring.across * ring.across), setting(ring.up * ring.up)});
        bodies.draw(pot, camera, graphics.plain().texture, SolidThings::kSeen);
        graphics.set_shader(-1);
        graphics.reset_target();
        graphics.submit();
        std::vector<uint8_t> pixels(kSide * kSide * 4);
        graphics.read(canvas, {0, 0, kSide, kSide}, pixels.data());
        return pixels;
    };
    for (const bool fine : {false, true}) {
        bodies.open(fine);
        bodies.enter(1, false, 0, 0);
        pot.rocks = false;
        const Turn first = turn_around({1, 0, 0}, 0.06);
        const auto before = draw(first);
        draw(turn_around({1, 0, 0}, -0.22));
        check(before == draw(first), "the same tilted pot after looking straight into another one");
        // The hole and the neck have less than 68 of red in this light. Even in shade, the belly and gold have more.
        // Along the middle from the back to the front: gold, the hole, gold again, the dark neck, the belly and the line at its foot.
        int rim = 0, foot = 0, missing = 0;
        const auto measure = [&](const Turn& turn) {
            const auto pixels = draw(turn);
            for (int x = kSide / 2 - 2; x <= kSide / 2 + 2; x++) {
                const auto red = [&](int y) { return pixels[static_cast<size_t>((y * kSide + x) * 4)]; };
                int y = 0;
                while (y < kSide && red(y) <= 68) y++;
                while (y < kSide && red(y) > 68) y++;
                while (y < kSide && red(y) <= 68) y++;
                while (y < kSide && red(y) > 68) y++;
                const int start = y;
                while (y < kSide && red(y) <= 68) y++;
                rim = std::max(rim, y - start);
                missing += y == kSide;
                y = kSide - 1;
                while (y >= 0 && !pixels[static_cast<size_t>((y * kSide + x) * 4 + 3)]) y--;
                missing += y < 0;
                const int bottom = y;
                while (y >= 0 && red(y) <= 68) y--;
                foot = std::max(foot, bottom - y);
            }
        };
        for (int side = 0; side < 8; side++) {
            const double angle = side * 0.7853981633974483;
            const Vector axis{std::cos(angle), std::sin(angle), 0};
            pot.rocks = true;
            for (int step = 0; step < Rocking::kLasts; step++) measure(turn_around(axis, Rocking::kMost * Rocking::swing(step, Rocking::kSwings)));
            pot.rocks = false;
            for (int tilt = 1; tilt <= 32; tilt++) measure(turn_around(axis, tilt * 0.01));
        }
        check(missing == 0 && rim > 0 && rim <= 7 && foot > 0 && foot <= 4,
              "at six times the size, dark rows under the lip " + std::to_string(rim) + ", at the foot " + std::to_string(foot) + ", gaps " + std::to_string(missing));
        bodies.close();
    }
    graphics.stop();
    test::close_context();
}

// Which side is in front is the business of the shader (`Phase`), so all of them have the same corners. In colours each is turned by itself.
void test_same() {
    for (const int floor : kFloors) {
        const PotForm one = PotForm::of(floor, 8, 40), other = PotForm::of(floor, 56, 40);
        for (double way = 0; way < PotLine::kAll; way += 0.7) {
            const PotForm::Spot a = one.at(0.3, way), b = other.at(0.3 + static_cast<double>(one.turned - other.turned) / PotForm::kSides, way);
            check(length(a.at - b.at) < 1e-9 && length(a.faces - b.faces) < 1e-9, "a pot is like any other");
        }
    }
}

}  // namespace

int main() {
    open_models();
    test_forms();
    test_wall();
    test_fields();
    test_bodies();
    test_painted();
    test_same();
    test_rim();
    return result();
}
