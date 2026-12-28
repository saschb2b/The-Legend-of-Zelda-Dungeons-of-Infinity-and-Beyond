// The ground of the village as an eye close to it sees it (view/ground_bodies.h). Without a window.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>

#include "core/stopwatch.h"
#include "ground_room.h"
#include "system_checks.h"
#include "view/ground_bodies.h"
#include "view/ground_snow.h"
#include "view/ground_soft.h"
#include "view/kerb_boards.h"
#include "view/relief.h"

using namespace beyond;

namespace {

constexpr int kRoom = 24;
constexpr uint32_t kWhite = 244;  // the light of a stone's corner that lies in snow

bool is_stone(const GroundPlan& plan, float x, float y) {
    for (const GroundPlan::Stone& stone : plan.stones) {
        bool is_inside = false;
        for (int i = 0, last = stone.corners - 1; i < stone.corners; last = i++) {
            const float ax = stone.corner_x[i], ay = stone.corner_y[i], bx = stone.corner_x[last], by = stone.corner_y[last];
            if ((ay > y) != (by > y) && x < ax + (bx - ax) * (y - ay) / (by - ay)) is_inside = !is_inside;
        }
        if (is_inside) return true;
    }
    return false;
}

// Paving in the north, whose stones lie in the earth of a garden in the east, with a tub between them, and only that in the south, where a post stands
struct Village {
    GroundPlan plan;
    HeightMap stands{{0, 0, kRoom * kTile, kRoom * kTile}, kLowerFloor};
    Footing footing;
    Village() {
        Room room(kRoom, kRoom);
        room.lay(Map::kFloor, 1, 1, kRoom - 2, 8, kMintLeft, kMintTop, 4, 4);
        plan = room.read(true);
        for (int at = 10 * kTile * plan.width(); at < (kRoom - 1) * kTile * plan.width(); at++) {
            if (at % plan.width() >= kTile && at % plan.width() < plan.width() - kTile) plan.grounds[static_cast<size_t>(at)] = Style::kGarden;
        }
        for (int y = kTile; y < 9 * kTile; y++) {
            for (int x = plan.width() / 2; x < plan.width() - kTile; x++) {
                if (!is_stone(plan, static_cast<float>(x) + 0.5f, static_cast<float>(y) + 0.5f)) plan.grounds[static_cast<size_t>(y * plan.width() + x)] = Style::kGarden;
            }
        }
        plan.kinds[Style::kGarden].is_there = true;
        stands.feet.push_back({96, 120, 4, 3, true});
        stands.feet.push_back({kTubX, kTubY, kTubWide, kTubDeep, true});
        // A box, one side after another
        for (int side = 0; side < 4; side++) {
            const float left = kBoxLeft + (side == 1 ? kBox : 0), top = kBoxTop + (side == 2 ? kBox : 0);
            footing.standing.push_back({left, top, left + (side % 2 ? 0 : kBox), top + (side % 2 ? kBox : 0)});
        }
        // Two plates on the paving, with a joint between them that is narrower than any stone
        for (const float left : {kPlateLeft, kPlateLeft + (kPlate + kJoint) / 2}) footing.lying.push_back({left, kPlateTop, left + (kPlate - kJoint) / 2, kPlateTop + kPlate});
        // Two slabs that somebody has laid on the earth, with a joint between them
        stands.rises.resize(static_cast<size_t>(stands.width * stands.height));
        for (int y = kSlabsTop; y < kSlabsTop + 9; y++) {
            for (int x = kSlabsLeft; x < kSlabsLeft + 27; x++) stands.rises[static_cast<size_t>(y * stands.width + x)] = x == kSlabsLeft + 13 ? 0 : kThick;
        }
        // The plates are in there, too, and as large as whole pixels make them.
        for (int y = static_cast<int>(kPlateTop); y <= static_cast<int>(kPlateTop + kPlate); y++) {
            for (int x = static_cast<int>(kPlateLeft); x <= static_cast<int>(kPlateLeft + kPlate); x++) stands.rises[static_cast<size_t>(y * stands.width + x)] = kThick;
        }
    }
    static constexpr float kTubX = 142, kTubY = 40, kTubWide = 9, kTubDeep = 7;
    static constexpr float kBoxLeft = 131, kBoxTop = 149, kBox = 11;
    static constexpr float kPlateLeft = 37.4f, kPlateTop = 25.7f, kPlate = 21, kJoint = 1;
    static constexpr int kSlabsLeft = 40, kSlabsTop = 140;
    static constexpr int16_t kThick = 24;  // of HeightMap::kSteps, and its last two bits say something else
};

// All of it at once, first the earth of every part and then the stones, as an eye close to it would see it from everywhere
struct All {
    GroundCast cast;
    GroundForm::Near near;
    std::vector<Corner> corners;
    size_t earth = 0, pillows = 0;  // quads, and those of the snow over stones, which lie behind the earth here
};

All all_of(GroundBodies::Made made) {
    All all{std::move(made.cast), std::move(made.near), {}, 0, 0};
    std::vector<Corner> stones;
    double longest = 0;
    for (int part = 0; part < all.cast.across() * all.cast.down(); part++) {
        GroundCast::Making making = all.cast.begin(part);
        for (bool goes_on = true; goes_on;) {
            const double begun = Stopwatch::now();
            const uint32_t pillow = making.pillow, sand = making.until[GroundCast::kSandy], stony = making.until[GroundCast::kStony];
            goes_on = all.cast.step(making);
            longest = std::max(longest, Stopwatch::now() - begun);
            const bool is_pillow = making.pillow != pillow;
            if (is_pillow) all.pillows += making.until[GroundCast::kEarth] - stony;
            std::vector<Corner>& into = is_pillow || making.until[GroundCast::kSandy] == sand ? stones : all.corners;
            into.insert(into.end(), making.corners.begin() + 4 * static_cast<ptrdiff_t>(stony), making.corners.end());
        }
    }
    all.earth = all.corners.size() / 4;
    all.corners.insert(all.corners.end(), stones.begin(), stones.end());
    std::printf("%zu bytes, of which %zu quads can be made, %.2f ms at once\n", all.cast.bytes(), all.corners.size() / 4, longest * 1000);
    check(all.cast.bytes() * 8 < all.corners.size() * sizeof(Corner), "what is kept of it is small");
    return all;
}

All make(const Village& village, bool full, const GroundForm* form = nullptr, const std::vector<GroundForm::Pebble>& pebbles = {}) {
    static const Grit grit;
    GroundBodies bodies(village.plan, grit, village.stands, village.footing, full, form, pebbles);
    int steps = 0;
    double longest = 0, all = 0;
    for (bool goes_on = true; goes_on; steps++) {
        const double begun = Stopwatch::now();
        goes_on = bodies.step();
        const double took = Stopwatch::now() - begun;
        longest = std::max(longest, took), all += took;
    }
    std::printf("%d steps, %.2f ms, the longest one %.2f ms\n", steps, all * 1000, longest * 1000);
    check(steps > 10, "it is made in many short steps");
    return all_of(bodies.take());
}

// The net of the earth is coarse. Nowhere may it come out of a stone, or a dark band would lie across that: a crack, and those tell of something.
// In winter snow does, and that is bright.
void test_rims(const Village& village, const All& made) {
    constexpr int kCells = kRoom * kTile / 2;
    std::vector<int> quads(static_cast<size_t>(kCells * kCells), -1);
    for (size_t quad = 0; quad < made.earth; quad++) {
        const Corner* const four = &made.corners[4 * quad];  // upper right, upper left, lower left, lower right
        const float left = four[1].x, top = four[1].y, wide = four[0].x - left;
        if (std::fmod(left, 2.0f) != 0 || std::fmod(top, 2.0f) != 0 || (wide != 2 && wide != 4) || four[2].x != left || four[3].x != four[0].x || four[0].y != top) continue;  // of a rim
        for (int i = 0; i < 4; i++) {
            const int column = static_cast<int>(left) / 2 + (wide > 2 ? i % 2 : 0), row = static_cast<int>(top) / 2 + (wide > 2 ? i / 2 : 0);
            if (column < kCells && row < kCells) quads[static_cast<size_t>(row * kCells + column)] = static_cast<int>(quad);
        }
    }
    int asked = 0, through = 0;
    for (size_t at = 4 * static_cast<size_t>(made.earth); at < made.corners.size(); at++) {
        const Corner& corner = made.corners[at];
        const uint32_t open = corner.colour >> 16 & 255;
        if (std::abs(static_cast<int>(open) - 158) > 1 && std::abs(static_cast<int>(open) - 230) > 1) continue;  // The rim of a stone has these, and crumbs have others.
        if (std::hypot((corner.x - Village::kTubX) / Village::kTubWide, (corner.y - Village::kTubY) / Village::kTubDeep) < 1) continue;  // The tub hides it.
        // A loose pebble has sunk into it, and nothing is painted below that.
        if (std::any_of(made.cast.stones.begin(), made.cast.stones.end(), [&](const auto& stone) { return stone.is_loose && std::hypot(corner.x - stone.x, corner.y - stone.y) < 1.4f * stone.wide; })) continue;
        const int column = static_cast<int>(corner.x) / 2, row = static_cast<int>(corner.y) / 2;
        if (corner.x < 0 || corner.y < 0 || column >= kCells || row >= kCells || quads[static_cast<size_t>(row * kCells + column)] < 0) continue;
        const Corner* const four = &made.corners[4 * static_cast<size_t>(quads[static_cast<size_t>(row * kCells + column)])];
        const float wide = four[0].x - four[1].x, right = (corner.x - four[1].x) / wide, down = (corner.y - four[1].y) / wide;
        // Of its two triangles, whichever way it is cut
        const float across = right + down < 1 ? four[1].z + (four[0].z - four[1].z) * right + (four[2].z - four[1].z) * down : four[3].z + (four[2].z - four[3].z) * (1 - right) + (four[0].z - four[3].z) * (1 - down);
        const float along = right > down ? four[1].z + (four[0].z - four[1].z) * right + (four[3].z - four[0].z) * down : four[1].z + (four[2].z - four[1].z) * down + (four[3].z - four[2].z) * right;
        const bool is_snow = !village.plan.snow.empty() && std::all_of(four, four + 4, [](const Corner& one) { return (one.colour >> 16 & 255) > 230; });
        asked++;
        through += std::max(across, along) > corner.z && !is_snow;
    }
    std::printf("%d corners of rims over the earth, %d below it\n", asked, through);
    check(asked > 500 && through == 0, "the earth comes out of no stone");
    check(village.plan.width() == kRoom * kTile, "all of the room was asked");
}

// Where the earth is lower than the floor one sees the painted one instead, without a grain and with stones that are none
void test_floor(const Village& village, const All& made) {
    const auto is_earth = [&](int x, int y) { return x >= 0 && y >= 0 && x < village.plan.width() && y < village.plan.height() && style_of(village.plan.ground(x, y)).has_body(); };
    int asked = 0, below = 0;
    for (size_t quad = 0; quad < made.earth; quad++) {
        const Corner* const four = &made.corners[4 * quad];
        if (std::fmod(four[1].x, 2.0f) != 0 || std::fmod(four[1].y, 2.0f) != 0 || four[2].x != four[1].x || four[0].y != four[1].y) continue;  // of a rim
        for (int i = 0; i < 4; i++) {
            bool is_inside = true;
            for (int around = 0; around < 49; around++) is_inside = is_inside && is_earth(static_cast<int>(four[i].x) + around % 7 - 3, static_cast<int>(four[i].y) + around / 7 - 3);
            asked += is_inside, below += is_inside && four[i].z < village.stands.floor + 0.02f;
        }
    }
    std::printf("%d corners of earth, %d below the floor\n", asked, below);
    check(asked > 1000 && below == 0, "the painted floor comes out of no earth");
}

// Stones that lie half below plates have been cut along their edge, and none comes up between them.
void test_plate(const All& made) {
    int on_it = 0, cut = 0, before = 0;
    for (size_t at = 4 * made.earth; at < made.corners.size(); at++) {
        const float right = made.corners[at].x - Village::kPlateLeft, down = made.corners[at].y - Village::kPlateTop;
        const float inside = std::min({right, down, Village::kPlate - right, Village::kPlate - down});
        on_it += inside > 0.3f, cut += inside > -0.3f && inside <= 0.3f;
        before += std::fabs(right - Village::kPlate / 2) < 1 && inside > -0.4f && inside <= 0.3f;
    }
    std::printf("%d corners of stones on the plates or between them, %d at their edge, %d of them at the ends of the joint\n", on_it, cut, before);
    check(on_it == 0, "no stone reaches over the edge of what lies on the floor");
    check(cut > 40, "and they are cut right along it");
    check(before > 40, "also before a joint between two of them");
}

void test_heights(bool full) {
    const Village village;
    check(GroundBodies::has(village.plan), "the village has ground with a body");
    const All made = make(village, full);
    check(!made.corners.empty() && made.corners.size() % 4 == 0, "it is of quads");
    check(made.earth > 0 && made.earth < made.corners.size() / 4, "some of them are earth and some are stone");
    float lowest = 9, highest = -9;
    int outside = 0, through = 0;
    for (const Corner& corner : made.corners) {
        const float right = corner.x - Village::kSlabsLeft, down = corner.y - Village::kSlabsTop;
        through += right > 0 && down > 0 && right < 27 && down < 9 && corner.z - village.stands.floor > 0.3f;
        lowest = std::min(lowest, corner.z - village.stands.floor), highest = std::max(highest, corner.z - village.stands.floor);
        outside += corner.x < -2 || corner.y < -2 || corner.x > kRoom * kTile + 2 || corner.y > kRoom * kTile + 2;
    }
    std::printf("%s: %zu quads, %zu of them earth, from %.2f to %.2f\n", full ? "full" : "light", made.corners.size() / 4, made.earth, static_cast<double>(lowest), static_cast<double>(highest));
    check(lowest > -4 && highest > 1 && highest < 3.5f, "it lies on its floor, and nobody trips over any of it");
    check(outside == 0, "and all of it lies in the room");
    check(through == 0, "what lies flat on the earth stays free of it");
    test_rims(village, made);
    test_floor(village, made);
    test_plate(made);
    float under = 9, over = -9;
    for (int at = 0; at < kRoom * kTile * kRoom * kTile; at += 7) {
        const float high = made.near.at(at % (kRoom * kTile), at / (kRoom * kTile));
        under = std::min(under, high), over = std::max(over, high);
    }
    check(under >= 0 && over > 0.5f && over < 3.5f, "a foot stands on it, and never below the floor");
    // All around the box, and as far from it as nothing of it is left
    float heaped = 0, level = 0;
    for (int i = 0; i < 40; i++) {
        const float along = static_cast<float>(i % 10) + 0.5f, off[] = {-0.5f, Village::kBox + 0.5f};
        const auto high_at = [&](float across, float down) { return made.near.at(Village::kBoxLeft + across, Village::kBoxTop + down); };
        heaped += (i < 20 ? high_at(along, off[i / 10]) : high_at(off[i / 10 - 2], along)) / 40;
        level += (i < 20 ? high_at(along, i < 10 ? -14 : 25) : high_at(i < 30 ? -14 : 25, along)) / 40;
    }
    std::printf("earth %.2f high at the foot of a box and %.2f away from it\n", static_cast<double>(heaped), static_cast<double>(level));
    check(heaped > level + 0.4f, "earth is heaped against whatever stands there");
    int beside = 0;
    for (const GroundForm::Near::Sprout& sprout : made.near.sprouts) beside += std::hypot(sprout.x - 96, sprout.y - 120) < 9;
    std::printf("%zu sprouts, %d of them at the post\n", made.near.sprouts.size(), beside);
    check(beside > 0, "something grows at the foot of a post");
}

// The same in winter: snow lies in the joints and over whatever is low, and is one body with the stones that look out of it.
// The steepest slope of the net there, and how high it is at most
float steepest_in(const GroundCast& cast, const Rectangle& place, float& top) {
    const int cell = cast.cell;
    float steepest = 0;
    top = 0;
    for (int y = static_cast<int>(place.top) / cell * cell; y < static_cast<int>(place.bottom); y += cell) {
        for (int x = static_cast<int>(place.left) / cell * cell; x < static_cast<int>(place.right); x += cell) {
            const float here = cast.high_at(static_cast<float>(x), static_cast<float>(y));
            top = std::max(top, here);
            for (const int down : {0, cell}) steepest = std::max(steepest, std::fabs(cast.high_at(static_cast<float>(x + cell - down), static_cast<float>(y + down)) - here) / static_cast<float>(cell));
        }
    }
    return steepest;
}

void test_winter(bool full) {
    const Village may;
    Village winter;
    winter.plan.snow = find_snow(winter.plan, {}, {}, 0, 0);
    const All bare = make(may, full), white = make(winter, full);
    const size_t stones = bare.corners.size() / 4 - bare.earth, buried = static_cast<size_t>(std::count_if(white.cast.stones.begin(), white.cast.stones.end(), [](const GroundCast::Stone& stone) { return stone.is_buried; }));
    size_t shown = 0;  // quads of stones that are not all snow
    double before = 0, after = 0;
    float highest = 0;
    int asked = 0, sunk = 0, above = 0, covered = 0, apart = 0;
    for (int y = 12 * kTile; y < 22 * kTile; y += 3) {
        for (int x = 2 * kTile; x < 22 * kTile; x += 3) {
            const float here = static_cast<float>(x), down = static_cast<float>(y), lies = white.cast.high_at(here, down), stands = white.near.at(here, down);
            before += static_cast<double>(bare.cast.high_at(here, down)), after += static_cast<double>(lies);
            asked++, sunk += stands < lies - 0.1f, above += stands > lies + 0.05f || stands < 0;
        }
    }
    for (size_t at = 4 * white.earth; at < white.corners.size(); at++) {
        const Corner &corner = white.corners[at], *const four = &white.corners[at / 4 * 4];
        const bool is_all = std::all_of(four, four + 4, [](const Corner& one) { return (one.colour >> 16 & 255) == kWhite; });
        shown += at % 4 == 0 && !is_all;
        if ((corner.colour >> 16 & 255) != kWhite) continue;
        // Over a stone that stands out of the snow lies as much more of it.
        float over = 0;
        for (const GroundCast::Stone& stone : white.cast.stones) {
            if (stone.is_buried && std::hypot(corner.x - stone.x, corner.y - stone.y) < 1.3f * std::max(stone.wide, stone.tall)) over = std::max(over, 1.05f * (stone.high - white.cast.high_at(stone.x, stone.y)));
        }
        const float off = corner.z - winter.stands.floor - white.cast.high_at(corner.x, corner.y);
        const bool is_foot = !is_all && at % 4 < 2;  // The two outer ones of a side: below the snow
        covered++, apart += off > 0.33f + over || (off < -0.06f && !is_foot), highest = std::max(highest, off);
    }
    std::printf("%s: snow %.2f high where earth is %.2f; %zu quads of stones instead of %zu; of %d places a foot sinks at %d; %d corners of stones in snow, %zu stones of %zu below it\n", full ? "full" : "light", after / asked, before / asked, shown, stones, asked, sunk, covered, buried, white.cast.stones.size());
    check(after > before + 0.4 * asked, "snow lies over the earth");
    check(shown < stones * 4 / 5 && buried > 10 && buried < white.cast.stones.size(), "and over low stones, of which only its rounding tells");
    check(bare.pillows == 0 && white.pillows > buried, "and that is drawn as the snow beside it");
    check(sunk > asked / 2 && above == 0, "a foot sinks into it, but not into the floor");
    check(highest > 0.4f, "and a single stone that stands out of it has a cushion");
    float on_plates = 0;
    for (float along = 1; along < Village::kPlate; along += 1) on_plates = std::max(on_plates, white.cast.high_at(Village::kPlateLeft + along, Village::kPlateTop + along));
    check(on_plates < 0.15f, "and stays below what lies flat on the ground, a bridge for example");
    check(covered > 50 && apart == 0, "on a stone it is one body with the snow around that");
    // The foot of one that looks out of it. Its light from above, and how bright it shows the floor there
    const auto feet = [](const All& all) {
        std::pair<int, int> dark_and_all;
        for (size_t at = 4 * all.earth; at < all.corners.size(); at++) {
            const uint32_t open = all.corners[at].colour >> 16 & 255, lit = all.corners[at].colour >> 24;
            const bool is_dark = open == 102 && lit == 92;
            dark_and_all.first += is_dark, dark_and_all.second += is_dark || (open < kWhite && open > 102 && lit < 236 && lit > 92 && at % 4 < 2);
        }
        return dark_and_all;
    };
    const auto [dark, some] = feet(white);
    std::printf("%d of %d corners at the foot of a stone that looks out of snow are as dark as a joint, of %d in May\n", dark, some, feet(bare).first);
    check(feet(bare).first > 500 && some > 100 && dark * 10 < some, "snow fills the joint beside a stone, so that is no dark line");
    float drift = 0;
    const float steepest = steepest_in(white.cast, {Village::kBoxLeft - 12, Village::kBoxTop - 12, Village::kBoxLeft + 24, Village::kBoxTop + 24}, drift);
    std::printf("a drift at the box, %.2f px high and with slopes of %.2f at most, where earth has %.2f\n", static_cast<double>(drift), static_cast<double>(steepest),
                static_cast<double>(steepest_in(bare.cast, {Village::kBoxLeft - 12, Village::kBoxTop - 12, Village::kBoxLeft + 24, Village::kBoxTop + 24}, drift)));
    check(steepest < 0.55f, "against whatever stands there it lies in a soft drift");
    test_rims(winter, white);
    test_floor(winter, white);
}

// The wind has blown the sand in the south of it into waves, and all of it lies on those. Two pebbles lie there, a large one and one below the post.
void test_sand(bool full) {
    constexpr int kFirst = 11;  // row of tiles
    const GroundForm::Pebble pebble{70, 130, 4}, hidden{Village::kTubX, Village::kTubY, 4}, at_edge{kTile + 1, 126, 3};
    Village village;
    village.plan.is_outdoors = true;
    for (size_t at = static_cast<size_t>(10 * kTile * village.plan.width()); at < village.plan.grounds.size(); at++) {
        if (village.plan.grounds[at] == Style::kGarden) village.plan.grounds[at] = Style::kDunes;
    }
    village.plan.kinds[Style::kDunes].is_there = true;
    // The bones of an animal, five ribs with two ends each. One of them is hardly higher than a slab.
    constexpr float kLeft = 152, kRight = 166, kTop = 102, kApart = 5, kThin = 1.4f;
    for (int rib = 0; rib < 5; rib++) {
        for (const float x : {kLeft, kRight}) village.footing.standing.push_back({x, kTop + kApart * static_cast<float>(rib), x, kTop + kApart * static_cast<float>(rib) + kThin});
    }
    village.stands.rises[static_cast<size_t>(112 * village.stands.width + 166)] = 48;
    GroundForm form;
    form.columns = form.rows = kRoom;
    for (int row = 0; row <= kRoom; row++) {
        for (int column = 0; column <= kRoom; column++) form.heights.push_back(row < kFirst ? 0 : 3 + 3 * std::sin(static_cast<float>(column + row) * 0.7f));
    }
    // One lies half on the earth, which is heaped against a post there.
    village.footing.standing.push_back({kTile + 1, 118, kTile + 1, 121});
    const All made = make(village, full, &form, {pebble, hidden, at_edge}), level = make(village, full);
    const auto floor_at = [&](float x, float y) { return std::max(form.height_at(static_cast<double>(x), static_cast<double>(y)), form.round_at(x, y)); };
    size_t sandy = 0;
    for (const uint8_t square : made.cast.squares) sandy += (square & GroundCast::kSand) != 0 && (square & GroundCast::kQuads) != 0;
    int asked = 0, below = 0, over = 0;
    for (size_t at = 0; at < 4 * made.earth; at++) {
        const Corner& corner = made.corners[at];
        if (corner.y < (kFirst + 1) * kTile || corner.y > (kRoom - 2) * kTile || corner.x < 2 * kTile || corner.x > (kRoom - 2) * kTile) continue;
        const float off = corner.z - village.stands.floor - floor_at(corner.x, corner.y);
        asked++, below += off < 0.02f, over += off > 3;
    }
    float top = 0;
    for (size_t at = 4 * made.earth; at < made.corners.size(); at++) {
        const Corner& corner = made.corners[at];
        if (std::hypot(corner.x - pebble.x, corner.y - pebble.y) < 1) top = std::max(top, corner.z - village.stands.floor - floor_at(corner.x, corner.y));
    }
    float drift = 0;
    const float steepest = steepest_in(made.cast, {140, 92, 178, 136}, drift);
    const float stands = made.near.at(static_cast<double>(pebble.x), static_cast<double>(pebble.y)), beside = made.near.at(static_cast<double>(pebble.x) + 8, static_cast<double>(pebble.y));
    std::printf("%s: %zu squares of sand, %d corners over its waves, %d below them; a pebble %.2f high, where a foot stands at %.2f and beside it at %.2f\n", full ? "full" : "light", sandy, asked, below, static_cast<double>(top), static_cast<double>(stands), static_cast<double>(beside));
    check(made.cast.has_sand && sandy > 300, "sand has a body of its own kind");
    check(made.cast.highest > 5 && made.cast.highest < 8 && level.cast.under.empty(), "it lies on the waves that the wind has blown");
    check(asked > 1000 && below == 0 && over == 0, "and nowhere below them");
    check(made.cast.stones.size() == level.cast.stones.size() + 2, "a pebble below something that stands there has no body");
    for (const GroundCast::Stone& stone : made.cast.stones) {
        if (stone.is_loose && stone.x < 12) std::printf("a pebble at the edge of the earth, %.2f high\n", static_cast<double>(stone.high)), check(stone.high < 0.44f * at_edge.wide + 0.02f, "one at the edge of the earth lies on the floor beside that, and not on the earth like a lid");
    }
    check(top > 1.2f && top < 3, "the other one is round");
    std::printf("a drift at the bones, %.2f px high and with slopes of %.2f at most\n", static_cast<double>(drift), static_cast<double>(steepest));
    check(drift > 0.6f && steepest < 0.55f, "sand lies against bones in one soft drift, and not in a heap for every rib");
    check(stands > beside + 0.4f, "and whoever walks there steps on it");
    village.plan.is_outdoors = false;
    check(!make(village, full).cast.has_sand, "indoors sand is a painted floor");
}

}  // namespace

