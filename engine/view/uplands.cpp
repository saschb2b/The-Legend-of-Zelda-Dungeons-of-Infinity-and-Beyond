#include "view/uplands.h"

#include <algorithm>
#include <cmath>
#if defined(__3DS__)
#include <memory>
#endif
#include <utility>

#include "view/chance.h"
#include "view/wall_faces.h"

namespace beyond {

namespace {

constexpr double kCell = 2 * kTile;
constexpr double kHigher = 24;  // so much further south what lies on the cliffs comes into the picture
constexpr double kCrown = 36;   // of a tree, to its sides
// So far behind the edge of a room the first trees stand, whose crowns never reach into the game's picture.
constexpr double kNorth = 14, kBeside = kCrown + 2, kSouth = 134;

float number(double value) { return static_cast<float>(value); }

double far_from(const Level::Room& room, double x, double y) {
    return std::hypot(std::max({room.x - x, x - room.right(), 0.0}), std::max({room.y - y, y - room.bottom(), 0.0}));
}

}  // namespace

Uplands::Uplands(std::vector<Level::Room> rooms, const Level::Room& own, const std::vector<Rectangle>& falls, const TiltedCamera::Sides& seen)
    : rooms_(std::move(rooms)), own_(static_cast<size_t>(std::find(rooms_.begin(), rooms_.end(), own) - rooms_.begin())) {
    for (const Rectangle& fall : falls) {
        const double middle = static_cast<double>(fall.left + fall.right) / 2;
        if (!is_land(middle, static_cast<double>(fall.bottom))) falls_.push_back(fall);
    }
    const double across = (own.x + own.right()) / 2, down = (own.y + own.bottom()) / 2;
    const auto cells = [&](double x, double y, double far) { return is_land(x, y) ? std::ceil(far / kCell) * kCell : 0; };
    const TiltedCamera::Sides far = TiltedCamera::reach_of(seen);
    reach_ = {cells(own.x - 1, down, far.left), cells(across, own.y - 1, far.top), cells(own.right() + 1, down, far.right), cells(across, own.bottom() + 1, far.bottom + kHigher)};
}

size_t Uplands::nearest(double x, double y) const {
    const auto found = std::min_element(rooms_.begin(), rooms_.end(), [&](const Level::Room& a, const Level::Room& b) { return far_from(a, x, y) < far_from(b, x, y); });
    return static_cast<size_t>(found - rooms_.begin());
}

// Whether no room of the village is there.
bool Uplands::is_land(double x, double y) const {
    return std::none_of(rooms_.begin(), rooms_.end(), [&](const Level::Room& room) { return x >= room.x && x < room.right() && y >= room.y && y < room.bottom(); });
}

// --- The ground ------------------------------------------------------------------------------------------------------

// Its picture follows from the place in the engine's room, like that of all tops (relief_shaders.h). So there is no seam between them.
void Uplands::lay(Relief& relief, double left, double top, double right, double bottom) const {
    const double x[] = {right, left, left, right}, y[] = {top, top, bottom, bottom};
    for (int i = 0; i < 4; i++) {
        const uint32_t open = static_cast<uint32_t>(std::lround(255 * light_at(x[i], y[i])));
        const Corner corner{number(x[i]), number(y[i]), number(high_), 0xff008080u | open << 16, WallFaces::kRoof + number(x[i] - left), number(y[i] - top)};
#if defined(__3DS__)
        relief.push_corner(corner);
#else
        relief.corners.push_back(corner);
#endif
    }
}

// The next rooms have tops of their own. Those of this one's rim would cover the stones at the edge of theirs.
void Uplands::leave_out_next(Relief& relief) const {
#if defined(__3DS__)
    const uint32_t total = static_cast<uint32_t>(relief.corner_count() / 4);
#else
    const uint32_t total = static_cast<uint32_t>(relief.corners.size() / 4);
#endif
    bool in_order = true;
    uint32_t prev_end = 0;
    for (const Relief::Part& part : relief.parts) {
        if (part.first < prev_end || part.first + part.count > total) {
            in_order = false;
            break;
        }
        prev_end = part.first + part.count;
    }
    if (in_order) {
        uint32_t write = 0;
        for (Relief::Part& part : relief.parts) {
            const uint32_t first = write;
            for (uint32_t quad = part.first; quad < part.first + part.count; quad++) {
#if defined(__3DS__)
                const Corner* const corner = relief.quad_at(quad * size_t{4});
#else
                const Corner* const corner = &relief.corners[quad * size_t{4}];
#endif
                const double x = static_cast<double>(corner[0].x + corner[2].x) / 2, y = static_cast<double>(corner[0].y + corner[2].y) / 2;
                if (part.pass != Relief::kRoof || is_land(x, y) || nearest(x, y) == own_) {
#if defined(__3DS__)
                    if (write != quad) std::copy_n(corner, 4, relief.quad_at(write * size_t{4}));
#else
                    if (write != quad) std::copy_n(corner, 4, &relief.corners[write * size_t{4}]);
#endif
                    write++;
                }
            }
            part.first = first;
            part.count = write - first;
        }
#if defined(__3DS__)
        relief.resize_corners(write * size_t{4});
#else
        relief.corners.resize(write * size_t{4});
#endif
        return;
    }
#if defined(__3DS__)
    if (relief.chunked) {
        Relief::CornerChunks kept;
        for (Relief::Part& part : relief.parts) {
            const uint32_t first = static_cast<uint32_t>(kept.size() / 4);
            for (uint32_t quad = part.first; quad < part.first + part.count; quad++) {
                const Corner* const corner = relief.quad_at(quad * size_t{4});
                const double x = static_cast<double>(corner[0].x + corner[2].x) / 2, y = static_cast<double>(corner[0].y + corner[2].y) / 2;
                if (part.pass != Relief::kRoof || is_land(x, y) || nearest(x, y) == own_) kept.append(corner, 4);
            }
            part.first = first;
            part.count = static_cast<uint32_t>(kept.size() / 4) - first;
        }
        relief.corner_chunks = std::move(kept);
        return;
    }
#endif
    std::vector<Corner> kept;
    kept.reserve(relief.corners.size());
    for (Relief::Part& part : relief.parts) {
        const uint32_t first = static_cast<uint32_t>(kept.size() / 4);
        for (uint32_t quad = part.first; quad < part.first + part.count; quad++) {
            const Corner* const corner = &relief.corners[quad * size_t{4}];
            const double x = static_cast<double>(corner[0].x + corner[2].x) / 2, y = static_cast<double>(corner[0].y + corner[2].y) / 2;
            if (part.pass != Relief::kRoof || is_land(x, y) || nearest(x, y) == own_) kept.insert(kept.end(), corner, corner + 4);
        }
        part.first = first;
        part.count = static_cast<uint32_t>(kept.size() / 4) - first;
    }
    relief.corners = std::move(kept);
}

void Uplands::add_land(Relief& relief) {
    if (!relief.walls) return;
    leave_out_next(relief);
    const Walls& walls = *relief.walls;
    const Level::Room& own = rooms_[own_];
    high_ = walls.base() + walls.high();
    find_trees();
#if defined(__3DS__)
    Relief added;
    const bool direct = relief.chunked;
    Relief& target = direct ? relief : added;
    const uint32_t base = direct ? 0 : static_cast<uint32_t>(relief.corners.size() / 4);
    uint32_t first = base + static_cast<uint32_t>(target.corner_count() / 4);
    const auto end_part = [&](Relief::Side side, double from, double to) {
        const uint32_t end = base + static_cast<uint32_t>(target.corner_count() / 4);
        if (end > first) relief.parts.push_back({Relief::kWays, Relief::kSteep, first, end - first, number(from), number(to), side});
        first = end;
    };
#else
    Relief& target = relief;
    const uint32_t base = 0;
    uint32_t first = base + static_cast<uint32_t>(target.corners.size() / 4);
    const auto end_part = [&](Relief::Side side, double from, double to) {
        const uint32_t end = base + static_cast<uint32_t>(target.corners.size() / 4);
        if (end > first) relief.parts.push_back({Relief::kWays, Relief::kSteep, first, end - first, number(from), number(to), side});
        first = end;
    };
#endif
    const double left = own.x - reach_.left, top = own.y - reach_.top, right = own.right() + reach_.right, bottom = own.bottom() + reach_.bottom;
    for (double y = top; y < bottom; y += kCell) {
        for (double x = left; x < right; x += kCell) {
            if (is_land(x, y) && nearest(x + kCell / 2, y + kCell / 2) == own_) lay(target, x, y, x + kCell, y + kCell);
        }
    }
    end_part(Relief::kAround, top, bottom);
    // The day ends at the edge of a room beside a cave (Walls::Tile::dusk), but only for whoever cannot see further. A corner of a tile has the light of the
    // tile behind it (WallFaces::left_of_day), so one beside those is darker there, too.
    const auto ends = [&](int column, int row) {
        constexpr int kDark = 3;
        if (!walls.tile(column, row).inner || walls.tile(column, row).kind != Walls::kHigh) return false;
        for (int x = column; x <= column + 1; x++) {
            for (int y = row; y <= row + 1; y++) {
                if (walls.tile(std::min(x, walls.width() - 1), std::min(y, walls.height() - 1)).dusk && walls.point(x, y).out < kDark) return true;
            }
        }
        return false;
    };
    for (int row = 0; row < walls.height(); row++) {
        for (int column = 0; column < walls.width(); column++) {
            const int from = column;
            while (column < walls.width() && ends(column, row)) column++;
            if (column > from) lay(target, walls.x() + from * kTile, walls.y() + row * kTile, walls.x() + column * kTile, walls.y() + (row + 1) * kTile);
        }
    }
    end_part(Relief::kOverEdge, own.y, own.bottom());
#if defined(__3DS__)
    if (!direct && !added.corners.empty()) {
        const size_t total = relief.corners.size() + added.corners.size();
        if (total > relief.corners.capacity() && relief.corners.capacity() * sizeof(Corner) >= 256 * 1024) {
            constexpr size_t kChunk = 4096;
            const size_t count = relief.corners.size();
            std::vector<std::unique_ptr<Corner[]>> chunks;
            chunks.reserve((count + kChunk - 1) / kChunk);
            for (size_t pos = 0; pos < count; pos += kChunk) {
                const size_t take = std::min(kChunk, count - pos);
                auto block = std::make_unique<Corner[]>(take);
                std::copy_n(relief.corners.data() + pos, take, block.get());
                chunks.push_back(std::move(block));
            }
            std::vector<Corner>().swap(relief.corners);
            relief.corners.reserve(total);
            for (size_t i = 0; i < chunks.size(); ++i) {
                const size_t take = std::min(kChunk, count - i * kChunk);
                relief.corners.insert(relief.corners.end(), chunks[i].get(), chunks[i].get() + take);
                chunks[i].reset();
            }
        } else {
            relief.corners.reserve(total);
        }
        relief.corners.insert(relief.corners.end(), added.corners.begin(), added.corners.end());
    }
#endif
}

// It is darker below the trees.
double Uplands::light_at(double x, double y) const {
    constexpr double kDark = 0.55, kWide = 21, kDeep = 15, kUp = 3;
    double light = 1;
    for (const Old& tree : trees_) {
        const double across = (tree.x - x) / (kWide * tree.size), down = (tree.y - kUp - y) / (kDeep * tree.size), far = across * across + down * down;
        if (far < 9) light *= 1 - kDark * std::exp(-far);
    }
    return light;
}

// --- The trees -------------------------------------------------------------------------------------------------------

bool Uplands::has_room_for_tree(double x, double y) const {
    constexpr double kBank = 26;  // of a stream
    if (std::any_of(falls_.begin(), falls_.end(), [&](const Rectangle& fall) { return x > fall.left - kBank && x < fall.right + kBank && y < fall.bottom; })) return false;
    return std::none_of(rooms_.begin(), rooms_.end(), [&](const Level::Room& room) {
        return x > room.x - kBeside && x < room.right() + kBeside && y > room.y - kNorth && y < room.bottom() + kSouth;
    });
}

// Every cell of a net over the land has one, or none in a glade.
void Uplands::find_trees() {
    constexpr double kWide = 42, kDeep = 30, kEdge = 0.15;
    const Level::Room& own = rooms_[own_];
    const auto from = [](double least, double cell) { return static_cast<int>(std::floor(least / cell)); };
    const auto at = [&](int column, int row, int which, double cell, int number) { return (number + kEdge + (1 - 2 * kEdge) * chance(column, row, which)) * cell; };
    const double left = own.x - reach_.left - kCrown, right = own.right() + reach_.right + kCrown;
    const double top = own.y - reach_.top - kCrown, bottom = own.bottom() + reach_.bottom + kSouth;
    for (int row = from(top, kDeep); row * kDeep < bottom; row++) {
        for (int column = from(left, kWide); column * kWide < right; column++) {
            const double x = at(column, row, 271, kWide, column), y = at(column, row, 272, kDeep, row);
            const double glade = std::sin(x * 0.021 + 1.9 * std::sin(y * 0.013)) * std::sin(y * 0.027 + 1.3 * std::sin(x * 0.011));
            const size_t room = nearest(x, y);
            // Far away it is dark, and every other one is enough.
            const double dark = std::clamp((far_from(rooms_[room], x, y) - 100) / 70, 0.0, 1.0);
            if (!has_room_for_tree(x, y) || chance(column, row, 273) > 0.96 - 0.7 * std::max(glade, 0.0) - 0.5 * dark) continue;
            constexpr double kSizes[] = {0.84, 1, 1.16};
            trees_.push_back({x, y, kSizes[static_cast<int>(3 * chance(column, row, 274))], room == own_});
        }
    }
}

bool Uplands::step(PropBuilder& builder) {
    while (next_ < trees_.size() && !trees_[next_].is_own) next_++;
    if (next_ == trees_.size()) return false;
    const Old& tree = trees_[next_];
    if (builder.add_beyond(large_tree(), tree.size, tree.x, tree.y, high_)) next_++;
    return true;
}

}  // namespace beyond
