#include "view/room_shade.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace beyond {

namespace {

constexpr float kGolden = 2.39996323f;  // the angle from one point of a disc to the next that spreads any number of them evenly
constexpr int kWhole = 1024;            // what one ray counts

// Which pixels a ray steps to beside its way: half of a pixel at most, and every ray another one, so that all together have smooth edges.
float phase_of(int ray) {
    const float turn = static_cast<float>(ray) * 0.618034f;
    return turn - std::floor(turn);
}

// Calls `visit(row, column)` for all pixels of some rows, a small square after the other: what is turned over lies far apart in the memory otherwise.
template <typename Visit>
void each_square(size_t width, size_t from, size_t till, Visit&& visit) {
    constexpr size_t kSide = 16;
    for (size_t top = from; top < till; top += kSide) {
        for (size_t left = 0; left < width; left += kSide) {
            for (size_t row = top; row < std::min(top + kSide, till); row++) {
                for (size_t column = left; column < std::min(left + kSide, width); column++) visit(row, column);
            }
        }
    }
}

constexpr int kSquare = 8;  // pixels, of those in which something is dark
constexpr int squares_in(int length) { return (length - 1) / kSquare + 1; }

constexpr int16_t narrow(int value) { return static_cast<int16_t>(value); }

// `value` times kPart / kOf, down to a whole number, or to the nearest one.
template <int kPart, int kOf>
constexpr uint16_t times(uint16_t value) {
    static_assert(kPart * 65536 % kOf == 0 && kPart * 65536 / kOf < 65536);
    return static_cast<uint16_t>((static_cast<uint32_t>(value) * static_cast<uint16_t>(kPart * 65536 / kOf)) >> 16);
}
template <int kPart, int kOf>
constexpr uint16_t scaled(uint16_t value) { return static_cast<uint16_t>((times<2 * kPart, kOf>(value) + 1) >> 1); }

// What lies on top of something is only kept from it by what rises over that. Nothing is as high as this.
constexpr int16_t top_of(int16_t rise) {
    constexpr int16_t kHighest = 24000;
    return rise & HeightMap::kHasFloor ? int16_t{0} : std::min(rise, kHighest);
}

// The way of a ray down in one row, from 4 to 16000 steps of height. All of its numbers have 16 bits, so a processor takes eight places at a time. They
// come straight from floats, or GCC does not see that they have no more bits, and takes four.
struct WayDown {
    int16_t fall, half;
    uint16_t scale, part;  // the way times the first one is from 8192 to 16384, and times the second one 65536 kWhole

    explicit WayDown(float steps) : fall(static_cast<int16_t>(steps)), half(static_cast<int16_t>(steps / 2)) {
        float larger = 1;
        while (steps * larger < 1 << 13) larger *= 2;
        scale = static_cast<uint16_t>(larger);
        part = static_cast<uint16_t>(static_cast<float>(kWhole << 16) / (steps * larger));
    }
    // So much of it, of kWhole, lies between two heights over a level.
    template <bool kHangs>
    uint16_t dark(int16_t low, int16_t high, int16_t level) const {
        const int16_t bottom = narrow(level - half), top = narrow(bottom + fall);
        const int16_t upper = std::min(std::max(high, bottom), top), lower = kHangs ? std::min(std::max(low, bottom), upper) : bottom;
        const uint16_t much = static_cast<uint16_t>(static_cast<uint16_t>(upper - lower) * scale);
        return static_cast<uint16_t>((static_cast<uint32_t>(much) * part) >> 16);
    }
    // The lower end of what is dark, where something hangs as low as that. What the ray has left behind long ago does not count any more.
    int16_t under(int16_t passed, int16_t carried, int16_t low) const {
        const int16_t before = carried > narrow(-half) ? passed : HeightMap::kOpen;
        return narrow(std::max<int16_t>(std::min(before, low), 0) - fall);
    }
};

}  // namespace

RoomShadeBuilder::RoomShadeBuilder(const HeightMap& heights, const Slant& fall, int beside) : heights_(heights), fall_(fall), beside_(beside) {}
RoomShadeBuilder::RoomShadeBuilder(const HeightMap& heights, const Slant& fall, int beside, const RoomShade& known)
    : heights_(heights), fall_(fall), beside_(beside), known_(&known), pixels_(kFewPixels), rays_(kRays) {}

