// Bodies of pots, blocks, carts and machines (view/thing_shapes.h) and those of chests (view/chest.h).
#include <algorithm>
#include <cmath>
#include <limits>
#include <string>
#include <vector>

#include "system_checks.h"
#include "view/chest.h"
#include "view/forms.h"
#include "view/thing_shapes.h"

using namespace beyond;

namespace {

constexpr double kFar = std::numeric_limits<double>::infinity();

const char* name_of(ThingShape shape) {
    constexpr const char* kNames[kThingShapes] = {
        "nothing", "a pot", "a skull", "a block", "a plate", "spikes", "a torch", "a switch", "an orb",
        "a cart that rolls away", "the same, shaken", "a cart that rolls to the side", "the same, shaken", "a tent", "firewood", "a video game", "a game of cards", "a claw machine",
        "a pop machine", "a pool table", "a roller", "a sign", "a door",
    };
    return kNames[static_cast<int>(shape)];
}

// One can look between their spikes, wheels and legs.
bool has_gaps(ThingShape shape) {
    switch (shape) {
        case ThingShape::kSpikes:
        case ThingShape::kCartAlong:
        case ThingShape::kCartAlongShaken:
        case ThingShape::kCartAcross:
        case ThingShape::kCartAcrossShaken:
        case ThingShape::kFirewood:
        case ThingShape::kPokerCabinet:
        case ThingShape::kPoolTable:
        case ThingShape::kRoller: return true;
        default: return false;
    }
}

ShapeFaces make(const Form& form, int detail) {
    SolidPlace place;
    place.rows = form.rows();
    ShapeFaces faces;
    if (form.shape == ThingShape::kRoller) add_roller(form.width, form.height, static_cast<double>(form.turned) / Form::kTurns, form.frame, place, detail, faces);
    else add_shape(form.shape, place, detail, faces);
    return faces;
}

double way(uint32_t colour, int byte) { return (static_cast<double>(colour >> 8 * byte & 0xff) - 128) / 127; }

// What the camera sees of a body, in small cells.
class Picture {
public:
    explicit Picture(const std::vector<Corner>& corners) : cells_(kSide * kSide) {
        for (size_t i = 0; i + 3 < corners.size(); i += 4) {
            draw(corners[i], corners[i + 1], corners[i + 2]);
            draw(corners[i + 1], corners[i + 3], corners[i + 2]);
        }
    }
    // Cells without anything that have something on all four sides.
    int holes() const {
        int found = 0;
        const auto is_covered = [&](int column, int row, int across, int down) {
            for (; column >= 0 && row >= 0 && column < kSide && row < kSide; column += across, row += down) {
                if (at(column, row).nearest > -kFar) return true;
            }
            return false;
        };
        for (int row = 0; row < kSide; row++) {
            for (int column = 0; column < kSide; column++) {
                found += at(column, row).nearest <= -kFar && is_covered(column, row, 1, 0) && is_covered(column, row, -1, 0) &&
                    is_covered(column, row, 0, 1) && is_covered(column, row, 0, -1);
            }
        }
        return found;
    }
    // How many show something that is more than `much` behind something else.
    int wrong(double much) const {
        return static_cast<int>(std::count_if(cells_.begin(), cells_.end(), [&](const Cell& cell) { return cell.last < cell.nearest - much; }));
    }
    int covered() const {
        return static_cast<int>(std::count_if(cells_.begin(), cells_.end(), [](const Cell& cell) { return cell.nearest > -kFar; }));
    }

private:
    static constexpr int kSide = 240;
    static constexpr double kFine = 0.2;
    struct Cell {
        double last = -kFar, nearest = -kFar;
    };
    struct Spot {
        double x, y, near;
    };
    static Spot spot(const Corner& corner) {
        return {static_cast<double>(corner.x) + 2, corner.y * kTowardsZ - corner.z * kTowardsY + 42, corner.y * kTowardsY + corner.z * kTowardsZ};
    }
    const Cell& at(int column, int row) const { return cells_[static_cast<size_t>(row * kSide + column)]; }

    void draw(const Corner& a, const Corner& b, const Corner& c) {
        const Spot p = spot(a), q = spot(b), r = spot(c);
        const double area = (q.x - p.x) * (r.y - p.y) - (r.x - p.x) * (q.y - p.y);
        if (std::fabs(area) < 1e-6) return;
        const auto first = [](double value) { return std::clamp(static_cast<int>(value / kFine) - 1, 0, kSide - 1); };
        for (int row = first(std::min({p.y, q.y, r.y})); row <= first(std::max({p.y, q.y, r.y}) + 2 * kFine); row++) {
            for (int column = first(std::min({p.x, q.x, r.x})); column <= first(std::max({p.x, q.x, r.x}) + 2 * kFine); column++) {
                const double x = (column + 0.5) * kFine, y = (row + 0.5) * kFine;
                const double second = ((x - p.x) * (r.y - p.y) - (r.x - p.x) * (y - p.y)) / area,
                    third = ((q.x - p.x) * (y - p.y) - (x - p.x) * (q.y - p.y)) / area;
                if (second < 0 || third < 0 || second + third > 1) continue;
                Cell& cell = cells_[static_cast<size_t>(row * kSide + column)];
                cell.last = p.near + (q.near - p.near) * second + (r.near - p.near) * third;
                cell.nearest = std::max(cell.nearest, cell.last);
            }
        }
    }

