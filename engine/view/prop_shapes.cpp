// The shapes that single tiles of scenery become (prop_builder.h).
#include <algorithm>
#include <cmath>

#include "view/cells.h"
#include "view/pieces.h"
#include "view/prop_builder.h"

namespace beyond {

Corner PropBuilder::corner(double x, double y, double z, const Look& look, double light, double u, double v) {
    return {static_cast<float>(x), static_cast<float>(y), static_cast<float>(z),
            body_colour(look.across, look.down, light * look.light * 255, look.matter),
            static_cast<float>(u) + (look.overhead ? Props::kOverhead : 0), static_cast<float>(v)};
}

// Whether the tile beside this one shows more of the same picture.
bool PropBuilder::goes_on(const Tile& tile, int across, int down) const {
    const int column = tile.column + across, row = tile.row + down;
    const Prop &here = prop(tile.plane, tile.column, tile.row), &next = prop(tile.plane, column, row);
    if (next.shape != here.shape) return false;
    return here.is_top() ? next.rows == here.rows : props_.foot_of(tile.plane, column, row) == tile.foot;
}

PropBuilder::Shown PropBuilder::shown_by(const Tile& tile) const {
    const double x = props_.x + tile.column * kTile, y = props_.y + tile.row * kTile;
    const auto inset = [&](int across, int down) { return goes_on(tile, across, down) ? 0 : kInset; };
    return {x + inset(-1, 0), y + inset(0, -1), x + kTile - inset(1, 0), y + kTile - inset(0, 1)};
}

// --- What stands -----------------------------------------------------------------------------------------------------

void PropBuilder::add_stand(const Tile& tile) {
    const Prop& here = prop(tile.plane, tile.column, tile.row);
    const Matter::Kind matter = props_.cell(tile.plane, tile.column, tile.row).matter;
    const double x = props_.x + tile.column * kTile, y = props_.y + tile.foot * kTile - here.gap;
    const Shown shown = shown_by(tile);
    for (int row = tile.row; row <= tile.row + 1 && row < tile.foot; row++) {
        // What the room's edge cuts off goes on a little, mirrored.
        const bool beyond = row > tile.row;
        if (beyond && row < props_.height) break;
        const int high = (tile.foot - row) * kTile - here.gap, low = std::max(high - kTile, 0);
        const double top = beyond ? shown.bottom : shown.top, end = beyond ? shown.top : shown.bottom;
        const double bottom = top + (end - top) * (high - low) / kTile;
        Corner quad[4];
        for (int i = 0; i < 4; i++) {
            const int right = i % 2, rise = i < 2 ? high : low;
            Look look{0, 0, 1, int{matter} | kIsCard | (matter == Matter::kLeaves ? kSways : 0), tile.is_over};
            if (here.across) {
                // A part of a crown is as round as the whole.
                const bool is_tree = here.across < 9;
                look.across = is_tree ? (here.across + right - 5) / 4.0 : (here.across + right - 11) / 1.9;
                look.down = is_tree ? (47 - rise) / 33.0 : (20 - rise) / 12.5;
                const double far = std::sqrt(look.across * look.across + look.down * look.down);
                if (far > 0.94) look.across *= 0.94 / far, look.down *= 0.94 / far;
            }
            const double up = here.shape == Prop::kBars ? std::round(rise * kBarsRise) : rise;
            quad[i] = corner(x + right * kTile, y, tile.base, look, up / 255, right ? shown.right : shown.left, i < 2 ? top : bottom);
        }
        add({tile.group, tile.foot, tile.is_over ? kOverheadTurn : kFrontTurn, y, x}, quad);
    }
    // Every tile of its last row stands on its own piece of shadow.
    if (tile.row + 1 == tile.foot && !tile.is_over) add_foot(tile.foot, x + kTile / 2.0, y - 1, tile.base, kTile * 0.9, 3.5, 150, true);
}

void PropBuilder::add_small(const Tile& tile) {
    const Prop& here = prop(tile.plane, tile.column, tile.row);
    const bool mirrored = here.gap >= Small::kHeight;
    const double x = props_.x + tile.column * kTile, y = props_.y + tile.row * kTile;
    for (const Small& small : kSmallTable) {
        if (small.column != Small::kLeft + here.across || small.row != Small::kTop + here.gap % Small::kHeight) continue;
        const int left = mirrored ? kTile - small.right : small.left, right = left + small.right - small.left;
        const double foot = y + small.bottom, half = (right - left) / 2.0;
        add_foot(tile.row + 1, x + (left + right) / 2.0, foot - 0.6, tile.base, half + 1.6, half * 0.5 + 1.4, 190, true);
        if (small.is_mushroom()) continue;
        Corner quad[4];
        for (int i = 0; i < 4; i++) {
            const Look look{i % 2 ? 0.72 : -0.72, i < 2 ? -0.62 : 0.45, 1, int{Matter::kCrystal} | kIsCard, tile.is_over};
            quad[i] = corner(x + (i % 2 ? right : left), foot, tile.base, look, (i < 2 ? small.bottom - small.top : 0) / 255.0,
                             x + (i % 2 ? right - kInset : left + kInset), y + (i < 2 ? small.top + kInset : small.bottom - kInset));
        }
        add({tile.group, tile.row + 1, kBodyTurn, foot, x}, quad);
    }
}

// --- Houses and counters ---------------------------------------------------------------------------------------------

void PropBuilder::add_front(const Tile& tile) {
    const double x = props_.x + tile.column * kTile, y = props_.y + tile.foot * kTile;
    const Shown shown = shown_by(tile);
    int row = tile.foot, highest = tile.row;
    while (prop(tile.plane, tile.column, highest - 1).shape == Prop::kFront) highest--;
    const bool under = prop(Props::kOver, tile.column, highest - 1).is_top();
    if (under && !tile.is_over) {
        // Someone in a doorway stands before the wall and under the roof.
        const int first = props_.rows_of_top(Props::kOver, tile.column, highest - 1).first;
        row = first + prop(Props::kOver, tile.column, first).rows;
    }
    if (props_.cell(tile.plane, tile.column, tile.row).rampart) row = tile.foot - 1;  // the hole of a bomb hangs on it and comes after it
    const bool hedge = is_leafy(tile.plane, tile.column, highest - 1);
    if (hedge) row = tile.foot - 1;  // and so do its leaves
    const double high = tile.base + (tile.foot - tile.row) * kTile * kPropRise, low = high - kTile * kPropRise;
    const double top = highest != tile.row ? 1 : hedge ? 0.10 : under ? 0.60 : 1;  // below the eaves
    const double bottom = tile.foot > tile.row + 1 ? 1 : 0.72;
    const Look look{0, 1, 1, props_.cell(tile.plane, tile.column, tile.row).matter, tile.is_over};
    add({tile.group, row, kFrontTurn, y, x, tile.foot},
        {corner(x, y, high, look, top, shown.left, shown.top), corner(x + kTile, y, high, look, top, shown.right, shown.top),
                                                         corner(x, y, low, look, bottom, shown.left, shown.bottom),
                                                         corner(x + kTile, y, low, look, bottom, shown.right, shown.bottom)});
}

void PropBuilder::add_top(const Tile& tile) {
    const Prop& here = prop(tile.plane, tile.column, tile.row);
    const Props::Stretch rows = props_.rows_of_top(tile.plane, tile.column, tile.row);
    // Low tops go by their own row. A roof covers whoever is anywhere inside or behind the house.
    const int order = (tile.is_over ? rows.last : tile.row) + 1 + here.rows;
    add_sides(tile, rows, tile.is_over ? rows.first + here.rows : order, order);

    const Shown shown = shown_by(tile);
    const double x = props_.x + tile.column * kTile, y = props_.y + (tile.row + here.rows) * kTile;
    const double z = tile.base + here.rows * kTile * kPropRise;
    double rise[4] = {};
    for (int i = 0; i < 4 && here.shape == Prop::kRoof; i++) rise[i] = props_.rise_of_roof(tile.column + i % 2, tile.row + i / 2);
    const double across = ((rise[0] + rise[2]) - (rise[1] + rise[3])) / (2 * kTile),
        down = ((rise[0] + rise[1]) - (rise[2] + rise[3])) / (2 * kTile);
    const double length = std::sqrt(across * across + down * down + 1);
    const Look look{across / length, down / length, 1,
                    here.shape == Prop::kRoof ? Matter::kRoof : props_.cell(tile.plane, tile.column, tile.row).matter, tile.is_over};
    Corner quad[4];
    for (int i = 0; i < 4; i++) {
        quad[i] = corner(x + i % 2 * kTile, y + i / 2 * kTile, z + rise[i], look, 1, i % 2 ? shown.right : shown.left,
                         i / 2 ? shown.bottom : shown.top);
    }
    add({tile.group, order, tile.is_over ? kRoofTurn : kTopTurn, y, x}, quad);
}

bool PropBuilder::is_leafy(int plane, int column, int row) const {
    const PropCell& cell = props_.cell(plane, column, row);
    return cell.prop.is_top() && cell.matter == Matter::kLeaves;
}

// A hedge on its low wall, or a roof of leaves on a house.
void PropBuilder::add_hedge(const Tile& tile) {
    const Prop& here = prop(tile.plane, tile.column, tile.row);
    const Props::Stretch rows = props_.rows_of_top(tile.plane, tile.column, tile.row);
    const bool roof = here.shape == Prop::kRoof;
    const int order = (tile.is_over ? rows.last : tile.row) + 1 + here.rows;
    const double high = here.rows * kTile * kPropRise, x = props_.x + tile.column * kTile, y = props_.y + (tile.row + here.rows) * kTile;
    HedgeTile hedge{x, y, tile.base + high, roof ? 0 : high};
    for (int i = 0; i < 4 && roof; i++) hedge.rise[i] = props_.rise_of_roof(tile.column + i % 2, tile.row + i / 2);
    constexpr int kAcross[HedgeTile::kSides] = {0, 1, 0, -1}, kDown[HedgeTile::kSides] = {-1, 0, 1, 0};
    for (int side = 0; side < HedgeTile::kSides; side++) {
        const int column = tile.column + kAcross[side], row = tile.row + kDown[side];
        const bool outside = column < 0 || column >= props_.width || row < 0 || row >= props_.height;
        hedge.open[side] = !outside && !(is_leafy(tile.plane, column, row) && prop(tile.plane, column, row).rows == here.rows);
    }
    const Plant plant = leaves_ ? grow_hedge(hedge) : grow_hedge_net(hedge);
    const auto put = [&](Turn turn, const std::vector<Corner>& part) {
        std::vector<Corner> corners;
        plant_there(part, copies_ ? mirror_ * 2 : 0, 0, 0, copies_, 0, corners);
        add_plant({tile.group, order, turn, y, x}, corners);
    };
    put(kSideTurn, plant.foot);
    put(kBodyTurn, plant.crown);
    if (roof) {
        if (!props_.cell(tile.plane, tile.column, tile.row).house) add_sides(tile, rows, tile.is_over ? rows.first + here.rows : order, order);
        return;
    }
    add_kerb(tile, hedge);
}

// The stones below a hedge go on along its sides, and all of it stands on its own shadow.
void PropBuilder::add_kerb(const Tile& tile, const HedgeTile& hedge) {
    const Props::Stretch rows = props_.rows_of_top(tile.plane, tile.column, tile.row);
    const double x = hedge.x, y = hedge.y, wall = props_.y + (rows.last + 1) * kTile;
    const PropCell& front = props_.cell(tile.plane, tile.column, rows.last + 1);
    const int row = tile.row + prop(tile.plane, tile.column, tile.row).rows;
    for (const HedgeTile::Side side : {HedgeTile::kEast, HedgeTile::kWest}) {
        if (!hedge.open[side] || front.prop.shape != Prop::kFront) continue;
        const bool east = side == HedgeTile::kEast;
        const double edge = east ? x + kTile : x, first = x + kInset, last = x + kTile - kInset;
        const Look look{east ? 1.0 : -1.0, 0, 1, front.matter, tile.is_over};
        add({tile.group, row, kSideTurn, y, edge},
            {corner(edge, y, hedge.z, look, 0.10, first, wall + kInset), corner(edge, y + kTile, hedge.z, look, 0.10, last, wall + kInset),
             corner(edge, y, tile.base, look, 0.72, first, wall + kTile - kInset), corner(edge, y + kTile, tile.base, look, 0.72, last, wall + kTile - kInset)});
    }
    constexpr double kOut = 4.5;
    const bool* const open = hedge.open;
    if (!open[HedgeTile::kNorth] && !open[HedgeTile::kEast] && !open[HedgeTile::kSouth] && !open[HedgeTile::kWest]) return;
    const double feet_x[2] = {x - (open[HedgeTile::kWest] ? kOut : 0), x + kTile + (open[HedgeTile::kEast] ? kOut : 0)};
    const double feet_y[2] = {y - (open[HedgeTile::kNorth] ? kOut : 0), y + kTile + (open[HedgeTile::kSouth] ? kOut : 0)};
    Corner feet[4];
    for (int i = 0; i < 4; i++) {
        feet[i] = {static_cast<float>(feet_x[i % 2]), static_cast<float>(feet_y[i / 2]), static_cast<float>(tile.base), 200,
                   static_cast<float>(i % 2 ? open[HedgeTile::kEast] : -open[HedgeTile::kWest]), static_cast<float>(i / 2 ? open[HedgeTile::kSouth] : -open[HedgeTile::kNorth])};
    }
    add({tile.base < 0 ? Props::kFeetLower : Props::kFeetUpper, row + 1, kSideTurn, 0, 0}, feet);
}

// The wall below a top continues around both corners.
void PropBuilder::add_sides(const Tile& tile, const Props::Stretch& rows, int order, int foot) {
    const Prop& here = prop(tile.plane, tile.column, tile.row);
    int plane = tile.plane;
    if (prop(plane, tile.column, rows.last + 1).shape != Prop::kFront) plane = tile.group == Props::kOnUpper ? Props::kUpper
        : Props::kLower;
    const PropCell& front = props_.cell(plane, tile.column, rows.last + 1);
    const bool walled = front.prop.shape == Prop::kFront;
    const double x = props_.x + tile.column * kTile, y = props_.y + (tile.row + here.rows) * kTile,
        z = tile.base + here.rows * kTile * kPropRise;
    const double wall = walled ? props_.y + (rows.last + 1) * kTile + 0.5 : props_.y + tile.row * kTile + 4;
    const double end = walled ? wall + here.rows * kTile - 1 : wall;
    for (int side = 0; side < 2; side++) {
        const Prop& beside = prop(tile.plane, tile.column + (side ? 1 : -1), tile.row);
        if ((beside.is_top() && beside.rows >= here.rows) || beside.shape == Prop::kSlope) continue;
        const double edge = x + side * kTile, u = side ? edge - 2 : edge + 2;
        const Look look{side ? 1.0 : -1.0, 0, 1, walled ? front.matter : props_.cell(tile.plane, tile.column, tile.row).matter,
                        walled ? plane == Props::kOver : tile.is_over};
        add({tile.group, order, kSideTurn, y, edge, foot},
            {corner(edge, y, z, look, 0.9, u, wall), corner(edge, y + kTile, z, look, 0.9, u, wall),
                                                            corner(edge, y, tile.base, look, 0.65, u, end),
                                                            corner(edge, y + kTile, tile.base, look, 0.65, u, end)});
    }
}

// The side of the castle's outer wall. The game draws it eight pixels wide, so its foot is that far out, and as in all pictures of the
// game what is at the top is drawn higher up than what is below it.
void PropBuilder::add_slope(const Tile& tile) {
    constexpr double kWide = 7.2, kLine = 1.5;  // of its picture, and the dark line at its foot
    const PropCell& cell = props_.cell(tile.plane, tile.column, tile.row);
    const auto goes_on_at = [&](int row) { return prop(tile.plane, tile.column, row).shape == Prop::kSlope; };
    int first = tile.row;
    while (goes_on_at(first - 1)) first--;
    const double x = props_.x + tile.column * kTile, v = props_.y + tile.row * kTile, end = x + kTile, u = x + kInset;
    const double up = cell.prop.rows * kTile, high = tile.base + up * kPropRise;
    const Look side{0.97, 0, 1, cell.matter}, front{0, 1, 1, cell.matter};
    if (tile.row < first + cell.prop.rows) {
        // Beside its upper end one sees the front of the part that runs across.
        const int foot = first + cell.prop.rows;
        const double y = props_.y + foot * kTile, z = high - (tile.row - first) * kTile * kPropRise, low = z - kTile * kPropRise;
        add({tile.group, foot, kFrontTurn, y, x},
            {corner(x, y, z, front, 1, u, v), corner(end, y, z, front, 1, end, v), corner(x, y, low, front, 1, u, v + kTile),
             corner(end, y, low, front, 1, end, v + kTile)});
        return;
    }
    const double to = v + kTile;
    add({tile.group, tile.row + 1, kSideTurn, v, x},
        {corner(x, v, high, side, 1, u, v - up), corner(x, to, high, side, 1, u, to - up), corner(end, v, tile.base, side, 0.72, x + kWide, v),
         corner(end, to, tile.base, side, 0.72, x + kWide, to)});
    if (goes_on_at(tile.row + 1)) return;
    const Corner tip = corner(x, to, high, front, 1, u, to - up);
    add({tile.group, tile.row + 1, kFrontTurn, to, x},
        {tip, tip, corner(x, to, tile.base, front, 0.72, u, to - kLine), corner(end, to, tile.base, front, 0.72, x + kWide - 1.2, to - kLine)});
}

// Half a round log on the ropes of its bridge. Whoever walks there is level with the upper floor, and what lies below is seen between
// two of them.
void PropBuilder::add_log(const Tile& tile) {
    constexpr double kRopes = 0.4, kTurned = 0.92;
    const int lies = prop(tile.plane, tile.column, tile.row).rows;
    const auto goes_on_at = [&](int row) {
        const Prop& next = prop(tile.plane, tile.column, row);
        return next.shape == Prop::kLog && next.rows == lies;
    };
    const double x = props_.x + tile.column * kTile, y = props_.y + tile.row * kTile;
    const Look back{0, 0, 1, Matter::kWood};
    const Order order{Props::kReachingUp, tile.row, kTopTurn, y, x};
    const bool is_across = lies == 2, starts = !goes_on_at(tile.row - 1), ends = !goes_on_at(tile.row + 1);
    // Its two sides, from the middle of its back down to the ropes
    for (const bool second : {false, true}) {
        const double way = second ? kTurned : -kTurned, z0 = second ? kLogHigh : kRopes, z1 = second ? kRopes : kLogHigh;
        const Look side{is_across ? 0 : way, is_across ? way : 0, 1, Matter::kWood};
        const Look &from = second ? back : side, &to = second ? side : back;
        if (is_across) {
            const double y0 = y + (second ? 4 : 0.6), y1 = y + (second ? 7.9 : 4), end = x + kTile;
            add(order, {corner(x, y0, z0, from, 1, x, y0), corner(end, y0, z0, from, 1, end, y0), corner(x, y1, z1, to, 1, x, y1),
                        corner(end, y1, z1, to, 1, end, y1)});
        } else {
            const double x0 = x + (second ? 4.5 : 0.9), x1 = x + (second ? 7.9 : 4.5), y0 = y + (starts ? 1.5 : 0), y1 = y + (ends ? 6.5 : kTile);
            add(order, {corner(x0, y0, z0, from, 1, x0, y0), corner(x1, y0, z1, to, 1, x1, y0), corner(x0, y1, z0, from, 1, x0, y1),
                        corner(x1, y1, z1, to, 1, x1, y1)});
        }
    }
    if (is_across || !ends) return;
    constexpr double kEnd = 6.5, kUnder = 0.6;
    const Look cut{0, 1, 0.8, Matter::kWood};
    add({Props::kReachingUp, tile.row, kFrontTurn, y, x},
        {corner(x + 2, y + kEnd, kLogHigh - 0.5, cut, 1, x + 2, y + 4.2), corner(x + 7, y + kEnd, kLogHigh - 0.5, cut, 1, x + 7, y + 4.2),
         corner(x + 2, y + kEnd, -kUnder, cut, 0.7, x + 2, y + 5.9), corner(x + 7, y + kEnd, -kUnder, cut, 0.7, x + 7, y + 5.9)});
}

// --- Rails and borders -----------------------------------------------------------------------------------------------

// Their picture shows the tops, which lie three rows further up than the place they stand on.
void PropBuilder::add_low(const Tile& tile) {
    constexpr double kHigh = 6, kFront = 3, kDark = 0.62;
    const Prop &here = prop(tile.plane, tile.column, tile.row), &north = prop(tile.plane, tile.column, tile.row - 1);
    const bool up = north.shape == Prop::kLow, down = prop(tile.plane, tile.column, tile.row + 1).shape == Prop::kLow;
    const Prop* const beside[2] = {&prop(tile.plane, tile.column - 1, tile.row), &prop(tile.plane, tile.column + 1, tile.row)};
    const bool open[2] = {beside[0]->shape != Prop::kLow, beside[1]->shape != Prop::kLow};
    const int matter = props_.cell(tile.plane, tile.column, tile.row).matter;
    const double u = props_.x + tile.column * kTile, v = props_.y + tile.row * kTile, x[2] = {u + open[0], u + kTile - open[1]};
    const double first = v + !up, last = v + kTile - here.gap, base = tile.base, z = base + kHigh;
    // Behind the front of a post it goes on without a gap.
    const double back = up && north.gap ? v : first + kFront, front = v + kTile + (here.gap ? 0 : kFront);
    const Look flat{0, 0, 1, matter}, south{0, 1, 1, matter}, edge{0, 0.7, 1, matter};
    const auto put = [&](Turn turn, const Corner(&quad)[4]) { add({tile.group, tile.row + 1, turn, static_cast<double>(quad[0].y),
                                                                   static_cast<double>(quad[0].x)}, quad); };
    const double cut_left = open[0], cut_right = open[1], cut = here.gap || !down ? 1 : 0;
    for (int side = 0; side < 2; side++) {
        const double turned = side ? 1 : -1, in = -turned, from = open[side] ? back : v + kTile, column = x[side] + in * 0.5;
        if (!open[side] && (here.gap || !beside[side]->gap)) continue;
        const Look look{turned, 0, 1, matter}, bevel{turned * 0.7, 0, 1, matter};
        put(kSideTurn, {corner(x[side], from, z - 1, look, 1, column, first + 0.5),
                        corner(x[side], front, z - 1, look, 1, column, last - 0.5),
                        corner(x[side], from, base, look, kDark, column, first + 0.5),
                        corner(x[side], front, base, look, kDark, column, last - 0.5)});
        put(kFrontTurn, {corner(x[side], from, z - 1, bevel, 1, column, first + 0.5),
                         corner(x[side] + in, from, z, bevel, 1, column + in, first + 0.5),
                         corner(x[side], front - cut, z - 1, bevel, 1, column, last - 0.5),
                         corner(x[side] + in, front - cut, z, bevel, 1, column + in, last - 0.5)});
    }
    if (here.gap || !down) {
        const double start = here.gap ? last : last - 2, end = v + kTile - kInset, left = x[0] + kInset, right = x[1] - kInset;
        put(kFrontTurn, {corner(x[0], front, z - 1, south, 1, left, start + kInset),
                         corner(x[1], front, z - 1, south, 1, right, start + kInset),
                         corner(x[0], front, base, south, kDark, left, end), corner(x[1], front, base, south, kDark, right, end)});
        put(kTopTurn, {corner(x[0] + cut_left, front - 1, z, edge, 1, x[0] + cut_left + kInset, start - 0.6),
                       corner(x[1] - cut_right, front - 1, z, edge, 1, x[1] - cut_right - kInset, start - 0.6),
                       corner(x[0], front, z - 1, edge, 1, left, start - 0.3), corner(x[1], front, z - 1, edge, 1, right, start - 0.3)});
    }
    const double left = x[0] + cut_left, right = x[1] - cut_right, u0 = left + (open[0] ? 0 : kInset), u1 = right - (open[1] ? 0 : kInset);
    put(kTopTurn, {corner(left, back, z, flat, 1, u0, first + kInset), corner(right, back, z, flat, 1, u1, first + kInset),
                   corner(left, front - cut, z, flat, 1, u0, last - kInset), corner(right, front - cut, z, flat, 1, u1, last - kInset)});
    if (here.across) add_post(tile);
    // Where it touches the floor. Its parts share one shadow, which ends only at its free sides.
    constexpr double kOut = 2.6;
    const double feet_x[2] = {x[0] - (open[0] ? kOut : 0), x[1] + (open[1] ? kOut : 0)},
        feet_y[2] = {back - (up ? 0 : kOut), front + (down ? 0 : kOut)};
    Corner feet[4];
    for (int i = 0; i < 4; i++) {
        feet[i] = {static_cast<float>(feet_x[i % 2]), static_cast<float>(feet_y[i / 2]), static_cast<float>(base), 170,
                   static_cast<float>(i % 2 ? open[1] : -open[0]), static_cast<float>(i / 2 ? !down : -!up)};
    }
    add({base < 0 ? Props::kFeetLower : Props::kFeetUpper, tile.row + 1, kSideTurn, 0, 0}, feet);
}

// It is a little wider and higher than the rail that it holds.
void PropBuilder::add_post(const Tile& tile) {
    const int matter = props_.cell(tile.plane, tile.column, tile.row).matter, row = tile.row + 1;
    const double u = props_.x + tile.column * kTile, v = props_.y + tile.row * kTile, base = tile.base, high = base + 9;
    const double left = u + 0.4, right = u + kTile - 0.4, back = v + 2.6, front = v + kTile + 0.6;
    const Look flat{0, 0, 1, matter}, south{0, 1, 1, matter};
    for (int side = 0; side < 2; side++) {
        const Look look{side ? 1.0 : -1.0, 0, 1, matter};
        const double x = side ? right : left, column = side ? u + 6.5 : u + 1.5;
        add({tile.group, row, kBodyTurn, back, x},
            {corner(x, back, high, look, 1, column, v + 5.3), corner(x, front, high, look, 1, column, v + 5.3),
                                                    corner(x, back, base, look, 0.62, column, v + 6.7),
                                                    corner(x, front, base, look, 0.62, column, v + 6.7)});
    }
    add({tile.group, row, kBodyTurn, front, u},
        {corner(left, front, high, south, 1, u + 1.2, v + 5.2), corner(right, front, high, south, 1, u + 6.8, v + 5.2),
                                                 corner(left, front, base, south, 0.62, u + 1.2, v + 7.4),
                                                 corner(right, front, base, south, 0.62, u + 6.8, v + 7.4)});
    add({tile.group, row, kBodyTurn, front + 0.1, u},
        {corner(left, back, high, flat, 1, u + 1.2, v + 0.2), corner(right, back, high, flat, 1, u + 6.8, v + 0.2),
                                                       corner(left, front, high, flat, 1, u + 1.2, v + 4.9),
                                                       corner(right, front, high, flat, 1, u + 6.8, v + 4.9)});
}

}  // namespace beyond