bool RoomShadeBuilder::step() {
    constexpr int kBegins = 13, kRows = 64;
    if (heights_.rises.empty()) return false;
    const int ray = done_ - kBegins, first = (ray - rays_) * kRows;
    if (known_ && first >= 0) return finish_known(ray - rays_) && ++done_;
    if (first >= heights_.height + kRows) return false;
    if (ray >= 0 && first < 0 && cast(ray)) return true;
    if (first >= heights_.height && lay_feet()) return true;
    if (ray < 0) begin(done_);
    else if (first >= heights_.height) cut_off(), find_dark(0, shade_.height), find_parts();
    else if (first >= 0) finish(first, std::min(first + kRows, heights_.height));
    done_++;
    return true;
}

void RoomShadeBuilder::begin(int part) {
    const size_t size = heights_.rises.size(), width = static_cast<size_t>(heights_.width), height = static_cast<size_t>(heights_.height);
    if (part < 10) {
        // Memory that nobody has touched yet takes longer than all else.
        Found& found = found_[part / 5];
        if (part % 5 == 0) found.dark.assign(size, 0);
        if (part % 5 == 1 && !known_) found.around.assign(size, 0);
        if (part % 5 == 2) found.above.assign(size, 0);
        if (part % 5 == 3) found.first.assign(size, std::numeric_limits<int16_t>::max());
        if (part % 5 == 4) found.last.assign(size, 0);
        return;
    }
    if (part == 10) {
        if (known_) shade_ = {known_->width, known_->height, known_->x, known_->y, std::vector<uint8_t>(static_cast<size_t>(known_->width) * static_cast<size_t>(known_->height) * 4), {}};
        else shade_ = {heights_.width, heights_.height, heights_.x, heights_.y, std::vector<uint8_t>(size * 4), {}};
        return;
    }
    const std::vector<int16_t>& from = part == 11 ? heights_.rises : heights_.under;
    std::vector<int16_t>& to = part == 11 ? turned_ : turned_under_;
    to.resize(from.size());
    if (!from.empty()) each_square(width, 0, height, [&](size_t row, size_t column) { to[column * height + row] = from[row * width + column]; });
}

bool RoomShadeBuilder::cast(int ray) {
    const bool is_main = ray < kRays;
    const int number = is_main ? ray : ray - kRays, count = is_main ? kRays : kRaysAround;
    // From everywhere: as much from every part of the sky as a level floor has of it. What stands far away does not count here. With these two angles
    // no two rays end at the same distance from a straight wall, which one would see as a line on the floor.
    constexpr float kLowest = 0.62f, kTurn = 2.627f, kFirst = 0.515f;
    const float part = (static_cast<float>(number) + 0.5f) / static_cast<float>(count), turn = is_main ? static_cast<float>(number) * kGolden : static_cast<float>(number) * kTurn + kFirst;
    const float far = is_main ? fall_.soft * std::sqrt(part) : std::sqrt(part * kLowest / (1 - part * kLowest));
    const float across = (is_main ? fall_.across : 0) + std::cos(turn) * far, down = (is_main ? fall_.down : 0) + std::sin(turn) * far;
    return heights_.under.empty() ? sweep<false>(across, down, phase_of(ray), is_main) : sweep<true>(across, down, phase_of(ray), is_main);
}