    std::vector<Cell> cells_;
};

void test_body(const Form& form, int detail) {
    const ShapeFaces faces = make(form, detail);
    const std::string who = std::string(name_of(form.shape)) + " in " + std::to_string(detail) + " pieces: ";
    check(!faces.seen.empty() && !faces.behind.empty() && !faces.mirrored.empty(), who + "it has all its sides");
    check(faces.seen.size() % 4 == 0 && faces.behind.size() % 4 == 0 && faces.mirrored.size() % 4 == 0, who + "of four corners each");
    check(faces.feet.size() == 1, who + "it stands on the floor");
    double lowest = kFar, highest = 0, left = kFar, right = -kFar, back = 0, front = -kFar;
    bool inside = true, turned = true;
    const auto look = [&](const std::vector<Corner>& corners) {
        for (size_t i = 0; i < corners.size(); i++) {
            const Corner& corner = corners[i];
            lowest = std::min<double>(lowest, corner.z), highest = std::max<double>(highest, corner.z);
            left = std::min<double>(left, corner.x), right = std::max<double>(right, corner.x);
            back = std::min<double>(back, corner.y), front = std::max<double>(front, corner.y);
            inside = inside && corner.u > 0 && corner.u < form.width && corner.v > 0 && corner.v < form.rows();
        }
    };
    look(faces.seen);
    look(faces.behind);
    for (size_t i = 0; i + 3 < faces.seen.size(); i += 4) {
        double most = -1;
        for (size_t k = i; k < i + 4; k++) {
            const double across = way(faces.seen[k].colour, 0), down = way(faces.seen[k].colour, 1);
            most = std::max(most, down * kTowardsY + std::sqrt(std::max(1 - across * across - down * down, 0.0)) * kTowardsZ);
        }
        turned = turned && most > -0.1;
    }
    check(inside, who + "it shows its picture and nothing beside it");
    check(turned, who + "what the camera sees turns to it");
    check(std::fabs(lowest) < 0.01 && highest > 6 && highest < form.rows() + 2, who + "it stands on the floor and is as high as it looks");
    const double aside = form.shape == ThingShape::kRoller ? 2.5 : 0.5;  // its spikes
    check(left > -aside && right < form.width + aside && front < 2.5 && back > -form.rows() - aside, who + "and it stays on its place");
    const Picture picture(faces.seen);
    check(picture.covered() > form.width * form.rows() * 25 * 2 / 5, who + "it fills its picture");
    if (!has_gaps(form.shape)) check_same(picture.holes(), 0, who + "one cannot look through it");
    check(picture.wrong(0.6) * 100 < picture.covered(), who + "what is behind is drawn before, not in " + std::to_string(picture.wrong(0.6)) + " of " + std::to_string(picture.covered()));
}

void test_forms() {
    int shaped = 0;
    for (const Form& form : kFormTable) {
        if (form.shape == ThingShape::kNone) {
            const bool is_chest = std::string(form.object).find("Treasure") != std::string::npos;
            check((form.count_parts() > 0 || is_chest) && form.rows() > 0, std::string(form.object) + " is made of parts");
            continue;
        }
        shaped++;
        // Those have a test of their own (view_houses.cpp).
        if (form.shape == ThingShape::kStoreSign || form.shape == ThingShape::kHouseDoor) continue;
        check(form.count_parts() == 0 && form.rows() > 0 && form.rows() <= form.height, std::string(form.object) + " has a foot in its picture");
        for (const int detail : {kCoarseShapes, kFineShapes}) test_body(form, detail);
        const Form sold = form_with_price(form);
        check(sold.aside == Form::kAside && sold.width == form.width + 2 * Form::kAside && sold.rows() == form.rows() && sold.height > sold.rows(),
              std::string(form.object) + " with a price lies in the middle of a wider picture");
    }
    check(shaped >= kThingShapes - 1 - 5, "every shape belongs to something");
    check(shaped > 15, "most things have a shape of their own");
}

double top_of(const ShapeFaces& faces) {
    const auto lower = [](const Corner& a, const Corner& b) { return a.z < b.z; };
    return std::max_element(faces.seen.begin(), faces.seen.end(), lower)->z;
}

void test_carts() {
    for (const bool across : {false, true}) {
        const Form still = form_of_cart(across, false), shaken = form_of_cart(across, true);
        for (const int detail : {kCoarseShapes, kFineShapes}) {
            test_body(still, detail);
            test_body(shaken, detail);
        }
        check(top_of(make(still, 3)) > top_of(make(shaken, 3)) + 0.5, "a cart that is shaken is lower for a moment");
        check(still.shape != shaken.shape && still.width == 16 && still.rows() == 20, "and as large as its picture");
    }
}

// Every kind of chest with its lid shut, on its way and open.
void test_chests() {
    constexpr int kSteps = 16;
    for (const ChestKind& kind : kChestTable) {
        for (int step = 0; step <= kSteps; step++) {
            const std::string who = std::string(kind.sprite) + " after " + std::to_string(step) + " steps: ";
            ShapeFaces faces;
            add_chest(kind, step / static_cast<double>(kSteps), faces);
            check(!faces.seen.empty() && !faces.behind.empty() && !faces.mirrored.empty() && faces.feet.size() == 1, who + "it has all its sides");
            bool on_picture = true, stands = true;
            double highest = 0;
            for (const std::vector<Corner>* const list : {&faces.seen, &faces.behind, &faces.mirrored}) {
                on_picture = on_picture && list->size() % 4 == 0;
                for (const Corner& corner : *list) {
                    on_picture = on_picture && corner.u > 0 && corner.u < kChestPaintWide && corner.v > 0 && corner.v < kChestPaintTall;
                    stands = stands && corner.z > -0.01 && corner.x > -1 && corner.x < kind.wide + 1.0 && corner.y < 2 && corner.y > -kind.deep - kind.high;
                    highest = std::max<double>(highest, corner.z);
                }
            }
            check(on_picture, who + "its paint is on the picture");
            check(stands && highest < 2.2 * kind.high, who + "it stays on its place");
            const Picture picture(faces.seen);
            check(picture.wrong(0.8) * 40 < picture.covered(), who + "what is behind is drawn before, not in " + std::to_string(picture.wrong(0.8)) + " of " + std::to_string(picture.covered()));
            if (step == 0 && kind.bow == ChestKind::kPaints) check(picture.holes() < 4, who + "one cannot look through it, but at " + std::to_string(picture.holes()) + " places");
        }
    }
    const Pixels paint = paint_chests();
    check(paint.width == kChestPaintWide && paint.height == kChestPaintTall && paint.rgba.size() == static_cast<size_t>(4 * kChestPaintWide * kChestPaintTall), "their paint has its size");
}

// It is drawn from another place of the texture and of the room.
void test_place() {
    ShapeFaces here, there;
    SolidPlace place;
    place.rows = 16;
    add_shape(ThingShape::kBlock, place, 4, here);
    place.x = place.u = 16;
    place.y = 5;
    place.v = 100;
    place.flags = kFlames;
    add_shape(ThingShape::kBlock, place, 4, there);
    bool same = here.seen.size() == there.seen.size() && here.feet[0].x + 16 == there.feet[0].x && here.feet[0].y + 5 == there.feet[0].y;
    const auto near = [](float a, float b) { return std::fabs(a - b) < 0.001f; };
    for (size_t i = 0; same && i < here.seen.size(); i++) {
        const Corner &a = here.seen[i], &b = there.seen[i];
        same = near(a.x + 16, b.x) && near(a.y + 5, b.y) && near(a.z, b.z) && near(a.u + 16, b.u) && near(a.v + 100, b.v) &&
            (a.colour | static_cast<uint32_t>(kFlames) << 24) == b.colour;
    }
    check(same, "a body looks the same wherever it stands");
    ShapeFaces nothing;
    add_shape(ThingShape::kNone, place, 4, nothing);
    check(nothing.seen.empty() && nothing.feet.empty(), "what has no shape has no body");
}

// It rolls as far as it goes.
void test_rollers() {
    for (const double rolled : {0.0, 3.0, 100.4}) {
        for (const int detail : {kCoarseShapes, kFineShapes}) {
            test_body(form_of_roller(40, 12, rolled, 0), detail);
            test_body(form_of_roller(12, 40, rolled, 1), detail);
        }
    }
    int most = 0;
    for (int way = 0; way < 40; way++) {
        const int turned = form_of_roller(40, 12, way * 0.5, 0).turned, next = form_of_roller(40, 12, way * 0.5 + 0.5, 0).turned;
        most = std::max(most, (turned - next + Form::kTurns) % Form::kTurns);
    }
    check(most == 1, "and does not jump");
}

}  // namespace

int main() {
    test_forms();
    test_chests();
    test_carts();
    test_rollers();
    test_place();
    return result();
}
