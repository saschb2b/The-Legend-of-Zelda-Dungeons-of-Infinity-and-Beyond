// Clay pots (view/pot_form.h, pot_paint.h, pots.h): the same one at the same place, no two alike, closed on all sides, and what one knows a pot by is on each of
// them. Their pictures come one after the other (view/pot_pictures.h).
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
#include "view/pot_pictures.h"
#include "view/pots.h"

using namespace beyond;

namespace {

constexpr double kPi = 3.14159265358979323846;
constexpr int kFloors[] = {1, 2, 3, 5, 6, 8, 9};  // where the game has some

// --- Forms -----------------------------------------------------------------------------------------------------------

void test_forms() {
    std::set<int> names;
    std::set<std::tuple<int, int, long, long>> all;
    int places = 0;
    for (int column = 0; column < 60; column++) {
        for (int row = 0; row < 45; row++) {
            const double x = 16 * column + 8, y = 16 * row + 8;
            const PotForm form = PotForm::of(1, x, y), again = PotForm::of(1, x, y);
            check(form.name == again.name && form.number == again.number && form.turned == again.turned && form.wide == again.wide && form.high == again.high, "the same place has the same pot");
            check(std::fabs(form.wide - 1) <= 0.04 && std::fabs(form.high - 1) <= 0.05 && std::hypot(form.rises_x, form.rises_y) <= std::tan(2.01 * kPi / 180), "it is a pot like the others");
            check(form.number >= 0 && form.number < PotKind::kKinds && form.turned >= 0 && form.turned < PotForm::kSides, "and shows one of the pictures");
            names.insert(form.name);
            all.insert({form.number, form.turned, std::lround(form.wide * 1000), std::lround(form.high * 1000)});
            places++;
            for (int near = 0; near < 25; near++) {
                const int aside = near % 5 - 2, down = near / 5 - 2;
                if (near != 12 && column >= 2 && row >= 2) check(PotForm::of(1, x + 16 * aside, y + 16 * down).number != form.number, "two that stand beside each other show two pictures");
            }
        }
    }
    check(static_cast<int>(names.size()) == places, "each has a name of its own");
    check(static_cast<int>(all.size()) > places * 99 / 100, "and no two are the same");
}

void test_kinds() {
    for (const int floor : kFloors) {
        int chips = 0, cracks = 0, bald = 0, clouds = 0, carved[3] = {};
        for (int number = 0; number < PotKind::kKinds; number++) {
            const PotKind kind = PotKind::of(floor, number);
            chips += kind.chip >= 0, cracks += kind.crack >= 0, bald += kind.bald >= 0, clouds += kind.cloud >= 0;
            carved[kind.carving]++;
            check(kind.tongues >= 7 && kind.tongues <= 10, "the slip has run down in some places");
            check(kind.chip < 0 || (kind.chip_deep > 0.3 && kind.chip_deep < 0.7), "a chip is small");
        }
        const std::string who = "floor " + std::to_string(floor) + ": ";
        check(chips == (floor == 3 ? 4 : 2) && cracks == 2 && bald == 3 && clouds == 1, who + "a few are chipped, cracked, bald and smoked");
        check(carved[PotKind::kRings] == 6 && carved[PotKind::kWave] == 4 && carved[PotKind::kTwoLines] == 2, who + "half of them have nothing but the rings of the wheel");
    }
    check(2 * PotKind::kChipHalf * 2 * kPi * PotLine::at(PotLine::kLip).wide < 1.05, "no chip is wider than a pixel");
}

void test_wall() {
    for (double way = 1.2; way < 11; way += 0.1) {
        const PotLine::Spot outside = PotLine::at(way), inside = PotLine::at(PotLine::inside_of(way));
        const double thick = std::hypot(outside.wide - inside.wide, outside.high - inside.high);
        check(thick > 0.55 && thick < 1.15, "its wall is " + std::to_string(thick) + " thick at " + std::to_string(way));
        check(inside.wide < outside.wide, "and is inside of it");
    }
    double widest = 0, at = 0;
    for (double way = 0; way < PotLine::kAll; way += 0.05) {
        if (PotLine::at(way).wide > widest) widest = PotLine::at(way).wide, at = PotLine::at(way).high;
    }
    check(std::fabs(2 * widest - 12) < 0.2 && at > PotLine::at(PotLine::kNeck).high / 2 + 0.8, "it is a ball 12 wide, and widest above its middle, not " + std::to_string(2 * widest) + " and " + std::to_string(at));
}

// --- Bodies ----------------------------------------------------------------------------------------------------------

void test_bodies() {
    for (const int floor : kFloors) {
        for (int place = 0; place < 6; place++) {
            const PotForm form = PotForm::of(floor, 8 + 48 * place, 40);
            for (const bool fine : {true, false}) {
                SolidPlace where;
                where.rows = 16;
                ShapeFaces shape;
                add_pot(where, form, fine, shape);
                std::vector<Corner> corners = shape.seen;
                corners.insert(corners.end(), shape.behind.begin(), shape.behind.end());
                // Each edge belongs to two faces, which go along it in opposite ways.
                using Spot = std::tuple<long, long, long>;
                std::map<std::pair<Spot, Spot>, int> edges;
                const auto spot = [](const Corner& corner) { return Spot{std::lround(corner.x * 200), std::lround(corner.y * 200), std::lround(corner.z * 200)}; };
                for (size_t i = 0; i + 3 < corners.size(); i += 4) {
                    constexpr size_t kAroundIt[] = {0, 1, 3, 2};
                    for (size_t k = 0; k < 4; k++) {
                        const Spot from = spot(corners[i + kAroundIt[k]]), to = spot(corners[i + kAroundIt[(k + 1) % 4]]);
                        if (from != to) edges[{from, to}]++;
                    }
                }
                int open = 0;
                for (const auto& [edge, count] : edges) {
                    const auto back = edges.find({edge.second, edge.first});
                    open += count != 1 || back == edges.end() || back->second != 1;
                }
                const std::string who = "floor " + std::to_string(floor) + ", pot " + std::to_string(place) + (fine ? ": " : ", coarse: ");
                check(open == 0, who + "it is closed, but " + std::to_string(open) + " edges are not");
                check(corners.size() / 2 <= (fine ? 760 : 190), who + "it has " + std::to_string(corners.size() / 2) + " triangles");
            }
        }
    }
}

// --- Pictures --------------------------------------------------------------------------------------------------------

double light_of(uint32_t colour) { return (0.299 * (colour & 255) + 0.587 * (colour >> 8 & 255) + 0.114 * (colour >> 16 & 255)) / 255; }

struct Painted {
    explicit Painted(int floor, int number_, bool fine_) : paint(floor, fine_), number(number_), fine(fine_), colours(static_cast<size_t>(paint.wide() * paint.tall())), skin(colours.size()) {
        paint.paint(number, colours.data(), skin.data(), paint.wide());
    }
    size_t at(double angle, double way) const {
        const PotPaint::Place place = PotPaint::wall(0, angle, way);
        const double texel = fine ? 1 : 2;
        const int column = static_cast<int>(place.u * PotPaint::kUnit / texel), row = static_cast<int>(place.v * PotPaint::kUnit / texel);
        return static_cast<size_t>(std::clamp(row, 0, paint.tall() - 1) * paint.wide() + std::clamp(column, 0, paint.wide() - 1));
    }
    // As the shader shows it: what lies deep has less light (depth_there in skin_shaders.h). The lighter qualities know nothing of that.
    double seen(double angle, double way) const {
        const size_t i = at(angle, way);
        const double deep = std::clamp((0.47 - (skin[i] >> 16 & 255) / 255.0) * 2.2, 0.0, 1.0);
        return light_of(colours[i]) * (fine ? 1 - 0.22 * deep : 1);
    }
    double shine(double angle, double way) const { return 1 - std::clamp((0.47 - (skin[at(angle, way)] >> 16 & 255) / 255.0) * 2.2, 0.0, 1.0); }