// `across` and `down` say how far the shadow of a pixel of height falls. Every row takes over from the one before it up to which height it is dark
// there, or how high something stands, and less by what the ray falls on this way. The same goes for the lower end of what is dark, below which light passes.
template <bool kHangs>
bool RoomShadeBuilder::sweep(float across, float down, float phase, bool main) {
    const bool is_turned = std::fabs(across) > std::fabs(down);
    if (is_turned) std::swap(across, down);
    const int width = is_turned ? heights_.height : heights_.width, height = is_turned ? heights_.width : heights_.height;
    const int16_t* const heights = is_turned ? turned_.data() : heights_.rises.data();
    const int16_t* const under = is_turned ? turned_under_.data() : heights_.under.data();
    Found& found = found_[is_turned];
    if (std::fabs(down) < 0.002f) return false;  // straight from above
    const float slant = across / std::fabs(down);  // for every row
    // It leaves the last bits of a height as they are, so they say all the way what that is of.
    constexpr int kLeast = HeightMap::kBits + 1;
    const int fall = std::max(static_cast<int>(std::min(static_cast<float>(HeightMap::kSteps) / std::fabs(down), 16000.0f)) & ~HeightMap::kBits, kLeast);
    const WayDown way(static_cast<float>(fall));
    // One line of numbers that moves along with the ray, so nothing in it has to be moved. It stays from one step to the next.
    const int margin = static_cast<int>(std::ceil(std::fabs(slant) * static_cast<float>(height))) + 2;
    if (row_ == 0) {
        constexpr int16_t kNothing = -HeightMap::kOpen / 2;  // comes from beside the room
        carried_.assign(static_cast<size_t>(width + 2 * margin), kNothing);
        if (kHangs) passed_.assign(carried_.size(), HeightMap::kOpen);
    }
    const int begins = std::max(row_, 1), ends = std::min(begins + std::max(pixels_ / width, 1), height);
    row_ = ends < height ? ends : 0;
    const auto shift_of = [&](int row) { return static_cast<int>(std::floor(static_cast<float>(row) * slant + phase)); };
    for (int row = begins; row < ends; row++) {
        const int at = down > 0 ? row : height - 1 - row, before = down > 0 ? at - 1 : at + 1;
        const int16_t* const high = heights + static_cast<size_t>(before) * static_cast<size_t>(width);
        int16_t* const carried = carried_.data() + margin - shift_of(row - 1);
        if (kHangs) {
            const int16_t* const low = under + static_cast<size_t>(before) * static_cast<size_t>(width);
            int16_t* const passed = passed_.data() + margin - shift_of(row - 1);
            for (int i = 0; i < width; i++) passed[i] = way.under(passed[i], carried[i], low[i]);
        }
        for (int i = 0; i < width; i++) carried[i] = narrow(std::max(carried[i], high[i]) - way.fall);
        const int16_t* const here = carried_.data() + margin - shift_of(row);
        const int16_t* const from = kHangs ? passed_.data() + margin - shift_of(row) : here;
        const size_t first = static_cast<size_t>(at) * static_cast<size_t>(width);
        const int16_t* const own = heights + first;
        if (!main) {
            uint16_t* const around = found.around.data() + first;
            for (int i = 0; i < width; i++) {
                const uint16_t much = way.dark<kHangs>(from[i], here[i], top_of(own[i]));
                around[i] = static_cast<uint16_t>(around[i] + much - (here[i] & HeightMap::kIsCrown ? much >> 1 : 0));  // a crown lets much light through
            }
            continue;
        }
        uint16_t *const dark = found.dark.data() + first, *const above = found.above.data() + first;
        for (int i = 0; i < width; i++) dark[i] = static_cast<uint16_t>(dark[i] + way.dark<kHangs>(from[i], here[i], 0));
        for (int i = 0; i < width; i++) above[i] = static_cast<uint16_t>(above[i] + way.dark<kHangs>(from[i], here[i], top_of(own[i])));
        int16_t *const lowest = found.first.data() + first, *const highest = found.last.data() + first;
        for (int i = 0; i < width; i++) {
            lowest[i] = std::min(lowest[i], here[i]);
            highest[i] = std::max(highest[i], here[i]);
        }
    }
    return row_ > 0;
}

