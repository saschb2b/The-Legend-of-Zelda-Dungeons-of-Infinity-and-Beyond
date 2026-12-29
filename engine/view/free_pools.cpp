#include "view/free_pools.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <limits>

#include "view/cells.h"
#include "view/chance.h"
#include "view/ground_reader.h"
#include "view/room_cells.h"
#include "view/sheet.h"
#include "view/tile_pictures.h"

namespace beyond {

namespace {

// In pixels, where nothing else is said
constexpr int kFar = 20;                        // further from the shore nothing changes any more
constexpr int kStraight = 5, kSlanting = 7;     // a step to the next one, in fifths of a pixel
constexpr float kInner = 5;                     // how wide each of the bands is
constexpr float kReach = 9;                     // so far around the bands the floor belongs to it
constexpr float kLeast = 0.37f, kFilm = 0.95f;  // as deep it is at least where somebody wades, and at most in a film
// The edge lies so far out from all of the colour where nothing holds it back, and so much further in or out where something does. Around a corner it needs
// more room to be round.
constexpr float kOut = 4.8f, kSway = 3.1f, kFold = 0.8f, kCorner = 0.5f;
// What holds it back: a stone that is lighter than others, and the way from the next joint. In a joint nothing does.
constexpr float kStone = 6, kJoint = 9, kDome = 2.5f, kFarthest = 7;
constexpr float kSlope = 9, kBloodSlope = 12;   // from the end of the film to where it is as deep as it gets
constexpr int kLump = 12;                       // as wide is a lump of the floor that looks out of it, about,
constexpr float kFew = 0.80f, kSteep = 5.5f;    // that share of them is not there, and so steep they are

float smooth(float at) { return at * at * (3 - 2 * at); }

// Soft hills of so many pixels, between -1 and 1. Adds a row of them, so high. With `few` that share of them is missing, and all others are equally high.
void add_hills(std::vector<float>& row, int left, int y, int wide, int which, float high, float few = 0) {
    const float down = smooth((static_cast<float>(y % wide) + 0.5f) / static_cast<float>(wide));
    const auto corner = [&](int column, int line) {
        const float own = static_cast<float>(chance(column, line, which));
        return few <= 0 ? own : own > few ? 1 : 0.2f;
    };
    const auto at = [&](int column) {
        const float above = corner(column, y / wide), below = corner(column, y / wide + 1);
        return above + (below - above) * down;
    };
    const int width = static_cast<int>(row.size());
    for (int x = 0; x < width;) {
        const int column = (left + x) / wide, end = std::min((column + 1) * wide - left, width);
        const float first = at(column), next = at(column + 1);
        for (; x < end; x++) {
            const float across = smooth((static_cast<float>(left + x - column * wide) + 0.5f) / static_cast<float>(wide));
            row[static_cast<size_t>(x)] += std::clamp(((first + (next - first) * across) * 2 - 1) * 1.5f, -1.0f, 1.0f) * high;
        }
    }
}

// The same, but they go up and down everywhere, at least once in so many pixels.
void add_folds(std::vector<float>& row, int left, int y, int wide, int which, float high) {
    // Each corner of a square leans to one of eight sides.
    constexpr float kSlanted = 0.7071f, kSides[8][2] = {{1, 0}, {kSlanted, kSlanted}, {0, 1}, {-kSlanted, kSlanted}, {-1, 0}, {-kSlanted, -kSlanted}, {0, -1}, {kSlanted, -kSlanted}};
    struct Line {
        float start, slope;
    };
    const float down = (static_cast<float>(y % wide) + 0.5f) / static_cast<float>(wide), part = smooth(down);
    const auto at = [&](int column, float corner) {
        Line both[2];
        for (const int below : {0, 1}) {
            const float* const side = kSides[static_cast<int>(chance(column, y / wide + below, which) * 8)];
            both[below] = {side[1] * (down - static_cast<float>(below)) - side[0] * corner, side[0]};
        }
        return Line{both[0].start + (both[1].start - both[0].start) * part, both[0].slope + (both[1].slope - both[0].slope) * part};
    };
    const int width = static_cast<int>(row.size());
    for (int x = 0; x < width;) {
        const int column = (left + x) / wide, end = std::min((column + 1) * wide - left, width);
        const Line first = at(column, 0), next = at(column + 1, 1);
        for (; x < end; x++) {
            const float across = (static_cast<float>(left + x - column * wide) + 0.5f) / static_cast<float>(wide);
            const float here = first.start + first.slope * across, there = next.start + next.slope * across;
            row[static_cast<size_t>(x)] += (here + (there - here) * smooth(across)) * 1.8f * high;
        }
    }
}

struct Maps {
    RoomTiles::Map floor, water, walls;  // the last one has some, too: the moat of the castle
};
Maps maps_of(bool upper) {
    return upper ? Maps{RoomTiles::kFloor, RoomTiles::kWater, RoomTiles::kWalls} : Maps{RoomTiles::kFloorLower, RoomTiles::kWaterLower, RoomTiles::kWaterLower};
}

}  // namespace

// --- What there is ---------------------------------------------------------------------------------------------------

std::vector<uint8_t> FreePools::kinds(const RoomTiles& tiles, bool upper) {
    const int columns = tiles.columns, rows = tiles.rows;
    std::vector<uint8_t> kinds(static_cast<size_t>(columns * rows));
    std::vector<int> next;
    for (const int map : {maps_of(upper).water, maps_of(upper).walls}) {
        for (int at = 0; at < columns * rows; at++) {
            const uint32_t tile = tiles.at(map, at % columns, at / columns);
            const Liquid liquid = Sheet::liquid(tile);
            if (liquid == Liquid::kNone || (liquid == Liquid::kBlue && tiles.has_bed)) continue;
            uint8_t& kind = kinds[static_cast<size_t>(at)];
            if (kind != kFree && Sheet::is_film(tile)) next.push_back(at);
            kind = kind == kFree || Sheet::is_film(tile) ? kFree : kBuilt;
        }
    }
    while (!next.empty()) {
        const int column = next.back() % columns, row = next.back() / columns;
        next.pop_back();
        for (int i = 0; i < 9; i++) {
            const int x = column + i % 3 - 1, y = row + i / 3 - 1;
            if (x < 0 || y < 0 || x >= columns || y >= rows) continue;
            uint8_t& kind = kinds[static_cast<size_t>(y * columns + x)];
            if (kind != kBuilt) continue;
            kind = kFree;
            next.push_back(y * columns + x);
        }
    }
    return kinds;
}

FreePools::Part FreePools::read(const Sheet& sheet, const TilePictures& pictures, const RoomTiles& tiles, bool upper) {
    constexpr int kAround = 2;  // tiles
    const std::vector<uint8_t> kinds = FreePools::kinds(tiles, upper);
    int left = tiles.columns, top = tiles.rows, right = 0, bottom = 0;
    for (int at = 0; at < tiles.columns * tiles.rows; at++) {
        if (kinds[static_cast<size_t>(at)] != kFree) continue;
        left = std::min(left, at % tiles.columns), right = std::max(right, at % tiles.columns + 1);
        top = std::min(top, at / tiles.columns), bottom = std::max(bottom, at / tiles.columns + 1);
    }
    Part part;
    if (right <= left) return part;
    left = std::max(left - kAround, 0), top = std::max(top - kAround, 0), right = std::min(right + kAround, tiles.columns), bottom = std::min(bottom + kAround, tiles.rows);
    part.left = left * kTile;
    part.top = top * kTile;
    part.width = (right - left) * kTile;
    part.height = (bottom - top) * kTile;
    const size_t stride = static_cast<size_t>(part.width), count = stride * static_cast<size_t>(part.height);
    part.drawn.assign(count, 0);
    part.floor.assign(count, 0);
    std::vector<uint8_t> hands(count), maps(count);
    const Maps from = maps_of(upper);
    for (int row = top; row < bottom; row++) {
        for (int column = left; column < right; column++) {
            part.tiles.push_back(kinds[static_cast<size_t>(row * tiles.columns + column)]);
            const size_t to = static_cast<size_t>((row - top) * kTile) * stride + static_cast<size_t>((column - left) * kTile);
            const auto lay = [&](uint32_t tile, std::vector<uint32_t>& picture) {
                if (tile) pictures.lay(tile, 0, 0, &picture[to], &hands[to], &maps[to], stride);
            };
            // The floor goes on below scenery.
            const uint32_t floor = tiles.at(from.floor, column, row);
            const bool is_bare = sheet.prop(floor, Sheet::kFloor).shape == Prop::kFlat;
            lay(is_bare ? floor : find_bare_floor(sheet, [&](int far) { return tiles.at(from.floor, column + far, row); }), part.floor);
            if (part.tiles.back() == kNone) {
                if (ground_tile(floor).ground == GroundStyle::kRugHem) part.hems.push_back(static_cast<int>(part.tiles.size()) - 1);
                continue;
            }
            for (const int map : {from.water, from.walls}) {
                const uint32_t tile = tiles.at(map, column, row);
                if (Sheet::liquid(tile) != Liquid::kNone) lay(tile, part.drawn);
            }
        }
    }
    return part;
}

// --- How it is painted -----------------------------------------------------------------------------------------------

// So many pixels at once take a tenth of a millisecond on a PC.
const FreePools::Phase FreePools::kPhases[] = {
    {&FreePools::look, 10000},
    {&FreePools::go_down, 6000},
    {&FreePools::go_up, 9000, true},
    {&FreePools::find_bands, 12000},
    {&FreePools::find_usual, 60000},
    {&FreePools::find_stones, 5000},
    {&FreePools::leave_joints, 12000},
    {&FreePools::return_to_joints, 12000, true},
    {&FreePools::raise_stones, 40000},
    {&FreePools::add_sways, 8000},
    {&FreePools::blur, 12000},
    {&FreePools::blur_more, 15000},
    {&FreePools::find_edge, 8000},
    // Its skin pulls the edge round: first no tongue is narrower than five pixels, and then no bay.
    {&FreePools::look_beside<true>, 50000},
    {&FreePools::pull<true>, 50000},
    {&FreePools::look_beside<false>, 50000},
    {&FreePools::pull<false>, 50000},
    {&FreePools::look_beside<false>, 50000},
    {&FreePools::pull<false>, 50000},
    {&FreePools::look_beside<true>, 50000},
    {&FreePools::pull<true>, 50000},
    {&FreePools::sink, 10000},
    {&FreePools::finish, 7000},
};

bool FreePools::step() {
    if (phase_ == std::size(kPhases) || part_.width == 0) return false;
    const Phase& phase = kPhases[phase_];
    const int last = std::min(row_ + std::max(phase.pixels / part_.width, 1), part_.height);
    for (; row_ < last; row_++) (this->*phase.paint)(phase.goes_up ? part_.height - 1 - row_ : row_);
    if (row_ == part_.height) phase_++, row_ = 0;
    if (phase_ == std::size(kPhases) && part_.is_thick) {
        for (const int tile : part_.hems) wet_hem(tile);
    }
    return true;
}

void FreePools::Sums::begin(int wide, int high) {
    width = wide;
    height = high;
    all.assign(static_cast<size_t>((wide + 1) * (high + 1)), 0);
}

void FreePools::Sums::add(const std::vector<float>& values, int y) {
    double row = 0;
    for (int x = 0; x < width; x++) {
        row += static_cast<double>(values[static_cast<size_t>(y * width + x)]);
        all[place(x + 1, y + 1)] = all[place(x + 1, y)] + row;
    }
}

float FreePools::Sums::mean(int x, int y, int far) const {
    const int left = std::max(x - far, 0), top = std::max(y - far, 0), right = std::min(x + far + 1, width), bottom = std::min(y + far + 1, height);
    return static_cast<float>((all[place(right, bottom)] - all[place(left, bottom)] - all[place(right, top)] + all[place(left, top)]) / ((right - left) * (bottom - top)));
}

// Both bands belong to its own tiles. So it goes on below whatever else is right beside its colour: a wall, a rug.
void FreePools::find_covers() {
    const int columns = part_.width / kTile, rows = part_.height / kTile;
    covers_.assign(part_.tiles.size(), 0);
    const auto is_drawn = [&](int x, int y) { return x >= 0 && y >= 0 && x < part_.width && y < part_.height && part_.drawn[at(x, y)]; };
    for (int tile = 0; tile < columns * rows; tile++) {
        if (part_.tiles[static_cast<size_t>(tile)] != kNone) continue;
        const int left = tile % columns * kTile, top = tile / columns * kTile;
        for (int i = -1; i <= kTile; i++) {
            if (is_drawn(left + i, top - 1) || is_drawn(left + i, top + kTile) || is_drawn(left - 1, top + i) || is_drawn(left + kTile, top + i)) covers_[static_cast<size_t>(tile)] = 1;
        }
    }
}

// Where the ways begin: from a film to the floor beside it, and from everything else to a film. All of the colour can end at a wall, and there it is as deep as
// elsewhere.
void FreePools::look(int y) {
    if (y == 0) {
        find_covers();
        const size_t count = part_.drawn.size();
        to_dry_.resize(count), to_film_.resize(count), bright_.resize(count);
    }
    for (int x = 0; x < part_.width; x++) {
        const size_t i = at(x, y);
        const bool is_covered = covers_[static_cast<size_t>(y / kTile * (part_.width / kTile) + x / kTile)];
        to_dry_[i] = is_covered ? -1 : part_.drawn[i] ? kFar * kStraight : 0;
        to_film_[i] = is_covered ? -1 : is_film(i) ? 0 : kFar * kStraight;
        const uint32_t colour = part_.floor[i];
        if (!colour) continue;
        bright_[i] = static_cast<float>(colour & 255) * 0.30f + static_cast<float>(colour >> 8 & 255) * 0.59f + static_cast<float>(colour >> 16 & 255) * 0.11f;
        all_ += static_cast<double>(bright_[i]), known_++;
    }
}

// Every pixel of a row gets the way to the nearest one that is 0, over those that are done: the row before it, and what lies beside it on one side.
void FreePools::go(std::vector<int>& ways, int y, int back) const {
    const int width = part_.width, other = y + back;
    const bool has_other = other >= 0 && other < part_.height;
    int* const row = &ways[at(0, y)];
    const int* const before = has_other ? &ways[at(0, other)] : nullptr;
    const auto look = [](int& way, int from, int step) {
        if (from >= 0) way = std::min(way, from + step);
    };
    for (int i = 0; i < width; i++) {
        const int x = back < 0 ? i : width - 1 - i;
        int way = row[x];
        if (way <= 0) continue;
        if (i > 0) look(way, row[x + back], kStraight);
        if (before) {
            look(way, before[x], kStraight);
            if (x > 0) look(way, before[x - 1], kSlanting);
            if (x + 1 < width) look(way, before[x + 1], kSlanting);
        }
        row[x] = way;
    }
}

void FreePools::go_down(int y) {
    if (y == 0) {
        usual_ = known_ > 0 ? static_cast<float>(all_ / known_) : 0;
        lights_.begin(part_.width, part_.height);
    }
    for (int x = 0; x < part_.width; x++) {
        const size_t i = at(x, y);
        if (!part_.floor[i]) bright_[i] = usual_;
    }
    lights_.add(bright_, y);
    go(to_dry_, y, -1);
    go(to_film_, y, -1);
}

void FreePools::go_up(int y) {
    go(to_dry_, y, 1);
    go(to_film_, y, 1);
}

void FreePools::find_bands(int y) {
    if (y == 0) within_.resize(part_.drawn.size()), bands_.begin(part_.width, part_.height);
    for (int x = 0; x < part_.width; x++) {
        const size_t i = at(x, y);
        const float film = static_cast<float>(to_film_[i]) / kStraight - 0.5f;
        within_[i] = to_film_[i] < 0 ? kInner : is_film(i) ? std::min(static_cast<float>(to_dry_[i]) / kStraight - 0.5f, kInner - 0.25f) : part_.drawn[i] ? kInner + film : -film;
    }
    bands_.add(within_, y);
}

// So are floors drawn: joints are dark lines, and of two stones the lighter one lies higher.
FreePools::Tones FreePools::tones(int x, int y) const {
    const float here = lights_.mean(x, y, 1) * 0.5f + bright_[at(x, y)] * 0.5f, near = lights_.mean(x, y, 3), far = lights_.mean(x, y, 15);
    return {(near - here) / (near + 12), (near - far) / (far + 12)};
}

// How much darker and lighter they are depends on the floor. Some of its pixels tell it.
void FreePools::find_usual(int y) {
    constexpr int kEvery = 3;
    if ((part_.top + y) % kEvery != 1) return;
    for (int x = (kEvery + 1 - part_.left % kEvery) % kEvery; x < part_.width; x += kEvery) {
        const size_t i = at(x, y);
        if (within_[i] < -6 || within_[i] > 8 || to_film_[i] < 0) continue;
        const Tones here = tones(x, y);
        darker_ += std::fabs(here.dark), lighter_ += std::fabs(here.light), seen_++;
    }
}

bool FreePools::is_near(size_t i) const { return to_film_[i] >= 0 && within_[i] > -1.5f * kReach && within_[i] < 2.5f * kReach; }

void FreePools::find_stones(int y) {
    if (y == 0) {
        darker_ = darker_ / seen_ + 0.02f, lighter_ = lighter_ / seen_ + 0.02f;  // On an even floor there is next to nothing.
        high_.assign(part_.drawn.size(), 0), to_joint_.assign(part_.drawn.size(), kFar * kStraight);
    }
    for (int x = 0; x < part_.width; x++) {
        const size_t i = at(x, y);
        if (!is_near(i)) continue;
        const Tones here = tones(x, y);
        const float joint = std::clamp(here.dark / darker_ * 0.9f - 0.15f, 0.0f, 1.0f);
        if (joint > 0.55f) to_joint_[i] = 0;
        high_[i] = std::clamp(here.light / lighter_ * 0.7f, -1.0f, 1.0f) * kStone - joint * kJoint;
    }
}

void FreePools::leave_joints(int y) { go(to_joint_, y, -1); }

void FreePools::return_to_joints(int y) { go(to_joint_, y, 1); }

void FreePools::raise_stones(int y) {
    if (y == 0) all_ = known_ = 0;
    for (int x = 0; x < part_.width; x++) {
        const size_t i = at(x, y);
        if (!is_near(i)) continue;
        high_[i] += std::min(static_cast<float>(to_joint_[i]) / kStraight, kFarthest) * kDome;
        if (std::fabs(within_[i] - 2) < 7) all_ += static_cast<double>(high_[i]), known_++;
    }
}

// Where a floor tells little, the edge goes its own way.
void FreePools::add_sways(int y) {
    if (y == 0) usual_ = known_ > 0 ? static_cast<float>(all_ / known_) : 0, highs_.begin(part_.width, part_.height);
    const float sways = part_.is_thick ? 1.2f : 1.8f - 0.9f * part_.stones;
    line_.assign(static_cast<size_t>(part_.width), 0);
    add_hills(line_, part_.left, part_.top + y, part_.is_thick ? 19 : 14, part_.seed + 1, 3.5f * sways);
    add_hills(line_, part_.left, part_.top + y, 37, part_.seed + 4, 2.5f * sways);
    add_folds(line_, part_.left, part_.top + y, 23, part_.seed + 2, 1.5f * sways);
    for (int x = 0; x < part_.width; x++) {
        const size_t i = at(x, y);
        high_[i] = is_near(i) ? (high_[i] - usual_) * part_.stones + line_[static_cast<size_t>(x)] : 0;
    }
    highs_.add(high_, y);
}

// What is small on a floor does not show in the edge.
void FreePools::blur(int y) {
    if (y == 0) blurred_.begin(part_.width, part_.height);
    for (int x = 0; x < part_.width; x++) high_[at(x, y)] = highs_.mean(x, y, 1);
    blurred_.add(high_, y);
}

// From now on it is between -1 and 1.
void FreePools::blur_more(int y) {
    for (int x = 0; x < part_.width; x++) high_[at(x, y)] = std::tanh(blurred_.mean(x, y, 2) / kSway);
}

// It ends somewhere between all of the colour and the end of the outer band. Here and there a lump of the floor looks out of it, but it hardly reaches into all of the
// colour, or a narrow pool would be cut in two. What is thick covers them.
void FreePools::find_edge(int y) {
    if (y == 0) inside_.assign(part_.drawn.size(), -kFar), is_free_.assign(part_.drawn.size(), 0);
    line_.assign(static_cast<size_t>(part_.width), 0);
    lumps_.assign(static_cast<size_t>(part_.width), 0);
    add_folds(line_, part_.left, part_.top + y, 12, part_.seed + 6, kFold);
    if (!part_.is_thick) add_hills(lumps_, part_.left, part_.top + y, kLump, part_.seed + 9, 1, kFew);
    for (int x = 0; x < part_.width; x++) {
        const size_t i = at(x, y);
        const bool is_built = part_.drawn[i] && part_.tiles[static_cast<size_t>(y / kTile * (part_.width / kTile) + x / kTile)] != kFree;
        if (is_built || within_[i] < -kReach || to_film_[i] < 0) continue;
        const float soft = std::clamp(bands_.mean(x, y, 5), within_[i] - 3, within_[i] + 3.5f);
        const float out = kOut - high_[i] * kSway + line_[static_cast<size_t>(x)] + kCorner * std::max(within_[i] - soft, 0.0f);
        inside_[i] = soft - kInner + out;
        is_free_[i] = 1;
        if (part_.is_thick) continue;
        const float lump = 0.74f - lumps_[static_cast<size_t>(x)] - 0.20f * high_[i], further_in = smooth(std::clamp((within_[i] - kInner + 1) / 4, 0.0f, 1.0f));
        inside_[i] = std::min(inside_[i], std::max(lump * kSteep + 9 * further_in, -4.0f));
    }
    for (const Outlet& outlet : part_.outlets) run_out(outlet, y);
}

// Through a notch it comes as wide as that is, stones and all, and goes on into its own film, where nothing holds it on both sides any more. It begins a little inside of the
// basin, whose own liquid ends there.
void FreePools::run_out(const Outlet& outlet, int y) {
    constexpr float kBefore = 6, kAfter = 11, kNarrow = 3, kWider = 0.35f, kDeep = 5, kBeside = 4;
    for (int x = 0; x < part_.width; x++) {
        const float right = static_cast<float>(part_.left + x) + 0.5f - outlet.column * kTile, down = static_cast<float>(part_.top + y) + 0.5f - outlet.row * kTile;
        const float along = right * static_cast<float>(outlet.right) + down * static_cast<float>(outlet.down);
        const float aside = std::fabs(right * static_cast<float>(outlet.down) + down * static_cast<float>(outlet.right));
        const float in = kNarrow + std::max(along - kTile / 2.0f, 0.0f) * kWider - aside;
        if (along < -kBefore || along > kAfter || in < -kBeside) continue;
        const size_t i = at(x, y);
        const float here = in > 0 ? kDeep : in;
        inside_[i] = is_free_[i] ? std::max(inside_[i], here) : here;
        within_[i] = std::max(within_[i], kInner + std::min(in, 0.0f));
        is_free_[i] = 1;
    }
}

// The least or the most of a round part around each pixel: first of three beside each other,
template <bool kToLeast>
void FreePools::look_beside(int y) {
    constexpr float kNothing = kToLeast ? std::numeric_limits<float>::max() : std::numeric_limits<float>::lowest();
    const auto further = [](float one, float other) { return kToLeast ? std::min(one, other) : std::max(one, other); };
    if (y == 0) beside_.resize(inside_.size());
    line_.assign(static_cast<size_t>(part_.width) + 2, kNothing);
    for (int x = 0; x < part_.width; x++) line_[static_cast<size_t>(x) + 1] = is_free_[at(x, y)] ? inside_[at(x, y)] : kNothing;
    for (int x = 0; x < part_.width; x++) {
        const float* const near = &line_[static_cast<size_t>(x)];
        beside_[at(x, y)] = further(further(near[0], near[1]), near[2]);
    }
}

// and then of these in five rows.
template <bool kToLeast>
void FreePools::pull(int y) {
    const auto further = [](float one, float other) { return kToLeast ? std::min(one, other) : std::max(one, other); };
    const float* rows[5];
    for (int i = 0; i < 5; i++) rows[i] = &beside_[at(0, std::clamp(y + i - 2, 0, part_.height - 1))];
    for (int x = 0; x < part_.width; x++) {
        if (!is_free_[at(x, y)]) continue;
        const int left = std::max(x - 1, 0), right = std::min(x + 1, part_.width - 1);
        float here = further(rows[0][x], rows[4][x]);
        for (int i = 1; i < 4; i++) here = further(here, further(rows[i][left], rows[i][right]));
        inside_[at(x, y)] = here;
    }
}

// Its bed sinks from the edge on: a film first, and then down to where it is deepest, over stones a little later. Here it lies on a shelf and there it falls steeply, or its
// colour would have straight sides where the drawing has them. Blood has the same border all around. On the other side of the edge the floor is damp for some pixels.
void FreePools::sink(int y) {
    constexpr float kFilmEnds = 1.2f, kThere = 0.374f, kDamp = 3.5f;
    if (y == 0) deeps_.assign(inside_.size(), -kHighest);
    line_.assign(static_cast<size_t>(part_.width), 0);
    add_folds(line_, part_.left, part_.top + y, 21, part_.seed + 5, 5);
    add_hills(line_, part_.left, part_.top + y, 13, part_.seed + 6, 2.5f);
    for (int x = 0; x < part_.width; x++) {
        const size_t i = at(x, y);
        if (!is_free_[i]) continue;
        const float in = inside_[i], stone = high_[i], colour = within_[i] - kInner + 2 - 2.5f * stone;
        float deep = in * kThere / kFilmEnds;
        if (in < 0) deep = std::max(deep, in * 0.08f - 0.14f) - smooth(std::clamp((-in - kDamp) / 5, 0.0f, 1.0f));
        else if (in > kFilmEnds) deep = kThere + (in - kFilmEnds) * (0.10f - 0.05f * stone);
        const float down = part_.is_thick ? smooth(std::clamp((in - 1 - 1.5f * stone) / kBloodSlope, 0.0f, 1.0f)) * smooth(std::clamp(colour / 4, 0.0f, 1.0f))
                                          : smooth(std::clamp((in - 3 - stone + line_[static_cast<size_t>(x)]) / kSlope, 0.0f, 1.0f)) * smooth(std::clamp(in / 3, 0.0f, 1.0f));
        deep += (kDeepest - deep) * down;
        deeps_[i] = std::max(deep, -kHighest);
    }
}

// Its skin is no finer than a pixel. Who wades has some around his feet, but for the lumps, and who does not has no more than a film below them. Where the part of
// the floor ends that belongs to it nothing is damp any more, or one would see that end.
void FreePools::finish(int y) {
    if (y == 0) result_ = {part_.width, part_.height, std::vector<uint8_t>(deeps_.size() * 4)};
    for (int x = 0; x < part_.width; x++) {
        const size_t i = at(x, y);
        if (!is_free_[i]) continue;
        float sum = 0, all = 0;
        for (int near = 0; near < 9; near++) {
            const int across = x + near % 3 - 1, down = y + near / 3 - 1;
            if (across < 0 || down < 0 || across >= part_.width || down >= part_.height || !is_free_[at(across, down)]) continue;
            const float share = near == 4 ? 4.0f : near % 2 == 0 ? 1.0f : 2.0f;
            sum += deeps_[at(across, down)] * share;
            all += share;
        }
        const float in = within_[i] - kInner, beyond = -within_[i];
        const float least = inside_[i] < 1 ? -kHighest : kLeast + in * (in > 0 ? 0.10f : 0.80f);
        const float most = std::min(kFilm + in * (in > 0 ? 0.60f : 0.08f), beyond > 4 ? (kReach - 1 - beyond) * 0.25f - kHighest : kDeepest);
        const float deep = std::clamp(sum / all, least, std::max(least, most));
        result_.rgba[i * 4] = static_cast<uint8_t>(std::clamp((deep + kHighest) / (kDeepest + kHighest) * 255 + 0.5f, 0.0f, 255.0f));
        result_.rgba[i * 4 + 1] = 255;
    }
}

// The pool goes under the rug. Leave the rolled edge and the ends of its threads above the surface. The cloth takes up some of the red.
// Green tells the shader that this edge belongs to a free pool. Otherwise it lays the joints of a stone curb across the gold.
void FreePools::wet_hem(int tile) {
    if (!covers_[static_cast<size_t>(tile)]) return;
    const int columns = part_.width / kTile, left = tile % columns * kTile, top = tile / columns * kTile;
    const auto along = [&](int x, int y, int dx, int dy) {
        if (x < 0 || x >= part_.width || y < 0 || y >= part_.height || !part_.drawn[at(x, y)]) return;
        if (part_.tiles[static_cast<size_t>(y / kTile * columns + x / kTile)] != kFree) return;
        const int fringe = dy && chance(x, y, 31) >= 0.5 ? 2 : 1;
        for (int i = -fringe; i < kTile; i++) {
            uint8_t* const here = &result_.rgba[4 * at(x + (i + 1) * dx, y + (i + 1) * dy)];
            // 51 is the surface. Each pixel further in is a tenth of a pixel higher.
            const uint8_t depth = static_cast<uint8_t>(37 - 5 * i);
            here[0] = i < 0 ? depth : std::max(here[0], depth);
            here[1] = 255;
        }
    };
    for (int i = 0; i < kTile; i++) {
        along(left - 1, top + i, 1, 0);
        along(left + kTile, top + i, -1, 0);
        along(left + i, top - 1, 0, 1);
        along(left + i, top + kTile, 0, -1);
    }
}

}  // namespace beyond
