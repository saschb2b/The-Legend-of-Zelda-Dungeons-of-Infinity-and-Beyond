// The two attractions of the arcade (view/arcade_fair.h): the tower with its puck and its bell, and the cucco that rocks. Parts of them move, and what is
// drawn first is right in every position of those.
#include <algorithm>
#include <cmath>
#include <limits>
#include <string>
#include <vector>

#include "system_checks.h"
#include "view/arcade_fair.h"
#include "view/arcade_scenes.h"
#include "view/forms.h"
#include "view/screen_light.h"
#include "view/solids.h"
#include "view/things.h"

using namespace beyond;

namespace {

constexpr ThingShape kShapes[] = {ThingShape::kBellTower, ThingShape::kTowerBell, ThingShape::kTowerPuck, ThingShape::kCuccoRide, ThingShape::kCuccoWing};
constexpr const char* kNames[] = {"the tower", "its bell", "its puck", "the cucco", "its wing"};

const Form& form_of(ThingShape shape) {
    return *std::find_if(std::begin(kFormTable), std::end(kFormTable), [&](const Form& form) { return form.shape == shape; });
}

ShapeFaces make(ThingShape shape, int detail) {
    SolidPlace place;
    place.rows = form_of(shape).rows();
    ShapeFaces faces;
    add_shape(shape, place, detail, faces);
    return faces;
}

// Which part of a body it is, as the shader reads it: 0 stands still
int moving_part(const Corner& corner) { return corner.v < 32768 ? 0 : static_cast<int>(std::floor((corner.v - 65536) / 65536)); }

// The same body after its parts have moved so far
std::vector<Corner> moved(std::vector<Corner> corners, const Motion& motion) {
    const double cosine = std::cos(motion.turned), sine = std::sin(motion.turned);
    for (Corner& corner : corners) {
        if (moving_part(corner) == Motion::kRises) corner.z += motion.risen;
        if (moving_part(corner) != Motion::kRocks) continue;
        const double x = corner.x - motion.x, z = corner.z - motion.z;
        corner.x = static_cast<float>(motion.x + x * cosine + z * sine);
        corner.z = static_cast<float>(motion.z + z * cosine - x * sine);
    }
    return corners;
}

// What the camera sees of it, in cells of a quarter of a pixel
class Picture {
public:
    explicit Picture(const std::vector<Corner>& corners) : cells_(static_cast<size_t>(kColumns * kRows)) {
        for (size_t i = 0; i + 3 < corners.size(); i += 4) {
            draw(corners[i], corners[i + 1], corners[i + 2]);
            draw(corners[i + 1], corners[i + 3], corners[i + 2]);
        }
    }
    int covered() const { return count([](const Cell& cell) { return cell.nearest > kNothing; }); }
    int wrong(double much) const { return count([&](const Cell& cell) { return cell.last < cell.nearest - much; }); }  // shows what is so far behind something else

private:
    static constexpr int kColumns = 280, kRows = 340, kFine = 4;
    static constexpr double kNothing = -1e9;
    struct Cell {
        double last = kNothing, nearest = kNothing;
    };
    struct Spot {
        double x, y, near;
    };
    template <typename Is>
    int count(Is&& is) const { return static_cast<int>(std::count_if(cells_.begin(), cells_.end(), is)); }

    void draw(const Corner& a, const Corner& b, const Corner& c) {
        const auto spot = [](const Corner& at) { return Spot{(at.x + 12.0) * kFine, (at.y * kTowardsZ - at.z * kTowardsY + 80) * kFine, at.y * kTowardsY + at.z * kTowardsZ}; };
        const Spot p = spot(a), q = spot(b), r = spot(c);
        const double area = (q.x - p.x) * (r.y - p.y) - (r.x - p.x) * (q.y - p.y);
        if (std::fabs(area) < 1e-6) return;
        const auto cell_of = [](double value, int cells) { return std::clamp(static_cast<int>(value), 0, cells - 1); };
        for (int row = cell_of(std::min({p.y, q.y, r.y}), kRows); row <= cell_of(std::max({p.y, q.y, r.y}), kRows); row++) {
            for (int column = cell_of(std::min({p.x, q.x, r.x}), kColumns); column <= cell_of(std::max({p.x, q.x, r.x}), kColumns); column++) {
                const double x = column + 0.5, y = row + 0.5;
                const double second = ((x - p.x) * (r.y - p.y) - (r.x - p.x) * (y - p.y)) / area, third = ((q.x - p.x) * (y - p.y) - (x - p.x) * (q.y - p.y)) / area;
                if (second < 0 || third < 0 || second + third > 1) continue;
                Cell& cell = cells_[static_cast<size_t>(row * kColumns + column)];
                cell.last = p.near + (q.near - p.near) * second + (r.near - p.near) * third;
                cell.nearest = std::max(cell.nearest, cell.last);
            }
        }
    }