void RoomShadeBuilder::finish(int from, int till) {
    const size_t width = static_cast<size_t>(heights_.width), height = static_cast<size_t>(heights_.height), begin = static_cast<size_t>(from), end = static_cast<size_t>(till);
    Found& found = found_[0];
    const Found& turned = found_[1];
    each_square(width, begin, end, [&](size_t row, size_t column) {
        const size_t at = row * width + column, other = column * height + row;
        found.dark[at] = static_cast<uint16_t>(found.dark[at] + turned.dark[other]);
        if (!known_) found.around[at] = static_cast<uint16_t>(found.around[at] + turned.around[other]);
        found.above[at] = static_cast<uint16_t>(found.above[at] + turned.above[other]);
        found.first[at] = std::min(found.first[at], turned.first[other]);
        found.last[at] = std::max(found.last[at], turned.last[other]);
    });
    // All of it with numbers of 16 bits again. What means 1 there is 255 here, and the greatest height is 128 in the lower half of red.
    constexpr int kAll = kRays * kWhole, kAllAround = kRaysAround * kWhole, kMost = static_cast<int>(RoomShade::kRange) * HeightMap::kSteps;
    const size_t cut = known_ ? static_cast<size_t>(beside_) : 0, wide = width - 2 * cut;  // Otherwise the rest is cut off later.
    for (size_t row = begin; row < end; row++) {
        const size_t left = row * width + cut, line = (row - cut) * wide * 4;
        const uint16_t *const dark = found.dark.data() + left, *const above = found.above.data() + left;
        const int16_t *const first = found.first.data() + left, *const last = found.last.data() + left;
        uint8_t* const to = shade_.points.data() + line;
        for (size_t i = 0; i < wide; i++) {
            const uint16_t begins = static_cast<uint16_t>(std::clamp<int16_t>(first[i], 0, kMost)), ends = static_cast<uint16_t>(std::clamp<int16_t>(last[i], 0, kMost));
            const uint16_t lit = static_cast<uint16_t>(255 - scaled<255, 2 * kAll>(dark[i])), unlit = static_cast<uint16_t>(127 - times<255, 2 * kMost>(begins));
            to[i * 4] = static_cast<uint8_t>(first[i] > 0 && static_cast<int16_t>(dark[i]) > kAll - kAll / 200 ? unlit : lit);
            to[i * 4 + 1] = static_cast<uint8_t>(scaled<255, kMost>(ends));
            to[i * 4 + 3] = static_cast<uint8_t>(255 - scaled<255, kAll>(above[i]));
        }
        if (known_) {
            for (size_t i = 0; i < wide; i++) to[i * 4 + 2] = known_->points[line + i * 4 + 2];
        } else {
            const uint16_t* const around = found.around.data() + left;
            for (size_t i = 0; i < wide; i++) to[i * 4 + 2] = static_cast<uint8_t>(255 - scaled<255, kAllAround>(around[i]));
        }
    }
}

// All that is left once the rays are done. False if that is nothing.
bool RoomShadeBuilder::finish_known(int piece) {
    constexpr int kRows = 16;
    const int pieces = (shade_.height + kRows - 1) / kRows, first = piece % pieces * kRows, last = std::min(first + kRows, shade_.height);
    if (piece < pieces) finish(beside_ + first, beside_ + last);
    else if (piece < 2 * pieces) find_dark(first, last);
    else if (piece == 2 * pieces) find_parts();
    else return false;
    return true;
}

// A barrel is too low to keep much of the light from everywhere, and beside a pot that can be carried it would float.
bool RoomShadeBuilder::lay_feet() {
    constexpr int kAtOnce = 16384;     // pixels
    constexpr float kStrong = 1.11f;   // The shaders take a little less of all light for this than for the canvas of those who move (kStillOnFloor).
    if (fall_.across != 0 || fall_.down != 0) return false;
    for (int laid = 0; laid_ < heights_.feet.size() && laid < kAtOnce; laid_++) {
        const HeightMap::Foot& foot = heights_.feet[laid_];
        const float half_wide = std::max(foot.wide - AroundFoot::kEdge, 1.0f), half_deep = std::max(foot.deep - AroundFoot::kEdge, 1.0f), least = std::min(half_wide, half_deep);
        const float wide = half_wide + AroundFoot::kFar, deep = half_deep + AroundFoot::kFar, core = least / (least + AroundFoot::kFar) * AroundFoot::kCore;
        const float soft = AroundFoot::kFar + least * (1 - AroundFoot::kCore);  // the edge of a box, whose corners are round
        const int left = std::max(static_cast<int>(foot.x - wide), 0), right = std::min(static_cast<int>(foot.x + wide) + 1, heights_.width);
        const int top = std::max(static_cast<int>(foot.y - deep), 0), bottom = std::min(static_cast<int>(foot.y + deep) + 1, heights_.height);
        for (int row = top; row < bottom; row++) {
            for (int column = left; column < right; column++) {
                const size_t at = static_cast<size_t>(row) * static_cast<size_t>(heights_.width) + static_cast<size_t>(column);
                const int rise = heights_.rises[at];
                if (rise > 2 * HeightMap::kSteps && !(rise & HeightMap::kHasFloor)) continue;  // the top of a wall beside it
                const float across = std::fabs(static_cast<float>(column) + 0.5f - foot.x), down = std::fabs(static_cast<float>(row) + 0.5f - foot.y);
                const float round = (std::hypot(across / wide, down / deep) - core) / (1 - core), box = std::hypot(std::max(across - wide + soft, 0.0f), std::max(down - deep + soft, 0.0f)) / soft;
                const float far = std::clamp(foot.is_round ? round : box, 0.0f, 1.0f);
                const float light = 1 - kStrong * AroundFoot::kDark * (1 - far * far * (3 - 2 * far));
                uint8_t& around = shade_.points[at * 4 + 2];
                around = std::min(around, static_cast<uint8_t>(std::lround(255 * light)));
            }
        }
        laid += std::max(right - left, 0) * std::max(bottom - top, 0);
    }
    return laid_ < heights_.feet.size();
}

