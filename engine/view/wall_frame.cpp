#include "view/wall_frame.h"

#include <algorithm>
#include <cmath>

namespace beyond {

namespace {
constexpr double kEdge = 0.5;   // pixels from the edge of a drawing to the middle of its first ones
constexpr double kSame = 0.01;  // less than what one could see
double length_of(const WallFrame::Place& way) { return std::sqrt(way.x * way.x + way.y * way.y + way.z * way.z); }
}  // namespace

WallFrame::Shown WallFrame::shown(double along, double down) const {
    switch (side_) {
        case kNorth: return {left_ + along, top_ + down};
        case kSouth: return {left_ + wide_ - along, top_ + tall_ - down};
        case kWest: return {left_ + down, top_ + wide_ - along};
        case kEast: return {left_ + tall_ - down, top_ + along};
    }
    return {left_, top_};
}

double WallFrame::along_of(double x, double y) const {
    switch (side_) {
        case kNorth: return x - left_;
        case kSouth: return left_ + wide_ - x;
        case kWest: return top_ + wide_ - y;
        case kEast: return y - top_;
    }
    return 0;
}

const Walls::Tile& WallFrame::tile_at(const Walls& walls, const Shown& shows) {
    return walls.tile(static_cast<int>(std::floor((shows.u - walls.x()) / kTile)), static_cast<int>(std::floor((shows.v - walls.y()) / kTile)));
}

// In a corner the flat picture shows two walls, and what is there may be a part of the other one. So this looks for a place beside it that
// has the floor straight before it. In front of a tall wall that may be further away: it has pictures above each other. South of a floor
// the upper ones are not in the model.
bool WallFrame::hang(const Walls& walls, double along, double deep) {
    constexpr int kPlaces = 15;
    around_ = walls.is_around();
    const double most = (is_low() ? 0 : walls.depth() - Walls::kDeep) * kTile + 2 * kEdge;
    for (int i = 0; i < kPlaces; i++) {
        const double there = along + (i % 2 ? 1 : -1) * ((i + 1) / 2) * kTile;
        const Shown shows = shown(there, deep - kEdge);
        Walls::Place foot;
        if (!walls.find_foot(shows.u, shows.v, foot) || std::fabs(along_of(foot.x, foot.y) - there) > kSame) continue;
        const double away = std::hypot(foot.x - shows.u, foot.y - shows.v), line = deep - 2 * kEdge + away;  // the last row before the floor
        if (away >= most || tile_at(walls, shown(there, line)).kind != kind()) continue;
        lay(walls, foot, there, line, deep);
        first_ = find_end(walls, there, line, -1);
        last_ = find_end(walls, there, line, 1);
        return true;
    }
    return false;
}

bool WallFrame::stand(const Walls& walls, double row) {
    around_ = walls.is_around();
    if (!is_low() || (!walls.below() && walls.depth() <= Walls::kDeep)) return false;
    const Walls& lower = walls.below() ? *walls.below() : walls;
    // The floor ends three rows further north. The last row of a low wall is level. In the middle there may be a door.
    constexpr int kPlaces = 7;
    for (int i = 0; i < kPlaces; i++) {
        const double x = left_ + wide_ / 2 + (i % 2 ? 1 : -1) * ((i + 1) / 2) * kTile;
        Walls::Place foot, top;
        if (!lower.find_foot(x, top_ - Walls::kDeep * kTile + kEdge, foot) || std::fabs(foot.x - x) > kSame) continue;
        if (!lower.find_place(x, foot.y + (Walls::kLowRows - 0.5) * kTile, top)) continue;
        along_ = {-1, 0, 0};
        down_ = {0, 0, -1};
        corner_ = {left_ + wide_, top.y, top.z + row};
        deep_ = tall_;
        find_out();
        stands_ = true;
        over_door_ = i > 0;
        return true;
    }
    return false;
}

// Goes along the foot of the wall until it turns.
WallFrame::End WallFrame::find_end(const Walls& walls, double along, double line, int towards) const {
    const bool turned = side_ == kWest || side_ == kEast;
    const double beside = (turned ? walls.lean() : walls.lean_aside()) * kTile, low = Walls::kLowRise / walls.high();
    constexpr double kLowLean = Walls::kDeep * kTile;
    const double most = towards < 0 ? beside + kTile : wide_ + beside + kTile;  // that far a corner still matters
    End end{towards * kFar, 0, kAll, towards * kFar};
    for (double at = along + towards * kTile; at * towards < most; at += towards * kTile) {
        const Shown shows = shown(at, line);
        const int column = static_cast<int>(std::floor((shows.u - walls.x()) / kTile)), row = static_cast<int>(std::floor((shows.v - walls.y()) / kTile));
        if (!walls.has(column, row)) break;
        const Walls::Tile& tile = walls.tile(column, row);
        if (!tile.firm || tile.kind != kind()) {
            // It turns away from the room, and there the other one leans away, too. Or it stops: a wall at a side begins behind a low one,
            // and what is beside an empty place is cut back.
            const double one = along_of(walls.x() + column * kTile, walls.y() + row * kTile), other = one + (side_ == kNorth || side_ == kEast ? kTile : -kTile);
            const double corner = (towards > 0 ? std::fmin(one, other) : std::fmax(one, other)) - (walls.lies(column, row) ? 0 : towards * Walls::kCut);
            const double leans = tile.firm ? 0 : -towards * (is_low() ? kLowLean / low : beside);
            if (end.till < kAll) end.stops = corner;
            else end = {corner, leans, kAll, corner};
            break;
        }
        Walls::Place foot;
        if (end.till < kAll || tile.door || !walls.find_foot(shows.u, shows.v, foot)) continue;
        const double corner = along_of(foot.x, foot.y);
        if (std::fabs(corner - at) < kSame) continue;
        // In its southern corner a wall at a side goes on over the low one.
        end = {corner, towards * beside, kAll, corner};
        if (!turned || around_ || foot.y > shows.v) break;
        end = {corner, towards * kLowLean / low, low, towards * kFar};
    }
    return end;
}

bool WallFrame::is_wall(double along, double down) const { return along > first(down) && along < last(down); }

void WallFrame::cut(std::vector<Corner>& corners) const {
    if (stands_) return;
    size_t kept = 0;
    for (size_t at = 0; at + 4 <= corners.size(); at += 4) {
        Corner* const face = &corners[at];
        int before = 0, after = 0;
        for (int i = 0; i < 4; i++) {
            Corner& corner = face[i];
            // The other wall leans, too.
            const double high = up((static_cast<double>(corner.z) - corner_.z) / down_.z);
            const double along = (static_cast<double>(corner.x) - corner_.x) * along_.x + (static_cast<double>(corner.y) - corner_.y) * along_.y;
            const double least = first_.at(high), most = std::max(last_.at(high), least), moved = std::clamp(along, least, most) - along;
            before += moved > 0;
            after += moved < 0;
            corner.x += static_cast<float>(along_.x * moved);
            corner.y += static_cast<float>(along_.y * moved);
        }
        if (before == 4 || after == 4) continue;
        if (kept < at) std::copy(face, face + 4, &corners[kept]);
        kept += 4;
    }
    corners.resize(kept);
}

Walls::Place WallFrame::place_of(const Walls& walls, const Walls::Place& foot, double rows, int height) const {
    const double far = rows / kTile;
    return walls.on_wall(foot, side_ == kWest ? -far : side_ == kEast ? far : 0, side_ == kNorth ? -far : side_ == kSouth ? far : 0, height);
}

void WallFrame::lay(const Walls& walls, const Walls::Place& foot, double along, double line, double deep) {
    const int height = tile_at(walls, shown(along, line)).height;
    const Walls::Place upper = place_of(walls, foot, line, height), lower = place_of(walls, foot, line - deep + 2 * kEdge, height);
    const double rows = deep - 2 * kEdge;
    deep_ = deep;
    down_ = {(lower.x - upper.x) / rows, (lower.y - upper.y) / rows, (lower.z - upper.z) / rows};
    along_ = {side_ == kNorth ? 1.0 : side_ == kSouth ? -1.0 : 0.0, side_ == kEast ? 1.0 : side_ == kWest ? -1.0 : 0.0, 0};
    find_out();
    corner_ = {upper.x - along_.x * along - down_.x * kEdge, upper.y - along_.y * along - down_.y * kEdge, upper.z - down_.z * kEdge};
    // The stones around it stand out a little, and what looks straight at them sees it before those.
    constexpr double kBefore = 1.3;
    if (around_) corner_ = {corner_.x + out_.x * kBefore, corner_.y + out_.y * kBefore, corner_.z + out_.z * kBefore};
    low_ = (lower.z - walls.base()) / walls.high();
    high_ = (upper.z - walls.base()) / walls.high();
}

void WallFrame::find_out() {
    down_length_ = length_of(down_);
    out_ = {along_.y * down_.z, -along_.x * down_.z, along_.x * down_.y - along_.y * down_.x};
    const double size = length_of(out_);
    out_ = {out_.x / size, out_.y / size, out_.z / size};
}

void WallFrame::gather() {
    const double part = deep_ / tall_;
    down_ = {down_.x * part, down_.y * part, down_.z * part};
    down_length_ *= part;
    deep_ = tall_;
}

// It is a little flatter than the wall, over whose steps it lies.
void WallFrame::set_back() {
    if (!is_low() || stands_) return;
    constexpr double kFirst = 2.5, kLast = 26.5, kOverSteps = 1.7, kOverRim = 0.7, kRows = Walls::kDeep * kTile;
    const Place foot = at(0, deep_, 0);
    const auto place = [&](double far, double over) { return Place{foot.x, foot.y + far, foot.z + Walls::kLowRise * std::min(far / kRows, 1.0) + over}; };
    const Place first = place(kFirst, kOverSteps), last = place(kLast, kOverRim);
    down_ = {0, (first.y - last.y) / deep_, (first.z - last.z) / deep_};
    corner_ = last;
    find_out();
    const double rise = (high_ - low_) / kRows;
    high_ = low_ + rise * kLast;
    low_ += rise * kFirst;
}

WallFrame WallFrame::moved(double x, double y) const {
    WallFrame other = *this;
    other.left_ += x;
    other.top_ += y;
    other.corner_.x += x;
    other.corner_.y += y;
    return other;
}

bool WallFrame::is_like(const WallFrame& other) const {
    const auto is_near = [](const Place& a, const Place& b) {
        return std::fabs(a.x - b.x) < kSame && std::fabs(a.y - b.y) < kSame && std::fabs(a.z - b.z) < kSame;
    };
    const auto is_same = [](const End& a, const End& b) {
        return std::fabs(a.along - b.along) < kSame && std::fabs(a.leans - b.leans) < kSame && std::fabs(a.till - b.till) < kSame &&
            std::fabs(a.stops - b.stops) < kSame;
    };
    return side_ == other.side_ && around_ == other.around_ && reach_ == other.reach_ && stands_ == other.stands_ && over_chest_ == other.over_chest_ && over_door_ == other.over_door_ && wide_ == other.wide_ && tall_ == other.tall_ && std::fabs(left_ - other.left_) < kSame && std::fabs(top_ - other.top_) < kSame &&
        is_near(corner_, other.corner_) && is_near(down_, other.down_) && is_same(first_, other.first_) && is_same(last_, other.last_);
}

WallFrame::Place WallFrame::at(double along, double down, double out) const {
    return {corner_.x + along_.x * along + down_.x * down + out_.x * out, corner_.y + along_.y * along + down_.y * down + out_.y * out,
            corner_.z + along_.z * along + down_.z * down + out_.z * out};
}

WallFrame::Place WallFrame::way(double along, double down, double out) const {
    const double row = down / down_length_;
    const Place way{along_.x * along + down_.x * row + out_.x * out, along_.y * along + down_.y * row + out_.y * out,
                    along_.z * along + down_.z * row + out_.z * out};
    const double size = length_of(way);
    return size > 0 ? Place{way.x / size, way.y / size, way.z / size} : out_;
}

}  // namespace beyond
