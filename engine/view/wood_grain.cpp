#include "view/wood_grain.h"

#include <algorithm>
#include <cmath>

#include "view/atlas.h"
#include "view/chance.h"
#include "view/modeller.h"
#include "view/paint_box.h"
#include "view/props.h"
#include "view/solids.h"

namespace beyond {

namespace {

// More in the row of a colour: it says where on its wood it is. That is a number of steps along the fibres, with 5 bits before the 11 of the pixel and
// 6 behind the point, and one across them, with 4 and 7. The highest of those is 1 for a cut end and for bark.
constexpr float kTold = 32768, kCanvas = 65536;  // and so much there is between the canvases, and between the parts of what moves
constexpr int kPixels = 2048, kLowAlong = 64, kLowAcross = 128, kMostAlong = 2047, kMostAcross = 1023, kCut = 1024;
constexpr double kAlong = 4, kAcross = 8, kMiddleAlong = 128, kMiddleAcross = 64;  // steps for a pixel. Both of a cut end have kAcross, and it lies around this place
constexpr int kMostBark = 639;  // No cut end reaches so far to the left of its middle. What lies there is bark, with the steps of a side.

float left_of(float pixel) { return pixel - std::floor(pixel / kPixels) * kPixels; }
// The paint box is the only thing on a canvas of the view that has colours of wood. It may lie further down than that.
static_assert(PaintBox::kColours * PaintBox::kField <= kPixels);
float in_paint_box(float left) { return Atlas::kPaints + left_of(left - Atlas::kPaints); }
int steps_of(double pixels, double steps, int least, int most) { return std::clamp(static_cast<int>(std::lround(pixels * steps)), least, most); }

struct Steps {
    int along, across;
};
Steps steps_in(const Corner& corner) {
    const float column = std::fmod(corner.u, kCanvas), row = std::fmod(corner.v, kCanvas) - kTold;
    return {static_cast<int>(column) / kPixels * kLowAlong + static_cast<int>((column - std::floor(column)) * kLowAlong), static_cast<int>(row) / kPixels * kLowAcross + static_cast<int>((row - std::floor(row)) * kLowAcross)};
}

double part_of(const Vector& at, int way) { return way == 0 ? at.x : way == 1 ? at.y : at.z; }
int longest_way(const Vector& of) {
    int most = 0;
    for (const int way : {1, 2}) {
        if (std::fabs(part_of(of, way)) > std::fabs(part_of(of, most))) most = way;
    }
    return most;
}

}  // namespace

void WoodGrain::tell(Corner* corners, const WoodPlace (&places)[4], bool cut, bool bark) {
    WoodPlace least = places[0];
    for (const WoodPlace& place : places) least = {std::min(least.along, place.along), std::min(least.across, place.across)};
    const WoodPlace less = cut ? WoodPlace{-kMiddleAlong, -kMiddleAcross} : WoodPlace{std::floor(least.along / kPeriod) * kPeriod, std::floor(least.across / kPeriod) * kPeriod};
    // The rows of what moves are larger numbers, which have two bits less behind the point.
    const int step = corners[0].v < 2 * kCanvas ? 1 : 4;
    for (int i = 0; i < 4; i++) {
        const int along = cut ? steps_of(places[i].along - less.along, kAcross, kMostBark + 1, kMostAlong) : steps_of(places[i].along - less.along, kAlong, 0, bark ? kMostBark : kMostAlong);
        const int across = steps_of(places[i].across - less.across, kAcross / step, 0, kMostAcross / step) * step + (cut || bark ? kCut : 0);
        Corner& corner = corners[i];
        const float column = std::floor(corner.u), row = std::floor(corner.v), canvas = std::floor(column / kCanvas) * kCanvas, part = std::floor(row / kCanvas) * kCanvas;
        corner.u = canvas + left_of(column - canvas) + static_cast<float>(along / kLowAlong * kPixels) + static_cast<float>(along % kLowAlong) / kLowAlong;
        corner.v = part + kTold + left_of(row - part) + static_cast<float>(across / kLowAcross * kPixels) + static_cast<float>(across % kLowAcross) / kLowAcross;
    }
}

bool WoodGrain::is_bark(const Corner& corner) {
    if (!is_told(corner)) return false;
    const auto [along, across] = steps_in(corner);
    return across >= kCut && along <= kMostBark;
}

bool WoodGrain::is_told(const Corner& corner) { return corner.v >= static_cast<float>(Modeller::kPlain) && std::fmod(corner.v, kCanvas) >= kTold; }

void WoodGrain::move(Corner& corner, double right, double down) {
    const auto moved = [&](float told, float pixel, double by) {
        const float now = std::floor(pixel + static_cast<float>(by)), canvas = std::floor(now / kCanvas) * kCanvas;
        return told + (canvas + left_of(now - canvas) - std::floor(pixel));
    };
    const Corner pixel = without(corner);
    const bool told = is_told(corner);
    corner.u = told ? moved(corner.u, pixel.u, right) : corner.u + static_cast<float>(right);
    corner.v = told ? moved(corner.v, pixel.v, down) : corner.v + static_cast<float>(down);
}

WoodPlace WoodGrain::place_of(const Corner& corner, bool& cut) {
    const auto [along, across] = steps_in(corner);
    cut = across >= kCut && along > kMostBark;
    if (cut) return {along / kAcross - kMiddleAlong, (across - kCut) / kAcross - kMiddleAcross};
    return {along / kAlong, across % kCut / kAcross};
}

Corner WoodGrain::without(Corner corner) {
    if (!is_told(corner)) return corner;
    const float canvas = std::floor(corner.u / kCanvas) * kCanvas, part = std::floor(corner.v / kCanvas) * kCanvas;
    corner.u = canvas + left_of(std::floor(corner.u - canvas)) + 0.5f;
    const float row = left_of(std::floor(corner.v - part));
    corner.v = part + (canvas < Props::kOnCanvas ? row : in_paint_box(row)) + 0.5f;
    return corner;
}

WoodPlace begins_there(const Vector& at, const Vector& way) {
    const int most = longest_way(way), one = most == 0 ? 1 : 0, other = 3 - most - one;
    const auto beside = [&](int which) { return WoodGrain::kPeriod * chance(static_cast<int>(std::lround(part_of(at, one) * 4)), static_cast<int>(std::lround(part_of(at, other) * 4)), which + most); };
    return {(part_of(way, most) < 0 ? -1 : 1) * part_of(at, most) + beside(441), beside(444)};
}

Timber::Timber(const Vector& from, const Vector& till, const Vector (&axes)[3], bool upright, const Vector& there) {
    double sizes[3];
    int west_east = 0;
    for (int way = 0; way < 3; way++) {
        scale_[way] = length(axes[way]);
        from_[way] = part_of(from, way), till_[way] = part_of(till, way);
        sizes[way] = (till_[way] - from_[way]) * scale_[way];
        if (std::fabs(axes[way].z) / scale_[way] > std::fabs(axes[up_].z) / scale_[up_] + 0.01) up_ = way;
    }
    for (int way = 0; way < 3; way++) {
        if (way != up_ && (west_east == up_ || std::fabs(axes[way].x) / scale_[way] > std::fabs(axes[west_east].x) / scale_[west_east])) west_east = way;
    }
    level_ = 3 - up_ - west_east;
    // Something about as high as it is wide, a post or a crate, does not show its ends to the sides either.
    const double least = std::min({sizes[0], sizes[1], sizes[2]}), most = std::max({sizes[0], sizes[1], sizes[2]});
    if (upright || (most < 1.3 * least && least > 4)) {
        const double high = sizes[up_], deep = sizes[level_], wide = sizes[west_east];
        way_ = high > 1.2 * std::max(deep, wide) ? static_cast<Way>(up_) : deep > 1.5 * std::max(high, wide) ? static_cast<Way>(level_) : kBoards;
    } else {
        way_ = sizes[0] * 1.25 > std::max(sizes[1], sizes[2]) ? kRight : sizes[1] > sizes[2] ? kDown : kOut;
    }
    const WoodPlace begins = begins_there(there, axes[way_ == kBoards ? up_ : way_]);
    more_along_ = begins.along;
    more_across_ = begins.across;
    if (way_ == kBoards) return;
    // A thick piece has the middle of its tree in it. A board is cut from beside that, so its ends have only arcs.
    const auto own = [&](int which) { return chance(static_cast<int>(begins.along * 64), static_cast<int>(begins.across * 64), 447 + which); };
    const int one = way_ == 0 ? 1 : 0, other = 3 - way_ - one, broad = sizes[one] > sizes[other] ? one : other, narrow = 3 - way_ - broad;
    const bool is_board = sizes[broad] > 1.8 * sizes[narrow];
    for (const int way : {broad, narrow}) {
        const double aside = !is_board ? 0.25 * (own(way) - 0.5) : way == broad ? 0.6 * (own(way) - 0.5) : (own(3) < 0.5 ? -1 : 1) * (0.4 + 0.5 * own(way));
        pith_[way] = (from_[way] + till_[way]) / 2 + aside * sizes[broad] / scale_[way];
    }
}

bool Timber::lay(const Vector (&at)[4], WoodPlace (&places)[4]) const {
    constexpr double kWidest = 14;  // a wider end is none of a beam: that is the side of something built of boards
    const Vector facing = cross(at[2] - at[0], at[3] - at[1]);
    const int most = longest_way(facing);
    const auto size = [&](int way) { return (till_[way] - from_[way]) * scale_[way]; };
    const auto put = [&](int along, int across, double more_across, const double (&from)[3]) {
        for (int i = 0; i < 4; i++) {
            places[i] = {(part_of(at[i], along) - from[along]) * scale_[along], (part_of(at[i], across) - from[across]) * scale_[across] + more_across};
        }
    };
    constexpr double kNowhere[3] = {};
    if (way_ == kBoards) {
        const int along = most == up_ ? level_ : up_;
        put(along, 3 - most - along, more_across_, kNowhere);
    } else if (most == way_) {
        const int one = way_ == 0 ? 1 : 0, other = 3 - way_ - one;
        if (std::max(size(one), size(other)) <= kWidest) {
            put(one, other, 0, pith_);
            return true;
        }
        const int along = size(one) > size(other) ? one : other;
        put(along, 3 - way_ - along, more_across_, kNowhere);
    } else {
        // Its sides are folded up beside its top, or beside its front, so that the lines go on over an edge. One that leans in below goes the other way.
        const int main = way_ == kOut ? 1 : 2, side = 3 - way_ - main;
        put(way_, side, more_across_, kNowhere);
        const bool beyond = part_of(facing, side) > 0, leans_in = part_of(facing, main) < 0;
        for (int i = 0; i < 4 && most == side; i++) {
            const double edge = beyond ? till_[side] : from_[side], down = (till_[main] - part_of(at[i], main)) * scale_[main];
            if (leans_in) places[i].across += 2 * (edge - part_of(at[i], side)) * scale_[side];
            places[i].across += beyond ? down : -down;
        }
    }
    for (WoodPlace& place : places) place.along += more_along_;
    return false;
}

// What of it the modeller does, for each of its shapes

void Modeller::cut_timber(const Vector& from, const Vector& till, const Paint& paint) {
    is_timber_ = grows(paint);
    if (!is_timber_) return;
    timber_ = Timber(from, till, {space_.right, space_.down, space_.out}, (paint.flags & kGrownUp) != 0, space_.place(from));
    if (paint.fibres == kCutEnd) timber_.turn_out((from + till) * 0.5);
}

// Its lines are as long as they are in the room, whichever of the two ways its fibres run.
void Modeller::grow_grid(const Paint& paint) {
    is_timber_ = false;
    if (!grows(paint)) return;
    if (paint.fibres == Fibres::kCutEnd) {
        const Vector one = grid(columns_, rows_).at - grid(0, 0).at, other = grid(0, rows_).at - grid(columns_, 0).at, facing = cross(one, other), middle = grid(0, 0).at + one * 0.5;
        const bool is_level = std::fabs(facing.z) > std::max(std::fabs(facing.x), std::fabs(facing.y)), is_side = std::fabs(facing.x) > std::fabs(facing.y);
        for (Edge& edge : grid_) {
            const Vector from = edge.at - middle;
            edge.wood = {is_level || !is_side ? from.x : from.y, is_level ? from.y : from.z};
            edge.cut = true;
        }
        return;
    }
    if (paint.fibres == Fibres::kHewn) {
        Vector least = grid_.front().at, most = least;
        for (const Edge& edge : grid_) {
            least = {std::min(least.x, edge.at.x), std::min(least.y, edge.at.y), std::min(least.z, edge.at.z)};
            most = {std::max(most.x, edge.at.x), std::max(most.y, edge.at.y), std::max(most.z, edge.at.z)};
        }
        return cut_timber(least, most, paint);
    }
    // How long the lines for the first and for the second number are up to there. Where it gets narrow they lie closer together.
    std::vector<double> far[2] = {std::vector<double>(static_cast<size_t>(columns_ + 1)), std::vector<double>(static_cast<size_t>(rows_ + 1))};
    double to_east[2] = {};
    Vector ways[2] = {};
    const auto step = [&](const Edge& from, const Edge& to, int which, double part) {
        const Vector way = (space_.place(to.at) - space_.place(from.at)) * part;
        to_east[which] += std::fabs(way.x);
        ways[which] = ways[which] + way;
        return length(way);
    };
    for (int column = 1; column <= columns_; column++) {
        double& here = far[0][static_cast<size_t>(column)] = far[0][static_cast<size_t>(column - 1)];
        for (int row = 0; row <= rows_; row++) here += step(grid(column - 1, row), grid(column, row), 0, 1.0 / (rows_ + 1));
    }
    for (int row = 1; row <= rows_; row++) {
        double& here = far[1][static_cast<size_t>(row)] = far[1][static_cast<size_t>(row - 1)];
        for (int column = 0; column <= columns_; column++) here += step(grid(column, row - 1), grid(column, row), 1, 1.0 / (columns_ + 1));
    }
    const double wide = far[0].back(), high = far[1].back();
    const bool is_second = paint.fibres == Fibres::kAlongSecond || (paint.fibres != Fibres::kAlongFirst && ((paint.flags & kGrownUp) ? to_east[0] * high > to_east[1] * wide : wide * 1.25 < high));
    const WoodPlace begins = begins_there(space_.place(grid(0, 0).at), ways[is_second]);
    for (int row = 0; row <= rows_; row++) {
        for (int column = 0; column <= columns_; column++) {
            const double first = far[0][static_cast<size_t>(column)], second = far[1][static_cast<size_t>(row)];
            grid(column, row).wood = {begins.along + (is_second ? second : first), begins.across + (is_second ? first : second)};
        }
    }
}

}  // namespace beyond