void RoomShadeBuilder::cut_off() {
    if (!beside_) return;
    const RoomShade all = std::move(shade_);
    const auto beside = static_cast<float>(beside_);
    shade_ = {all.width - 2 * beside_, all.height - 2 * beside_, all.x + beside, all.y + beside, {}, {}};
    const size_t line = static_cast<size_t>(shade_.width) * 4, whole = static_cast<size_t>(all.width) * 4, first = static_cast<size_t>(beside_) * (whole + 4);
    shade_.points.reserve(line * static_cast<size_t>(shade_.height));
    for (size_t row = 0; row < static_cast<size_t>(shade_.height); row++) {
        const auto begin = all.points.begin() + static_cast<std::ptrdiff_t>(first + row * whole);
        shade_.points.insert(shade_.points.end(), begin, begin + static_cast<std::ptrdiff_t>(line));
    }
}

void RoomShadeBuilder::find_dark(int first, int last) {
    constexpr int kLight = 253;
    const int width = shade_.width, height = shade_.height, across = squares_in(width);
    squares_.resize(static_cast<size_t>(across) * static_cast<size_t>(squares_in(height)));
    const uint8_t* point = shade_.points.data() + static_cast<size_t>(first) * static_cast<size_t>(width) * 4;
    for (int row = first; row < last; row++) {
        uint8_t* const above = &squares_[static_cast<size_t>(std::max(row - 1, 0) / kSquare) * static_cast<size_t>(across)];
        uint8_t* const below = &squares_[static_cast<size_t>(std::min(row + 1, height - 1) / kSquare) * static_cast<size_t>(across)];
        for (int column = 0; column < width; column++, point += 4) {
            if (point[2] >= kLight && point[3] >= kLight) continue;
            const int left = std::max(column - 1, 0) / kSquare, right = std::min(column + 1, width - 1) / kSquare;
            above[left] = above[right] = below[left] = below[right] = 1;
        }
    }
}

// The squares in which something is dark, or right beside them, put together to a few rectangles.
void RoomShadeBuilder::find_parts() {
    const int width = shade_.width, height = shade_.height, across = squares_in(width), down = squares_in(height);
    for (int row = 0; row < down; row++) {
        const uint8_t* const here = &squares_[static_cast<size_t>(row) * static_cast<size_t>(across)];
        for (int first = 0; first < across; first++) {
            if (!here[first]) continue;
            int last = first;
            while (last < across && here[last]) last++;
            const RoomShade::Part part{first * kSquare, row * kSquare, std::min(last * kSquare, width), std::min((row + 1) * kSquare, height)};
            const auto over = std::find_if(shade_.parts.begin(), shade_.parts.end(), [&](const RoomShade::Part& one) { return one.left == part.left && one.right == part.right && one.bottom == part.top; });
            if (over == shade_.parts.end()) shade_.parts.push_back(part);
            else over->bottom = part.bottom;
            first = last;
        }
    }
}

// --- Questions -------------------------------------------------------------------------------------------------------

float RoomShade::light_at(double at_x, double at_y, float high) const { return points.empty() ? 1 : arrives(points.data(), at_x, at_y, high); }
float RoomShade::comes_in(double at_x, double at_y, float high) const { return has_panes() ? arrives(points.data() + pixels() * 4, at_x, at_y, high) : 1; }

float RoomShade::arrives(const uint8_t* from, double at_x, double at_y, float high) const {
    const int column = std::clamp(static_cast<int>(std::floor(at_x - static_cast<double>(x))), 0, width - 1), row = std::clamp(static_cast<int>(std::floor(at_y - static_cast<double>(y))), 0, height - 1);
    const uint8_t* const here = from + (static_cast<size_t>(row) * static_cast<size_t>(width) + static_cast<size_t>(column)) * 4;
    const float level = static_cast<float>(here[0]) / 127.5f - 1, lit = std::max(level, 0.0f), begins = std::max(-level, 0.0f) * kRange, ends = static_cast<float>(here[1]) / 255 * kRange;
    return lit + (1 - lit) * std::clamp((high - begins) / std::max(ends - begins, 1.0f), 0.0f, 1.0f);
}

}  // namespace beyond