    std::vector<Cell> cells_;
};

void test_bodies() {
    for (size_t i = 0; i < std::size(kShapes); i++) {
        const ThingShape shape = kShapes[i];
        const Form& form = form_of(shape);
        const bool rocks = motion_of(shape, 1).turned > 0, rises = motion_of(shape, 1).risen > 0, stands = shape == ThingShape::kBellTower || shape == ThingShape::kCuccoRide;
        for (const int detail : {kCoarseShapes, kFineShapes}) {
            const std::string who = std::string(kNames[i]) + " in " + std::to_string(detail) + " pieces: ";
            const ShapeFaces faces = make(shape, detail);
            check(is_fair(shape) && !faces.seen.empty() && !faces.mirrored.empty(), who + "it has all its sides");
            check(faces.feet.size() == (stands ? 1U : 0U), who + "it stands on the floor, or belongs to something that does");
            const size_t most = detail == kFineShapes ? 13000 : 6000;
            check(faces.seen.size() <= most, who + "it has " + std::to_string(faces.seen.size()) + " corners");
            // The shader moves only what has one colour, and only the way that belongs to this body
            bool fits = true, is_level = false;
            for (const Corner& corner : faces.seen) {
                const int part = moving_part(corner);
                fits = fits && (part == 0 || (part == Motion::kRocks && rocks) || (part == Motion::kRises && rises));
                is_level = is_level || part > 0;
            }
            check(fits && is_level == (rocks || rises), who + "its parts move as they should");
            for (const float much : {-1.0f, 0.0f, 0.5f, 1.0f}) {
                if (much < 0 && rises) continue;
                const Picture picture(moved(faces.seen, motion_of(shape, much)));
                check(picture.wrong(0.8) * 100 < picture.covered() * 2, who + "what is behind is drawn before, not in " + std::to_string(picture.wrong(0.8)) + " of " + std::to_string(picture.covered()) + " at " + std::to_string(much));
            }
            double lowest = 1e9, left = 1e9, right = -1e9, front = -1e9;
            for (const Corner& corner : faces.seen) {
                lowest = std::min<double>(lowest, corner.z), front = std::max<double>(front, corner.y);
                left = std::min<double>(left, corner.x), right = std::max<double>(right, corner.x);
            }
            check(lowest > -0.01 && (!stands || lowest < 0.01) && front < 1, who + "nothing of it is in the floor or far before it");
            check(stands ? left > -1 && right < form.width + 1 : true, who + "it stays on its place");
        }
    }
}

// The puck begins at the foot of the lowest field, and at its highest place it touches the bell.
void test_puck() {
    const auto ends = [](const std::vector<Corner>& corners) {
        double low = 1e9, high = -1e9;
        for (const Corner& corner : corners) {
            if (moving_part(corner) > 0) low = std::min<double>(low, corner.z), high = std::max<double>(high, corner.z);
        }
        return std::pair<double, double>{low, high};
    };
    const std::vector<Corner> puck = make(ThingShape::kTowerPuck, kFineShapes).seen;
    const auto rests = ends(puck), rings = ends(moved(puck, motion_of(ThingShape::kTowerPuck, 1))), bell = ends(make(ThingShape::kTowerBell, kFineShapes).seen);
    // The camera looks down on both. The letters of the sign begin at this place of it (add_sign), and the puck is nearer to the camera than that
    constexpr double kLetters = -16.2 * kTowardsZ - 17.6 * kTowardsY;
    double lowest = -1e9;
    for (const Corner& corner : puck) lowest = std::max(lowest, corner.y * kTowardsZ - corner.z * kTowardsY);
    check(kLetters - lowest > 1 && rests.first < 25, "the puck rests in the lowest field, " + std::to_string(kLetters - lowest) + " pixels above the letters of the sign");
    check(std::fabs(rings.second - bell.first) < 2, "and at its end it meets the bell: " + std::to_string(rings.second) + " and " + std::to_string(bell.first));
}

// Every field that has light throws it on whoever stands before the tower, and one without any throws none.
void test_light() {
    Stand tower;
    tower.form = &form_of(ThingShape::kBellTower);
    tower.left = 100;
    tower.spot.y = 200;
    const auto before = [&](int fields) {
        tower.screen = fields > 0 ? ArcadeScenes::kFields + fields - 1 : -1;
        ScreenLight light;
        light.update({tower}, 0, 0);
        const Colour colour = light.on(124, 212);
        return std::max({colour.red, colour.green, colour.blue});
    };
    check(before(0) <= 0, "a tower without light throws none");
    for (int fields = 1; fields <= ArcadeScenes::kFieldLights; fields++) check(before(fields) > 0.3f, "whoever has reached " + std::to_string(fields) + " fields stands in their light");
}

}  // namespace

int main() {
    test_bodies();
    test_puck();
    test_light();
    return result();
}