    PotPaint paint;
    int number;
    bool fine;
    std::vector<uint32_t> colours, skin;
};

void test_pictures_of(int floor, int number, bool fine) {
    constexpr int kAround = 96;
    const Painted pot(floor, number, fine);
    const PotKind kind = PotKind::of(floor, number);
    const std::string who = "floor " + std::to_string(floor) + ", picture " + std::to_string(number) + (fine ? ": " : ", coarse: ");
    const double slip_of_the_game = light_of(0x5078a8);
    double gold = 0, slip = 0, raw = 0, groove = 0, brightest = 0;
    std::vector<double> ends;
    for (int i = 0; i < kAround; i++) {
        const double angle = (i + 0.5) / kAround;
        gold += pot.seen(angle, 14.6) / kAround, slip += pot.seen(angle, 8.4) / kAround, raw += pot.seen(angle, 2.6) / kAround, groove += pot.seen(angle, 11.35) / kAround;
        for (double way = 0.2; way < PotLine::kMouth; way += 0.15) brightest = std::max(brightest, pot.seen(angle, way));
        for (double way = 0.2; way < PotLine::kEdge; way += 0.15) {
            if (floor == 9 ? way > 4.4 : pot.shine(angle, way) > 0.35) continue;  // a tongue. Clay in the temple is wet, and shines as well
            check(pot.seen(angle, way) < slip_of_the_game, who + "nothing on its raw half is as light as the slip: " + std::to_string(pot.seen(angle, way)) + " at " + std::to_string(way));
        }
        check(pot.shine(angle, 2.6) < (floor == 9 ? 0.75 : 0.45), who + "nor does it shine like the glaze");
        check(pot.shine(angle, 8.4) > 0.55, who + "the belt is glazed");
        // So far down the slip has run at this place: where it gets darker
        double end = 9;
        while (end > 2 && pot.seen(angle, end) > (slip + raw) / 2 * kAround / (i + 1)) end -= 0.05;
        ends.push_back(end);
    }
    check(gold > slip + 0.01 && slip > raw + 0.08 && raw > groove + 0.04, who + "gold, slip and clay are each darker than the one above, and the groove is darker than all of them: " + std::to_string(gold) + ", " +
          std::to_string(slip) + ", " + std::to_string(raw) + ", " + std::to_string(groove));
    check(brightest < 0.78, who + "no white is painted on it");
    double shallow = 99, deep = 0;
    for (size_t i = 10; i < ends.size(); i++) shallow = std::min(shallow, PotLine::kEdge - ends[i]), deep = std::max(deep, PotLine::kEdge - ends[i]);
    if (kind.cloud < 0) check(shallow < 0.9 && deep > 1 && deep < 3.4, who + "its slip ends in tongues, " + std::to_string(shallow) + " to " + std::to_string(deep) + " long");
    // Gold runs all around, but for a bald spot and a chip.
    int closed = 0;
    for (int i = 0; i < kAround; i++) {
        double lightest = 0;
        for (double way = 13.4; way < 15.6; way += 0.1) lightest = std::max(lightest, pot.seen((i + 0.5) / kAround, way));
        closed += lightest > 0.8 * slip_of_the_game;
    }
    check(closed == kAround, who + "the ring of its lip is closed, " + std::to_string(closed) + " of " + std::to_string(kAround));
    // Where its left end meets its right one it goes on, and nothing of its neighbours is seen in a smaller picture of it.
    const int margin = PotPaint::kMargin / (fine ? 1 : 2), around = PotPaint::kAround / (fine ? 1 : 2);
    double off = 0;
    for (int row = 0; row < (PotPaint::kOutside + PotPaint::kInside + 3 * PotPaint::kMargin) / (fine ? 1 : 2); row++) {
        for (int i = 0; i < 2 * margin; i++) {
            const auto light = [&](int column) { return light_of(pot.colours[static_cast<size_t>(row * pot.paint.wide() + column)]); };
            off = std::max(off, std::fabs(light(i) - light(i + around)));
        }
    }
    check(off < 0.01, who + "its picture closes around it, but for " + std::to_string(off));
}

void test_pictures() {
    for (const int floor : kFloors) {
        std::set<std::vector<uint32_t>> all;
        for (int number = 0; number < PotKind::kKinds; number++) {
            for (const bool fine : {true, false}) test_pictures_of(floor, number, fine);
            all.insert(Painted(floor, number, false).colours);
        }
        check(static_cast<int>(all.size()) == PotKind::kKinds, "no two pictures of a floor are the same");
    }
    for (int number = 0; number < PotKind::kKinds; number++) {
        const double left = number % PotPaint::kColumns * PotPaint::kWide / PotPaint::kUnit, top = number / PotPaint::kColumns * PotPaint::kTall / PotPaint::kUnit;
        const auto is_in_it = [&](const PotPaint::Place& place) { return place.u > left && place.u < left + PotPaint::kWide / PotPaint::kUnit && place.v > top && place.v < top + PotPaint::kTall / PotPaint::kUnit; };
        for (const double angle : {0.0, 0.5, 1.0}) {
            for (double way = 0; way <= PotLine::kAll; way += 0.1) check(is_in_it(PotPaint::wall(number, angle, way)), "every place of it shows its own picture");
        }
        check(is_in_it(PotPaint::broken(number, 0, 0)) && is_in_it(PotPaint::broken(number, 30, 1)), "and so do its broken edges");
    }
}

// Nobody waits for the pictures that nobody sees.
void test_one_after_the_other() {
    if (!test::open_context(16, 16)) return;
    Graphics graphics;
    std::string error;
    const bool starts = graphics.start(test::find, error);
    check(starts, "graphics start: " + error);
    if (!starts) return test::close_context();
    PotPictures pictures(graphics);
    pictures.open(true);
    pictures.enter(1);
    pictures.need(3);
    pictures.need(3);
    int more = 0;
    while (!pictures.has_all() && more < 100) pictures.paint_next(), more++;
    check(more == PotKind::kKinds - 1, "one follows with every picture of the game, " + std::to_string(more));
    pictures.enter(1);
    check(pictures.has_all(), "they stay for all of the floor");
    pictures.enter(2);
    check(!pictures.has_all(), "and the next one has its own");
    pictures.close();
    graphics.stop();
    test::close_context();
}

}  // namespace

int main() {
    test_forms();
    test_kinds();
    test_wall();
    test_bodies();
    test_pictures();
    test_one_after_the_other();
    return result();
}