// The painter lays pebbles into earth outdoors (add_pebbles). Each of the larger ones has a body, right where it is painted, and none lies below a stone or a tub.
void test_pebbles(bool full) {
    Village village;
    const int wide = village.plan.width();
    for (int at = 13 * kTile * wide; at < 17 * kTile * wide; at++) {
        if (at % wide >= kTile && at % wide < wide - kTile) village.plan.grounds[static_cast<size_t>(at)] = Style::kTrodden;
    }
    village.plan.kinds[Style::kTrodden].is_there = true;
    const All made = make(village, full);
    int painted = 0, bodies = 0;
    for (int row = 0; row < village.plan.height() / 6; row++) {
        for (int column = 0; column < wide / 6; column++) painted += pebble_in(column, row, EarthPebble::kMost).wide >= GroundForm::Pebble::kLeast;
    }
    for (const GroundCast::Stone& stone : made.cast.stones) {
        if (!stone.is_loose) continue;
        bodies++;
        const Lump lump = find_lump(stone.x, stone.y, EarthPebble::kSquare, 0.7f * EarthPebble::kMost, 100);
        check(lump.in > 0.95f && std::fabs(stone.wide - 6.3f * 0.44f) < 6.3f * 0.24f, "a pebble with a body lies where one is painted");
        check(village.plan.ground(static_cast<int>(stone.x), static_cast<int>(stone.y)) == Style::kTrodden || village.plan.ground(static_cast<int>(stone.x), static_cast<int>(stone.y)) == Style::kGarden, "in earth");
    }
    std::printf("%s: %d pebbles have a body, of %d that there could be\n", full ? "full" : "light", bodies, painted);
    check(bodies > 2 && bodies < painted, "some of them have one");
}

