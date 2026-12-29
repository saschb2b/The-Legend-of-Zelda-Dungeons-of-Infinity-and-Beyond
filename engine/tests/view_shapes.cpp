// Bodies of pots, blocks, carts and machines (view/thing_shapes.h) and those of chests (view/chest.h).
#include <algorithm>
#include <cmath>
#include <limits>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "system_checks.h"
#include "view/all_around.h"
#include "view/arcade_fair.h"
#include "view/arcade_scenes.h"
#include "view/atlas.h"
#include "view/chest.h"
#include "view/forms.h"
#include "view/matter.h"
#include "view/mine_carts.h"
#include "view/paint_box.h"
#include "view/props.h"
#include "view/snow_globes.h"
#include "view/solids.h"
#include "view/still_things.h"
#include "view/switch_walls.h"
#include "view/thing_shapes.h"
#include "view/wood_grain.h"

#include "tests/model_pack.h"

using namespace beyond;

namespace {

constexpr double kFar = std::numeric_limits<double>::infinity();

const char* name_of(ThingShape shape) {
    constexpr const char* kNames[kThingShapes] = {
        "nothing", "a pot", "a skull", "a block", "a plate", "spikes", "a torch", "a switch", "an orb",
        "a cart that rolls away", "a cart that rolls to the side", "a tent", "firewood", "a video game", "a game of cards", "a claw machine",
        "a pop machine", "a pool table", "a roller", "a sign over a door", "a door", "a sign on a post", "a block with a lock", "a rock with gems", "a pinball table",
        "a race", "its seat", "a stage", "a rain of balls", "a round table", "a small table", "a stool", "prizes", "a post with a fairy", "the tubes of a porch",
        "a television", "a ring for rods", "a globe with a snowman", "a globe with a tree", "the stand of a globe", "the face of Medusa", "a cannon", "a statue that watches",
        "its eye", "a post of the last gate", "a rod in its ring", "the knob of a switch", "a wall that sinks", "a tower with a bell", "its bell", "its puck",
        "a cucco to ride", "its wing", "a bound book", "a pool table with a game on it", "a table of ice",
    };
    return kNames[static_cast<int>(shape)];
}

// One can look between their spikes, gems, wheels and legs.
bool has_gaps(ThingShape shape) {
    switch (shape) {
        case ThingShape::kSpikes:
        case ThingShape::kSwitch:
        case ThingShape::kGemRock:
        case ThingShape::kCartAlong:
        case ThingShape::kCartAcross:
        case ThingShape::kFirewood:
        case ThingShape::kPokerCabinet:
        case ThingShape::kPoolTable:
        case ThingShape::kPoolTablePlayed:
        case ThingShape::kPinball:
        case ThingShape::kFairyPost:
        case ThingShape::kTelevision:
        case ThingShape::kCannon:
        case ThingShape::kBeamos:
        case ThingShape::kGatePost:
        case ThingShape::kRod:
        case ThingShape::kRoller: return true;
        default: return false;
    }
}

ShapeFaces make(const Form& form, int detail) {
    SolidPlace place;
    place.rows = form.rows();
    ShapeFaces faces;
    if (form.shape == ThingShape::kRoller) add_roller(form.width, form.height, static_cast<double>(form.turned) / Form::kTurns, form.frame, place, detail, faces);
    else if (form.shape == ThingShape::kSwitchWall) add_switch_wall({form.width, form.height, (form.turned & 1) != 0, (form.turned & 2) != 0, form.frame}, place, detail == kFineShapes, faces);
    else add_shape(form.shape, place, detail, faces, form.frame);
    // Here nobody asks how wood has grown (view/wood_grain.h).
    for (std::vector<Corner>* const some : {&faces.seen, &faces.behind, &faces.mirrored}) std::transform(some->begin(), some->end(), some->begin(), WoodGrain::without);
    return faces;
}

// A part of some pictures is drawn again on the canvas (arcade_scenes.h).
bool is_on_front(const Corner& corner) {
    constexpr double kNear = 0.05;
    for (const ArcadeScenes::Front front : {ArcadeScenes::kClaw, ArcadeScenes::kCans, ArcadeScenes::kTitle, ArcadeScenes::kWord}) {
        const Area& all = ArcadeScenes::all_of(front);
        const Modeller::Picture there = ArcadeScenes::front(front, {static_cast<double>(all.x), static_cast<double>(all.y), static_cast<double>(all.x + all.width), static_cast<double>(all.y + all.height)});
        if (corner.u > there.left - kNear && corner.u < there.right + kNear && corner.v > there.top - kNear && corner.v < there.bottom + kNear) return true;
    }
    return false;
}

// It shows its picture, or has the colour of one pixel of that or of the paint box (modeller.h, paint_box.h).
bool is_on(const Corner& corner, const Form& form) {
    const double row = corner.v >= Modeller::kPlain ? corner.v - Modeller::kPlain : corner.v, column = corner.u - Props::kOnCanvas;
    if (column >= 0) return is_on_front(corner) || (column < (row < Atlas::kPaints + PaintBox::kField ? PaintBox::kPerRow : PaintBox::kColours - PaintBox::kPerRow) * PaintBox::kField && row > Atlas::kPaints && row < Atlas::kPaints + PaintBox::kRows * PaintBox::kField);
    return corner.u > 0 && corner.u < form.width && row > 0 && row < form.rows();
}

double way(uint32_t colour, int byte) { return (static_cast<double>(colour >> 8 * byte & 0xff) - 128) / 127; }

// What the camera sees of a body, in small cells.
class Picture {
public:
    explicit Picture(const std::vector<Corner>& corners) : cells_(kColumns * kRows) {
        for (size_t i = 0; i + 3 < corners.size(); i += 4) {
            draw(corners[i], corners[i + 1], corners[i + 2]);
            draw(corners[i + 1], corners[i + 3], corners[i + 2]);
        }
    }
    // Cells without anything that have something on all four sides.
    int holes() const {
        int found = 0;
        const auto is_covered = [&](int column, int row, int across, int down) {
            for (; column >= 0 && row >= 0 && column < kColumns && row < kRows; column += across, row += down) {
                if (at(column, row).nearest > -kFar) return true;
            }
            return false;
        };
        for (int row = 0; row < kRows; row++) {
            for (int column = 0; column < kColumns; column++) {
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
    static constexpr int kColumns = 560, kRows = 320;
    static constexpr double kFine = 0.2;
    struct Cell {
        double last = -kFar, nearest = -kFar;
    };
    struct Spot {
        double x, y, near;
    };
    static Spot spot(const Corner& corner) {
        return {static_cast<double>(corner.x) + 2, corner.y * kTowardsZ - corner.z * kTowardsY + 58, corner.y * kTowardsY + corner.z * kTowardsZ};
    }
    const Cell& at(int column, int row) const { return cells_[static_cast<size_t>(row * kColumns + column)]; }

    void draw(const Corner& a, const Corner& b, const Corner& c) {
        const Spot p = spot(a), q = spot(b), r = spot(c);
        const double area = (q.x - p.x) * (r.y - p.y) - (r.x - p.x) * (q.y - p.y);
        if (std::fabs(area) < 1e-6) return;
        const auto first = [](double value, int cells) { return std::clamp(static_cast<int>(value / kFine) - 1, 0, cells - 1); };
        for (int row = first(std::min({p.y, q.y, r.y}), kRows); row <= first(std::max({p.y, q.y, r.y}) + 2 * kFine, kRows); row++) {
            for (int column = first(std::min({p.x, q.x, r.x}), kColumns); column <= first(std::max({p.x, q.x, r.x}) + 2 * kFine, kColumns); column++) {
                const double x = (column + 0.5) * kFine, y = (row + 0.5) * kFine;
                const double second = ((x - p.x) * (r.y - p.y) - (r.x - p.x) * (y - p.y)) / area,
                    third = ((q.x - p.x) * (y - p.y) - (x - p.x) * (q.y - p.y)) / area;
                if (second < 0 || third < 0 || second + third > 1) continue;
                Cell& cell = cells_[static_cast<size_t>(row * kColumns + column)];
                cell.last = p.near + (q.near - p.near) * second + (r.near - p.near) * third;
                cell.nearest = std::max(cell.nearest, cell.last);
            }
        }
    }

    std::vector<Cell> cells_;
};

void test_body(const Form& form, int detail) {
    const ShapeFaces faces = make(form, detail);
    const std::string who = std::string(name_of(form.shape)) + " (" + std::to_string(form.frame) + ") in " + std::to_string(detail) + " pieces: ";
    check(!faces.seen.empty() && !faces.behind.empty() && !faces.mirrored.empty(), who + "it has all its sides");
    check(faces.seen.size() % 4 == 0 && faces.behind.size() % 4 == 0 && faces.mirrored.size() % 4 == 0, who + "of four corners each");
    const size_t feet = form.shape == ThingShape::kPokerCabinet ? 2 : 1;  // with a stool before it
    check(faces.feet.size() == feet, who + "it stands on the floor");
    double lowest = kFar, highest = 0, left = kFar, right = -kFar, back = 0, front = -kFar;
    bool inside = true, turned = true;
    const auto look = [&](const std::vector<Corner>& corners) {
        for (size_t i = 0; i < corners.size(); i++) {
            const Corner& corner = corners[i];
            lowest = std::min<double>(lowest, corner.z), highest = std::max<double>(highest, corner.z);
            left = std::min<double>(left, corner.x), right = std::max<double>(right, corner.x);
            back = std::min<double>(back, corner.y), front = std::max<double>(front, corner.y);
            inside = inside && is_on(corner, form);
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
    check(inside || form.shape == ThingShape::kPot, who + "it shows its picture and nothing beside it");  // a pot has some of its own (pots.h)
    check(turned, who + "what the camera sees turns to it");
    const bool has_kettle = form.shape == ThingShape::kFirewood;  // on a stick over the fire, which is wider and higher than the drawing of the wood (view/camp.h)
    const double thin = form.shape == ThingShape::kSign ? 2 : has_kettle ? 3 : 0;  // the camera sees less of what is thin and high
    const bool is_knob = form.shape == ThingShape::kKnob;         // low, and only the middle of its picture: the plate around it is there already
    check(std::fabs(lowest) < 0.01 && highest > (is_knob ? 1 : form.shape == ThingShape::kEye ? 3 : 6) && highest < form.rows() + 2 + thin, who + "it stands on the floor and is as high as it looks");
    const double aside = form.shape == ThingShape::kRoller || has_kettle ? 2.8 : 0.5;  // its spikes
    check(left > -aside && right < form.width + aside && front < 2.5 && back > -form.rows() - aside, who + "and it stays on its place");
    const Picture picture(faces.seen);
    check(picture.covered() > form.width * form.rows() * 25 * (is_knob ? 1 : 2) / 5, who + "it fills its picture");
    if (!has_gaps(form.shape)) check_same(picture.holes(), 0, who + "one cannot look through it");
    // Of a hundred. The stones of a rock have grown into each other, and those on a cart have been thrown into each other.
    const int most = form.shape == ThingShape::kGemRock || is_mine_cart(form.shape) ? 3 : 1;
    check(picture.wrong(0.6) * 100 < picture.covered() * most, who + "what is behind is drawn before, not in " + std::to_string(picture.wrong(0.6)) + " of " + std::to_string(picture.covered()));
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
        // Those have a test of their own (view_houses.cpp, view_fair.cpp), or only show what a house looks like behind them.
        if (form.shape == ThingShape::kStoreSign || form.shape == ThingShape::kHouseDoor || form.shape == ThingShape::kArcadePorch || is_fair(form.shape)) continue;
        check(form.count_parts() == 0 && form.rows() > 0 && form.rows() <= form.height, std::string(form.object) + " has a foot in its picture");
        for (const int detail : {kCoarseShapes, kFineShapes}) test_body(form, detail);
        const Form sold = form_with_price(form);
        check(sold.aside == Form::kAside && sold.width == form.width + 2 * Form::kAside && sold.rows() == form.rows() && sold.height > sold.rows(),
              std::string(form.object) + " with a price lies in the middle of a wider picture");
    }
    check(shaped >= kThingShapes - 1 - 7, "every shape belongs to something");
    check(shaped > 15, "most things have a shape of their own");
}

double top_of(const ShapeFaces& faces) {
    const auto lower = [](const Corner& a, const Corner& b) { return a.z < b.z; };
    return std::max_element(faces.seen.begin(), faces.seen.end(), lower)->z;
}

// What stands on the box of a block with spikes is seen before it, and behind it by whoever looks up from below.
void test_spike_block() {
    for (const Form& form : kFormTable) {
        if (form.shape != ThingShape::kSpikes) continue;
        const ShapeFaces faces = make(form, kFineShapes);
        // What is on the box rises above its lid.
        const auto changes = [](const std::vector<Corner>& corners, bool is_box) {
            int count = 0;
            for (size_t i = 0; i < corners.size(); i += 4) {
                const bool was = std::exchange(is_box, std::max({corners[i].z, corners[i + 1].z, corners[i + 2].z, corners[i + 3].z}) < 5.3f);
                count += was != is_box;
            }
            return count;
        };
        check_same(changes(faces.seen, true), 1, "the spikes of a block are drawn after its box");
        check_same(changes(faces.mirrored, false), 1, "and before it in a mirror below");
        // Its spikes show the white pixel of its frame. They are thin, and each has a side in the light and one that is a third darker.
        size_t lit = 0, dark = 0, count = 0;
        for (size_t i = 0; i < faces.seen.size(); i += 4) {
            const Corner &tip = faces.seen[i], &foot = faces.seen[i + 2], &beside = faces.seen[i + 3];
            if (std::hypot(tip.x - faces.seen[i + 1].x, tip.y - faces.seen[i + 1].y) > 0.5 || std::hypot(tip.x - foot.x, tip.y - foot.y) < 3) continue;
            const uint32_t light = foot.colour >> 16 & 255;
            check(std::hypot(foot.x - beside.x, foot.y - beside.y) < 1.5, "a spike of a block is thin");
            count++, lit += light > 240, dark += light < 100;
        }
        check(count >= 24 && lit >= 12 && dark >= 12 && lit + dark == count, "each has a side in the light and one in the shade, not " + std::to_string(lit) + " and " + std::to_string(dark));
    }
}

// The game draws some the other way round.
void test_mirrored() {
    for (const Form& form : kFormTable) {
        if (form.shape != ThingShape::kGemRock && form.shape != ThingShape::kKeyBlock) continue;
        SolidPlace place;
        place.rows = form.rows();
        place.mirrored = form.width;
        ShapeFaces mirrored;
        add_shape(form.shape, place, kFineShapes, mirrored, form.frame);
        const ShapeFaces usual = make(form, kFineShapes);
        bool is_mirrored = mirrored.seen.size() == usual.seen.size();
        for (size_t i = 0; is_mirrored && i < usual.seen.size(); i++) {
            const Corner &one = usual.seen[i], &other = mirrored.seen[i];
            const auto same = [](double a, double b) { return std::fabs(a - b) < 0.02; };
            is_mirrored = same(one.x + other.x, form.width) && same(one.u + other.u, form.width) && same(one.y, other.y) && same(one.z, other.z) &&
                same(way(one.colour, 0), -way(other.colour, 0)) && same(way(one.colour, 1), way(other.colour, 1));
        }
        check(is_mirrored, std::string(name_of(form.shape)) + " can be the other way round");
    }
}

// What a cart carries is told by its colour, and it shakes and turns its wheels as it rolls.
void test_carts() {
    const auto colours_of = [](const ShapeFaces& faces) {
        std::set<int> colours;
        for (const Corner& corner : faces.seen) colours.insert(static_cast<int>((corner.u - Props::kOnCanvas) / PaintBox::kField));
        return colours;
    };
    for (const bool across : {false, true}) {
        std::vector<std::set<int>> heaps;
        for (int number = 0; number < 2 * MineCart::kLoads * MineCart::kSteps; number++) {
            const MineCart cart = MineCart::of(number);
            const Form form = form_of_cart(across, cart);
            check(cart.number() == number && form.frame == number, "a form keeps what a cart looks like, not " + std::to_string(number));
            check(form.width == 16 && form.rows() == 20, "and it is as large as its picture");
            if (cart.step == 0) heaps.push_back(colours_of(make(form, kFineShapes)));
            if (cart.load != number / MineCart::kLoads && cart.step > 0) continue;
            for (const int detail : {kCoarseShapes, kFineShapes}) test_body(form, detail);
        }
        const auto high = [&](int step) { return top_of(make(form_of_cart(across, {0, step, false}), kFineShapes)); };
        check(high(0) == high(3) && high(1) == high(2) && high(0) > high(1) + 0.5, "a cart that is shaken is lower for a moment");
        // The last one of the pictures has the colours of the first one, and the game shows neither that nor the dark ore before it.
        for (size_t one = 0; one + 2 < MineCart::kLoads; one++) {
            check(heaps[one] == heaps[one + MineCart::kLoads], "the other way round it carries the same");
            for (size_t other = 0; other < one; other++) check(heaps[one] != heaps[other], "no two loads have the same colours");
        }
    }
}

// Somebody has put a rod into its ring: the ring has a hole for it, and the rod fills that and is as high as the game draws it. By its head one tells which it is.
void test_rods() {
    const auto row_of = [](const Corner& corner) { return corner.y - corner.z * kTowardsY / kTowardsZ; };
    for (const Form& form : kFormTable) {
        if (form.shape != ThingShape::kEye) continue;
        double middle = 0, rim = 0;
        for (const Corner& corner : make(form, kFineShapes).seen) {
            const double far = std::hypot(corner.x - 5.0, corner.y + 5.2);
            if (far < 0.5) middle = std::max<double>(middle, corner.z);
            else rim = std::max<double>(rim, corner.z);
        }
        check(middle < 1 && rim > middle + 2, "the ring for rods has a hole");
    }
    std::set<std::pair<int, int>> heads;
    for (int which = 0; which < 6; which++) {
        const Form form = form_of_rod(which);
        check(form.width == 16 && form.rows() == 17, "a rod is as large as its picture");
        for (const int detail : {kCoarseShapes, kFineShapes}) {
            const std::string who = "rod " + std::to_string(which) + " in " + std::to_string(detail) + " pieces: ";
            const ShapeFaces faces = make(form, detail);
            bool inside = true;
            double highest = 0, lowest = -kFar, left = kFar, right = -kFar;
            for (const Corner& corner : faces.seen) {
                inside = inside && is_on(corner, form);
                highest = std::min(highest, row_of(corner)), lowest = std::max(lowest, row_of(corner));
                left = std::min<double>(left, corner.x), right = std::max<double>(right, corner.x);
            }
            check(!faces.seen.empty() && !faces.mirrored.empty() && inside, who + "it is there, in the colours of its picture");
            check(highest < -14 && highest > -18 && lowest < 1.5 && lowest > -1, who + "it is as high as it is drawn, not from " + std::to_string(lowest) + " to " + std::to_string(highest));
            check(left > 3 && right < 13 && std::fabs(left + right - 16) < 0.2, who + "it stands in the middle of its ring");
            const Picture picture(faces.seen);
            check(picture.wrong(0.6) * 100 < picture.covered(), who + "what is behind is drawn before, not in " + std::to_string(picture.wrong(0.6)) + " of " + std::to_string(picture.covered()));
            if (detail == kFineShapes) heads.insert({static_cast<int>(faces.seen.size()), static_cast<int>(std::lround(highest * 10))});
        }
    }
    check(heads.size() >= 3, "a ball, a point and a heart are not the same");
}

// A player reads in the eye of a statue where that looks. It goes around the head as the game moves it, and its pupil is on the side to which it looks, or is
// not seen when it looks away from us.
void test_eye() {
    for (int step = 0; step < kEyeSteps; step++) {
        const double angle = step * 6 * 3.14159265358979 / 180, across = std::cos(angle), down = -std::sin(angle);
        check_same(eye_step(across * kEyeWide, down * kEyeDeep), step, "the eye is where the game has it");
        for (const int detail : {kCoarseShapes, kFineShapes}) {
            const Form form = form_of_eye(step);
            const ShapeFaces faces = make(form, detail);
            const std::string who = "the eye of a statue after " + std::to_string(step) + " steps in " + std::to_string(detail) + " pieces: ";
            check(!faces.seen.empty() && faces.feet.empty(), who + "it is there and touches nothing");
            double x = 0, y = 0;
            int dark = 0;
            bool inside = true, stays = true;
            for (const Corner& corner : faces.seen) {
                inside = inside && is_on(corner, form);
                stays = stays && corner.x > -0.5 && corner.x < form.width + 0.5 && corner.z > -0.01 && corner.z < form.rows() && corner.y < 2.5 && corner.y > -form.rows();
                if (corner.u < Props::kOnCanvas) continue;
                x += corner.x - 4, y += corner.y + 2.6, dark++;  // the pupil has a colour of ours, unlike the rest
            }
            check(inside && stays, who + "it stays on its place");
            // The game shows it to the east and to the west, but not in the five pictures between them that look to the north.
            const int picture = (step * 6 + 15) / 30 % 12;
            check(dark > 0 || (picture >= 1 && picture <= 5), who + "one sees the pupil");
            check(dark == 0 || down > -0.75, who + "one sees no pupil that looks away");
            if (dark > 0) check((x / dark * across > 0 || std::fabs(across) < 0.1) && (y / dark * down > 0 || std::fabs(down) < 0.15), who + "that is on the side to which it looks");
        }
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
                    const Corner paint = WoodGrain::without(corner);  // of its boards it says how they have grown, too
                    const double row = std::fmod(static_cast<double>(paint.v), Modeller::kPlain);
                    on_picture = on_picture && paint.u > 0 && paint.u < kChestPaintWide && row > 0 && row < kChestPaintTall;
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

void test_sign() {
    for (const Form& form : kFormTable) {
        if (form.shape != ThingShape::kSign) continue;
        AllAround::set(true);
        const ShapeFaces faces = make(form, kFineShapes);
        AllAround::set(false);
        for (const float x : {1.3f, 14.7f}) {
            const auto touches = [=](const Corner& at) { return std::fabs(at.x - x) < 0.01f && at.y < -4.6f && at.y > -5.9f && at.z >= 14.4f && at.z < 15; };
            check(std::any_of(faces.seen.begin(), faces.seen.end(), touches), "the back of the sign meets the post just under the beam");
        }
    }
}

// The glass of a globe is nothing but light and shade. In it is snow, and a few flakes sink down to that.
void test_globes() {
    const auto kind = [](const Corner& corner) { return static_cast<int>(corner.colour >> 24 & 31); };
    for (const Form& form : kFormTable) {
        if (!is_snow_globe(form.shape)) continue;
        const std::string who = std::string(name_of(form.shape)) + ": ";
        check(std::string(form.object) == "oPot" && form.numbered, who + "it stands in the place of a pot");
        for (const int detail : {kCoarseShapes, kFineShapes}) {
            const ShapeFaces faces = make(form, detail);
            size_t clear = 0, solid = 0;
            bool is_last = true, in_mirror = true;
            for (size_t i = 0; i < faces.seen.size(); i += 4) (kind(faces.seen[i]) == Matter::kShade ? clear : solid)++;
            for (size_t i = faces.seen.size() - 4 * 40; i < faces.seen.size(); i += 4) is_last = is_last && kind(faces.seen[i]) == Matter::kShade;
            for (const Corner& corner : faces.mirrored) in_mirror = in_mirror && kind(corner) != Matter::kShade;
            check(clear > 80 && solid > 150 && is_last, who + "one sees what is in it through the glass");
            check(in_mirror, who + "a mirror below it has no light and shade");
            check(clear + solid < 1000, who + "it has " + std::to_string(clear + solid) + " faces");

            AllAround::set(true);
            const ShapeFaces around = make(form, detail);
            AllAround::set(false);
            size_t glints = 0, glass = 0;
            bool folded = false;
            for (size_t i = 0; i + 3 < around.seen.size(); i += 4) {
                const Corner* const at = &around.seen[i];
                if (kind(*at) != Matter::kShade) continue;
                if ((at->colour >> 24 & kGleams) != 0) glints++;
                else if (at[0].z != at[2].z) {
                    glass++;
                    const double along = (at[1].x - at[0].x) * (at[3].x - at[2].x) + (at[1].y - at[0].y) * (at[3].y - at[2].y);
                    if (along < -0.001) folded = true;
                }
            }
            check(glass >= 128 && !folded, who + "the glass curves around the figure without folds");
            check(glints == 0, who + "the ball itself gives no light");

            constexpr size_t kStep = 4 * kFlakes;
            check(faces.flakes.size() == kStep * kFlakeSteps, who + "snow sinks in it in every step");
            const auto row_of = [&](size_t step, size_t flake) { return faces.flakes[step * kStep + 4 * flake].y * kTowardsZ - faces.flakes[step * kStep + 4 * flake].z * kTowardsY; };
            const auto light_of = [&](size_t step, size_t flake) { return faces.flakes[step * kStep + 4 * flake].colour >> 16 & 255; };
            bool sinks = true, fades = true;
            int begins = 0;
            for (size_t step = 0; step < kFlakeSteps; step++) {
                for (size_t flake = 0; flake < kFlakes; flake++) {
                    const size_t next = (step + 1) % kFlakeSteps;
                    const double way = row_of(next, flake) - row_of(step, flake);
                    if (way < -1) begins++, fades = fades && light_of(step, flake) < 60 && light_of(next, flake) < 60;
                    else sinks = sinks && way > 0 && way < 0.4;
                }
            }
            check(sinks && begins == kFlakes, who + "each flake sinks slowly, and once in a round it begins anew");
            check(fades, who + "which nobody sees");

            // For an eye that goes around, light on the glass follows. All of that is on the near half of the ball, but for the empty corners of a round spot.
            bool is_light = around.flakes.size() > faces.flakes.size() + 4 * 60, is_near = true;
            for (size_t i = faces.flakes.size(); i < around.flakes.size(); i++) {
                const Corner& corner = around.flakes[i];
                const Vector from = Vector{corner.x, corner.y, corner.z} - kGlobeMiddle;
                is_light = is_light && kind(corner) == Matter::kShade;
                if ((corner.colour >> 24 & kGleams) != 0 && i % 4 == 0) glints++;
                is_near = is_near && length(from) < 7.0 && from.y * kTowardsY + from.z * kTowardsZ > -0.05;
            }
            check(glints > 0 && glints < glass / 2, who + "only a small part of the glass catches the light");
            check(is_light && is_near, who + "for an eye that goes around, the light on its glass faces that");
        }
    }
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

// What is polished has a small light where it is round or narrow. On a broad flat face that would be everywhere or nowhere, and dull things have none.
void test_small_light() {
    constexpr double kThin = 1.0, kWide = 4.0;
    const auto has_it = [](Matter::Kind matter, double wide, double turned, bool alone = true, double end = 1, double tall = 6, bool meant = false, bool lies = false) {
        Corner face[4];
        for (int i = 0; i < 4; i++) {
            const double way = i % 2 ? turned : 0;
            const auto across = static_cast<float>(i % 2 ? wide * (i / 2 ? end : 1) : 0), up = static_cast<float>(i / 2 ? 0 : -tall);
            face[i] = Corner{lies ? up : across, lies ? across : up, 0, lies ? body_colour(0, way, 201, matter) : body_colour(way, 0, 201, matter), 0, 0};
        }
        find_small_light(face, alone, meant);
        const auto last = [](const Corner& corner) { return (corner.colour >> 16 & 1) != 0; };
        check(last(face[0]) == last(face[1]) && last(face[0]) == last(face[2]) && last(face[0]) == last(face[3]) && std::abs(static_cast<int>(face[0].colour >> 16 & 255) - 201) <= 1,
              "all of a face has it or nothing of it, and it is as light as before");
        return last(face[0]);
    };
    for (const Matter::Kind matter : {Matter::kGold, Matter::kSteel, Matter::kBone, Matter::kVarnish, Matter::kLacquer, Matter::kGlaze, Matter::kMarble, Matter::kWet, Matter::kIron}) {
        const std::string who = "matter " + std::to_string(matter) + ": ";
        check(has_it(matter, kWide, 0.3), who + "what is round has a small light");
        check(has_it(matter, kThin, 0), who + "a narrow edge, too");
        check(!has_it(matter, kWide, 0), who + "a broad flat face has none");
        check(has_it(matter, kWide, 0, true, 1, 6, true), who + "but if it is meant to catch the light");
        check(!has_it(matter, kThin, 0, false) && has_it(matter, kThin, 0.3, false), who + "nor has one of the many that a broad one is laid of, if it is not bent");
        check(!has_it(matter, kThin, 0, true, 0), who + "nor what ends in the middle of a round plate");
        check(has_it(matter, 0.3, 0.9, true, 1, 6, false, true), who + "a round edge across the picture has a line of it");
        const bool sparkles = kSurfaces[matter].metal > 0;
        check(has_it(matter, 0.3, 0.9) == sparkles && has_it(matter, 0.3, 0.9, true, 1, 1) == sparkles, who + "one up the picture would have a row of dots, a tight rim crumbs, and both suit only metal");
    }
    for (const Matter::Kind matter : {Matter::kStone, Matter::kRough, Matter::kPlaster, Matter::kWood, Matter::kClay, Matter::kCloth}) check(kSurfaces[matter].small <= 0, "matter " + std::to_string(matter) + " is too dull for that");
}

}  // namespace

int main() {
    open_models();
    test_small_light();
    test_forms();
    test_chests();
    test_spike_block();
    test_mirrored();
    test_carts();
    test_eye();
    test_rods();
    for (const int detail : {kCoarseShapes, kFineShapes}) test_body(form_of_gate_post(), detail);
    test_rollers();
    test_sign();
    test_globes();
    test_place();
    return result();
}
