// The floors that are no rows of plain stones: domes that touch, a carved pavement, silt and broken rock (view/ground_carving.h, view/ground_silt.h,
// view/ground_styles.h). Without a window.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "ground_room.h"
#include "system_checks.h"
#include "view/ground_carving.h"
#include "view/ground_cloth.h"
#include "view/ground_silt.h"
#include "view/ground_track.h"
#include "view/ground_use.h"

using namespace beyond;

namespace {

constexpr int kRoom = 24, kFine = 3;

Painted lay(int column, int row) {
    Room room(kRoom, kRoom);
    room.lay(Map::kFloor, 1, 1, kRoom - 2, kRoom - 2, column, row);
    return paint(room.read(), kFine);
}

// Of all places well inside of the room, how many lie on a stone
double covered(const std::vector<Slab>& slabs) {
    constexpr int kInside = (kRoom - 4) * kTile;
    int on = 0;
    for (int at = 0; at < square_of(kInside); at++) {
        const float x = static_cast<float>(2 * kTile + at % kInside) + 0.5f, y = static_cast<float>(2 * kTile + at / kInside) + 0.5f;
        on += std::any_of(slabs.begin(), slabs.end(), [&](const Slab& slab) {
            return slab.count > 0 && x > slab.left && x < slab.right && y > slab.top && y < slab.bottom &&
                   std::all_of(slab.sides, slab.sides + slab.count, [&](const Slab::Side& side) { return side.at(x, y) > 0; });
        });
    }
    return static_cast<double>(on) / square_of(kInside);
}

// The prison: five stones in each pattern that touch, all lit from the upper left
void test_domes() {
    const Painted floor = lay(42, 16);
    const std::vector<Slab> slabs = lay_slabs(floor.plan);
    Light lit, shaded;
    int whole = 0;
    for (const Slab& slab : slabs) {
        if (slab.count == 0 || !lies_inside(slab, kRoom)) continue;
        whole++;
        if (slab.broad < 0.6f) continue;
        lit.add(floor, slab.x - 0.45f * slab.wide, slab.y - 0.45f * slab.tall), shaded.add(floor, slab.x + 0.45f * slab.wide, slab.y + 0.45f * slab.tall);
    }
    const int patterns = square_of(kRoom - 2) / 4;
    check(floor.plan.ground(80, 80) == Style::kPrison && whole > 4 * patterns && whole < 6 * patterns, "the prison has about five stones in each pattern: " + std::to_string(whole));
    check(covered(slabs) > 0.92, "they touch: " + std::to_string(covered(slabs)));
    check(lit.mean() > 1.10 * shaded.mean() && lit.mean() < 1.6 * shaded.mean(), "and light falls on them from the upper left: " + std::to_string(lit.mean() / shaded.mean()));
}

// The catacombs: fields that lie deep, ribs between them, and joints between the plates
void test_carving() {
    const Painted floor = lay(42, 22);
    const Style& style = style_of(Style::kWoven);
    GroundCarving carving(floor.plan, style, 0, kFine), moved(floor.plan, style, 3, kFine);
    for (int row = 0; row < 3 * kPattern; row++) carving.prepare(row), moved.prepare(row);
    const auto place = [](int at) {
        GroundPlace here;
        here.column = at % (kPattern * kFine) / kFine, here.right = at % kFine, here.row = at / (kPattern * kFine) / kFine, here.below = at / (kPattern * kFine) % kFine;
        return here;
    };
    int fields = 0, joints = 0, both = 0;
    bool goes_on = true, moves = true;
    for (int at = 0; at < square_of(kPattern * kFine); at++) {
        GroundPlace here = place(at);
        const GroundCarving::Cut cut = carving.at(here);
        fields += cut.in > 0, joints += cut.joint < 0.5f, both += cut.in > 0 && cut.joint < 0.5f;
        here.column += kPattern, here.row += 2 * kPattern;
        goes_on = goes_on && carving.at(here).in == cut.in;
        here.column += kTile, here.row += kTile;
        moves = moves && moved.at(here).in == cut.in && moved.at(here).joint == cut.joint;
    }
    const double all = square_of(kPattern * kFine);
    check(fields > 0.25 * all && fields < 0.50 * all && joints > 0.10 * all && joints < 0.35 * all,
          "a third of the pavement lies deep: " + std::to_string(fields / all) + ", joints " + std::to_string(joints / all));
    check(both < 0.02 * all, "no joint runs through a field: " + std::to_string(both / all));
    check(goes_on && moves, "the pattern goes on in all directions, and begins where that of the room does");

    GroundCarving same(floor.plan, style, floor.plan.kinds[Style::kWoven].phase, kFine);
    double high[2] = {};
    int count[2] = {};
    for (int y = 3 * kTile * kFine; y < (kRoom - 3) * kTile * kFine; y++) {
        same.prepare(y / kFine);
        for (int x = 3 * kTile * kFine; x < (kRoom - 3) * kTile * kFine; x++) {
            GroundPlace here;
            here.column = x / kFine, here.right = x % kFine, here.row = y / kFine, here.below = y % kFine;
            const GroundCarving::Cut cut = same.at(here);
            if (std::fabs(cut.in) < 0.4f || cut.joint < 1) continue;
            high[cut.in > 0] += floor.skin.texel(x, y) >> 16 & 255, count[cut.in > 0]++;
        }
    }
    check(count[0] > 1000 && count[1] > 1000 && high[0] / count[0] > high[1] / count[1] + 20, "ribs stand over the fields: " + std::to_string(high[0] / count[0] - high[1] / count[1]));
}

// The sewers: ridges and pebbles where they are drawn, but not all alike
void test_silt() {
    const GroundSilt lies;
    constexpr int kPatterns = 40;
    int pebbles = 0;
    float crest = 0, trough = 0, most = 0, least = 0;
    bool same = true;
    for (int at = 0; at < square_of(kPatterns); at++) {
        GroundPlace here;
        const auto look = [&](float x, float y) {
            here.at_x = static_cast<float>(at % kPatterns * kPattern) + x, here.at_y = static_cast<float>(at / kPatterns * kPattern) + y;
            const Silt silt = lies.at(here, 0);
            most = std::max(most, silt.high), least = std::min(least, silt.high);
            GroundPlace aside = here;
            aside.at_x += kTile, aside.at_y += kTile;
            same = same && lies.at(here, 3).high == lies.at(aside, 0).high;
            return silt;
        };
        pebbles += look(5.5f, 5.0f).stone > 0.5f;
        crest += look(9.2f, 4.0f).high, trough += look(4.6f, 1.6f).high;
    }
    const float all = square_of(kPatterns);
    const float left = static_cast<float>(pebbles) / all;
    check(left > 0.55f && left < 0.95f, "most pebbles are there, some the water has taken: " + std::to_string(left));
    check(crest > trough + 0.25f * all, "ridges run where they are drawn: " + std::to_string(crest / all) + " and " + std::to_string(trough / all));
    check(most < 1.1f && least > -0.6f, "nobody stumbles over them: " + std::to_string(least) + " to " + std::to_string(most));
    check(same, "and they move with the pattern of the room");
}

// The mines: splinters that touch, each with faces that light meets in different ways
void test_rock() {
    const Painted floor = lay(44, 58);
    const std::vector<Slab> slabs = lay_slabs(floor.plan);
    double spread = 0;
    int whole = 0;
    for (const Slab& slab : slabs) {
        if (slab.count == 0 || !lies_inside(slab, kRoom) || slab.broad < 0.8f) continue;
        double least = 1e9, most = 0;
        for (int i = 0; i < 9; i++) {
            Light one;
            one.add(floor, slab.x + 0.5f * slab.wide * static_cast<float>(i % 3 - 1), slab.y + 0.5f * slab.tall * static_cast<float>(i / 3 - 1));
            least = std::min(least, one.mean()), most = std::max(most, one.mean());
        }
        spread += most / least, whole++;
    }
    check(floor.plan.ground(80, 80) == Style::kRock && whole > 100 && covered(slabs) > 0.90, "splinters touch: " + std::to_string(covered(slabs)));
    check(spread / whole > 1.25, "and have faces: " + std::to_string(spread / whole));
}

// In the castle, the temple and the fortress the border of a carpet is tone in tone.
void test_carpets() {
    for (const int area : {0, 8, 11}) {
        const Style::Weave& weave = style_of(Style::kCloths + area).weave;
        const auto bright = [](const Paint& paint) { return 0.30f * paint.red + 0.59f * paint.green + 0.11f * paint.blue; };
        check(weave.metal == 0 && bright(weave.cord) < bright(weave.cloth) && bright(weave.thread) < 1.1f * bright(weave.cloth),
              "no cord of metal runs along the carpets of area " + std::to_string(area + 1));
    }
}

void test_wet_hem() {
    GroundPlan ground;
    ground.columns = ground.rows = 3;
    ground.puddles.resize(9);
    ground.puddles[3] = ground.puddles[7] = 1;
    const auto cloth = [&](int x, int y) {
        GroundPlace here;
        here.column = x;
        here.row = y;
        here.at_x = static_cast<float>(x) + 0.5f;
        here.at_y = static_cast<float>(y) + 0.5f;
        GroundTexel texel;
        texel.paint(0x926d43, 1);
        soak_hem(here, ground, texel);
        return texel;
    };
    const GroundTexel dry = cloth(15, 8), wet = cloth(8, 8);
    check(dry.gloss == 0 && cloth(15, 15).gloss > 0 && wet.gloss > 0, "the hem takes up water only where a puddle touches it");
    check(wet.red < dry.red && wet.red * dry.green == dry.red * wet.green && wet.blue * dry.red == dry.blue * wet.red, "the same gold, darker");
}

}  // namespace