// A kerb of timbers along the wall in the south: the earth goes on below them and lies against them, and somebody may stand on them.
void test_timbers(bool full) {
    constexpr int kFoot = (kRoom - 1) * kTile, kEdge = kFoot - kTile;
    Village village;
    const int wide = village.plan.width();
    village.plan.is_outdoors = true;
    for (int at = kEdge * wide; at < kFoot * wide; at++) {
        if (at % wide >= kTile && at % wide < wide - kTile) village.plan.grounds[static_cast<size_t>(at)] = Style::kWoodenKerb;
    }
    village.plan.kinds[Style::kWoodenKerb].is_there = true;
    const All flat = make(village, full);
    KerbBoard board;
    board.from = kTile, board.until = wide - kTile, board.beside = kEdge + kTile / 2.0;
    const Rectangle place = board.place(village.stands.x, village.stands.y);
    village.footing.timbers.push_back(place);
    village.footing.standing.push_back({place.left, place.top, place.right, place.top}), village.footing.standing.push_back({place.left, place.bottom, place.right, place.bottom});
    const All made = make(village, full);
    float before = 0, beside = 0, highest = 0, below = 0;
    int stands = 0, count = 0;
    for (int x = 2 * kTile; x < wide - 2 * kTile; x += 3, count++) {
        const float across = static_cast<float>(x), edge = static_cast<float>(kEdge);
        before += flat.cast.high_at(across, edge - 0.5f), beside += made.cast.high_at(across, edge - 0.5f);
        highest = std::max(highest, made.cast.high_at(across, edge)), below = std::max(below, made.cast.high_at(across, edge + 4));
        stands += made.near.at(x, board.beside) == KerbBoard::kHigh && made.near.beside_timbers(x, board.beside) < KerbBoard::kHigh - 0.4f;
    }
    before /= static_cast<float>(count), beside /= static_cast<float>(count);
    std::printf("earth %.2f high beside a painted kerb and %.2f beside timbers, %.2f at most, %.2f below them\n", static_cast<double>(before), static_cast<double>(beside), static_cast<double>(highest), static_cast<double>(below));
    check(beside > before + 0.2f && beside > 0.3f, "it lies against them");
    check(highest < KerbBoard::kHigh - 0.35f && below < KerbBoard::kHigh - 0.5f, "and never comes over their edge or through them");
    check(stands == count, "somebody stands on them, and what lies there goes on below");
    int through = 0;
    for (const GroundForm::Near::Sprout& sprout : made.near.sprouts) through += sprout.y > place.top;
    for (const GroundCast::Crumb& crumb : made.cast.crumbs) through += (static_cast<float>(crumb.row) + 0.5f) * GroundCast::Crumb::kStep > static_cast<float>(kEdge + kTile / 2);
    check(through == 0, "nothing grows or lies in them");
}

int main() {
    for (const bool full : {true, false}) test_heights(full), test_winter(full), test_sand(full), test_pebbles(full), test_timbers(full);
    return result();
}