// The worm's track in Moldorm's tower closes in itself, is far from every wall, and is not in a narrow room.
void test_track() {
    // How many pieces are left of a room without its track: what lies around it, and what it encloses
    const auto look = [](int columns, int rows) {
        Room room(columns, rows);
        room.lay(Map::kFloor, 1, 1, columns - 2, rows - 2, 44, 58);
        const GroundPlan plan = room.read();
        const GroundUse use(plan);
        const std::vector<float> track = find_track(use);
        struct Found {
            int pieces = 0;
            float nearest = 1e9f;  // to a wall
        } found;
        if (track.empty()) return found;
        std::vector<int> open;
        std::vector<uint8_t> seen(track.size());
        for (size_t node = 0; node < track.size(); node++) {
            if (track[node] > 0) found.nearest = std::min(found.nearest, use.near()[node]);
            if (seen[node] || track[node] > 0.5f) continue;
            found.pieces++;
            open.assign(1, static_cast<int>(node));
            seen[node] = 1;
            while (!open.empty()) {
                const int at = open.back(), x = at % use.across(), y = at / use.across();
                open.pop_back();
                for (const auto& [right, below] : {std::pair{1, 0}, std::pair{-1, 0}, std::pair{0, 1}, std::pair{0, -1}}) {
                    if (x + right < 0 || y + below < 0 || x + right >= use.across() || y + below >= use.down()) continue;
                    const size_t next = static_cast<size_t>(at + right + below * use.across());
                    if (seen[next] || track[next] > 0.5f) continue;
                    seen[next] = 1;
                    open.push_back(static_cast<int>(next));
                }
            }
        }
        return found;
    };
    const auto hall = look(28, 28), long_ = look(52, 24), narrow = look(28, 16);
    check(hall.pieces == 2 && hall.nearest >= 28, "the track is a ring: " + std::to_string(hall.pieces) + " pieces, " + std::to_string(hall.nearest) + " from a wall");
    check(long_.pieces == 3 && long_.nearest >= 28, "in a long room it is an eight: " + std::to_string(long_.pieces) + " pieces, " + std::to_string(long_.nearest) + " from a wall");
    check(narrow.pieces == 0, "and a narrow one has none");
}

int main() {
    test_domes();
    test_carving();
    test_silt();
    test_track();
    test_rock();
    test_carpets();
    test_wet_hem();
    return result();
}
