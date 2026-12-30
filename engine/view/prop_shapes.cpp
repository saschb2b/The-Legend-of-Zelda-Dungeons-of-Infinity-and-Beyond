// The shapes that single tiles of scenery become (prop_builder.h).
#include <algorithm>
#include <cmath>

#include "view/all_around.h"
#include "view/borders.h"
#include "view/cells.h"
#include "view/chance.h"
#include "view/crystals.h"
#include "view/hedge_snow.h"
#include "view/hedge_walls.h"
#include "view/house_door.h"
#include "view/houses.h"
#include "view/logs.h"
#include "view/models.h"
#include "view/parapets.h"
#include "view/pieces.h"
#include "view/prop_builder.h"
#include "view/rails.h"
#include "view/rims.h"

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
        std::vector<Corner> corners;
        Modeller to(space_on_floor(x + (left + right) / 2.0, foot, tile.base, 0, 0), fine_, corners);
        add_small_crystal(to, small, static_cast<int>(chance(static_cast<int>(x), static_cast<int>(y), 152) * 4096));
        add_body({tile.group, tile.row + 1, kBodyTurn, foot, x}, corners);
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
    if (hedge && is_walled(tile, highest)) return;
    if (hedge) row = tile.foot - 1, own_ = hedge_at(tile.plane, tile.column, highest - 1);  // and so do its leaves
    const double high = tile.base + (tile.foot - tile.row) * kTile * kPropRise, low = high - kTile * kPropRise;
    const double top = highest != tile.row ? 1 : hedge ? 0.10 : under ? 0.60 : 1;  // below the eaves
    const double bottom = tile.foot > tile.row + 1 ? 1 : 0.72;
    const Look look{0, 1, 1, props_.cell(tile.plane, tile.column, tile.row).matter, tile.is_over};
    add({tile.group, row, kFrontTurn, y, x, tile.foot},
        {corner(x, y, high, look, top, shown.left, shown.top), corner(x + kTile, y, high, look, top, shown.right, shown.top),
                                                         corner(x, y, low, look, bottom, shown.left, shown.bottom),
                                                         corner(x + kTile, y, low, look, bottom, shown.right, shown.bottom)});
    own_ = -1;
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

int PropBuilder::hedge_at(int plane, int column, int row) const {
    const bool is_there = column >= 0 && column < props_.width && row >= 0 && row < props_.height && !hedges_.empty();
    return is_there ? hedges_[static_cast<size_t>((plane * props_.height + row) * props_.width + column)] : -1;
}

// One goes on straight until the longer one that it meets at a corner, or its end.
void PropBuilder::find_hedges() {
    hedges_.assign(props_.cells.size(), -1);
    const auto is_one = [&](int plane, int column, int row) { return is_leafy(plane, column, row) && prop(plane, column, row).shape != Prop::kRoof; };
    const auto lies_across = [&](int plane, int column, int row) {
        const auto count = [&](int across, int down) {
            int found = 0;
            while (is_one(plane, column + across * (found + 1), row + down * (found + 1))) found++;
            return found;
        };
        return count(-1, 0) + count(1, 0) >= count(0, -1) + count(0, 1);
    };
    int next = 0;
    std::vector<int> open;
    for (int first = 0; first < static_cast<int>(props_.cells.size()); first++) {
        const int plane = first / (props_.width * props_.height);
        const auto column_of = [&](int at) { return at % props_.width; };
        const auto row_of_tile = [&](int at) { return at / props_.width % props_.height; };
        if (hedges_[static_cast<size_t>(first)] >= 0 || !is_one(plane, column_of(first), row_of_tile(first))) continue;
        const bool across = lies_across(plane, column_of(first), row_of_tile(first));
        hedges_[static_cast<size_t>(first)] = next;
        open.assign(1, first);
        while (!open.empty()) {
            const int at = open.back();
            open.pop_back();
            for (const int way : {-props_.width, -1, 1, props_.width}) {
                const int column = column_of(at) + (way == 1) - (way == -1), row = row_of_tile(at) + (way == props_.width) - (way == -props_.width), beside = at + way;
                if (column < 0 || column >= props_.width || row < 0 || row >= props_.height || hedges_[static_cast<size_t>(beside)] >= 0) continue;
                if (!is_one(plane, column, row) || lies_across(plane, column, row) != across) continue;
                hedges_[static_cast<size_t>(beside)] = next;
                open.push_back(beside);
            }
        }
        next++;
    }
}

// A hedge on its low wall, or a roof of leaves on a house.
void PropBuilder::add_hedge(const Tile& tile) {
    const Prop& here = prop(tile.plane, tile.column, tile.row);
    const Props::Stretch rows = props_.rows_of_top(tile.plane, tile.column, tile.row);
    const bool roof = here.shape == Prop::kRoof;
    const bool house = roof && props_.cell(tile.plane, tile.column, tile.row).house;
    const int order = (tile.is_over ? rows.last : tile.row) + 1 + here.rows;
    const double high = here.rows * kTile * kPropRise, x = props_.x + tile.column * kTile, y = props_.y + (tile.row + here.rows) * kTile;
    const double tall = house ? House::tall() : 1;
    HedgeTile hedge{x, y, tile.base + high * tall, roof ? 0 : high};
    hedge.snows = props_.snows;
    hedge.season = props_.season;
    for (int i = 0; i < 4 && roof; i++) {
        const int column = tile.column + i % 2, row = tile.row + i / 2;
        hedge.rise[i] = props_.rise_of_roof(column, row) * tall;
        hedge.slope[i][0] = (props_.rise_of_roof(column + 1, row) - props_.rise_of_roof(column - 1, row)) / (2 * kTile) * tall;
        hedge.slope[i][1] = (props_.rise_of_roof(column, row + 1) - props_.rise_of_roof(column, row - 1)) / (2 * kTile) * tall;
    }
    const auto ends = [&](int across, int down) {
        const int column = tile.column + across, row = tile.row + down;
        const bool outside = column < 0 || column >= props_.width || row < 0 || row >= props_.height;
        return !outside && !(is_leafy(tile.plane, column, row) && prop(tile.plane, column, row).rows == here.rows);
    };
    constexpr int kAcross[HedgeTile::kSides] = {0, 1, 0, -1}, kDown[HedgeTile::kSides] = {-1, 0, 1, 0};
    for (int side = 0; side < HedgeTile::kSides; side++) hedge.open[side] = ends(kAcross[side], kDown[side]);
    if (!roof && AllAround::is_on()) {
        own_ = hedge_at(tile.plane, tile.column, tile.row);
        for (int side = 0; side < HedgeTile::kSides; side++) {
            const int beside = hedge_at(tile.plane, tile.column + kAcross[side], tile.row + kDown[side]);
            hedge.meets[side] = !hedge.open[side] && beside >= 0 && beside != own_;
        }
    }
    for (int corner = 0; corner < 4; corner++) {
        const bool goes_on = !hedge.open[corner % 2 ? HedgeTile::kEast : HedgeTile::kWest] && !hedge.open[corner / 2 ? HedgeTile::kSouth : HedgeTile::kNorth];
        hedge.notch[corner] = goes_on && ends(corner % 2 ? 1 : -1, corner / 2 ? 1 : -1);
    }
    const bool south = hedge.open[HedgeTile::kSouth];
    // The shoots above the doorway hang down the slope behind the lintel. The leaves at its foot lie flat.
    if (house && AllAround::is_on() && rows.last - tile.row <= 2 && HouseDoor::above(props_, tile.column, rows.last)) hedge.open[HedgeTile::kSouth] = tile.row != rows.last;
    Plant plant = leaves_ ? grow_hedge(hedge) : grow_hedge_net(hedge);
    hedge.open[HedgeTile::kSouth] = south;  // the snow still lies in one piece
    // The side wall sits in from the edge of its tile. The last sprays and their snow turn in together.
    const auto fit_eaves = [&](std::vector<Corner>& corners) {
        if (!house || !AllAround::is_on()) return;
        for (const auto side : {HedgeTile::kEast, HedgeTile::kWest}) {
            if (!hedge.open[side]) continue;
            const double edge = side == HedgeTile::kWest ? x : x + kTile, in = side == HedgeTile::kWest ? 1 : -1;
            for (Corner& corner : corners) {
                const double across = (corner.x - edge) * in;
                if (across < kTile) corner.x += static_cast<float>(in * 0.46 * (kTile - across));
            }
        }
    };
    fit_eaves(plant.crown);
    if (!leaves_) props_.plants |= only(kHedgePicture);
    const auto put = [&](Turn turn, const std::vector<Corner>& part) {
        std::vector<Corner> corners;
        plant_there(part, copies_ ? mirror_ * 2 : 0, 0, 0, copies_, 0, corners);
        add_plant({tile.group, order, turn, y, x}, corners);
    };
    put(kSideTurn, plant.foot);
    put(kBodyTurn, plant.crown);
    if (props_.snows) {
        // It comes after these leaves and the next ones to the south, whose edge it hides.
        std::vector<Corner> blanket = cover_hedge(hedge, fine_);
        fit_eaves(blanket);
        const int last = order + (tile.is_over || hedge.open[HedgeTile::kSouth] ? 0 : 1);
        keep({tile.group, last + Props::begins_with_bodies(props_.y + last * kTile), kRoofTurn, y, x}, blanket.data(), blanket.size());
    }
    if (roof) {
        if (!house) add_sides(tile, rows, tile.is_over ? rows.first + here.rows : order, order);
        return;
    }
    add_kerb(tile, hedge);
    own_ = -1;
}

// Whether real stones take the place of the picture of the low wall below a hedge, whose uppermost row is that one.
bool PropBuilder::is_walled(const Tile& tile, int front) const {
    const Prop& top = prop(tile.plane, tile.column, front - 1);
    return AllAround::is_on() && top.shape != Prop::kRoof && top.rows == 1 && prop(tile.plane, tile.column, front).shape == Prop::kFront;
}

// The stones below a hedge go on along its sides, and all of it stands on its own shadow.
void PropBuilder::add_kerb(const Tile& tile, const HedgeTile& hedge) {
    const Props::Stretch rows = props_.rows_of_top(tile.plane, tile.column, tile.row);
    const double x = hedge.x, y = hedge.y, wall = props_.y + (rows.last + 1) * kTile;
    const PropCell& front = props_.cell(tile.plane, tile.column, rows.last + 1);
    const int row = tile.row + prop(tile.plane, tile.column, tile.row).rows;
    const bool walled = is_walled(tile, rows.last + 1);
    if (walled) {
        std::vector<Corner> corners;
        Modeller to(space_on_floor(x, y, tile.base, 0, 0), leaves_, corners);
        add_hedge_wall(to, hedge);
        if (!corners.empty()) add_body({tile.group, row, kSideTurn, y, x}, corners);
    }
    for (const HedgeTile::Side side : {HedgeTile::kNorth, HedgeTile::kEast, HedgeTile::kSouth, HedgeTile::kWest}) {
        // Those in the south have tiles of their own, and only an eye that goes around sees the ones behind it.
        const bool east = side == HedgeTile::kEast, is_aside = east || side == HedgeTile::kWest, open = hedge.open[side] && (is_aside || (side == HedgeTile::kNorth && AllAround::is_on()));
        if (!(open || hedge.meets[side]) || front.prop.shape != Prop::kFront || walled) continue;
        const double edge = east ? x + kTile : x, back = side == HedgeTile::kSouth ? y + kTile : y, first = x + kInset, last = x + kTile - kInset;
        const double to_x = is_aside ? edge : x + kTile, to_y = is_aside ? y + kTile : back, from_x = is_aside ? edge : x, from_y = is_aside ? y : back;
        const Look look{is_aside ? (east ? 1.0 : -1.0) : 0, is_aside ? 0 : side == HedgeTile::kSouth ? 1.0 : -1.0, 1, front.matter, tile.is_over};
        add({tile.group, row, kSideTurn, y, edge},
            {corner(from_x, from_y, hedge.z, look, 0.10, first, wall + kInset), corner(to_x, to_y, hedge.z, look, 0.10, last, wall + kInset),
             corner(from_x, from_y, tile.base, look, 0.72, first, wall + kTile - kInset), corner(to_x, to_y, tile.base, look, 0.72, last, wall + kTile - kInset)});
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

// Whoever walks there is level with the upper floor, so its logs come before everything that stands on them. All that lie side by side are one bridge.
void PropBuilder::add_log(const Tile& tile) {
    const int lies = prop(tile.plane, tile.column, tile.row).rows;
    const bool is_across = lies == 2;
    const auto is_log = [&](int column, int row) {
        const Prop& next = prop(tile.plane, column, row);
        return next.shape == Prop::kLog && next.rows == lies;
    };
    const auto goes_on = [&](int steps) { return is_log(tile.column + (is_across ? steps : 0), tile.row + (is_across ? 0 : steps)); };
    if (goes_on(-1)) return;
    int length = 1;
    while (goes_on(length)) length++;
    const double x = props_.x + tile.column * kTile, y = props_.y + tile.row * kTile;
    std::vector<Corner> corners;
    Modeller to(space_on_floor(x, y, 0, 0, 0), fine_, corners);
    add_bridge_log(to, length * kTile, is_across, static_cast<int>(chance(static_cast<int>(x), static_cast<int>(y), 265) * 4096));
    int first = is_across ? tile.row : tile.column;
    while (is_log(is_across ? tile.column : first - 1, is_across ? first - 1 : tile.row)) first--;
    own_ = kDecks + (is_across ? first * props_.width + tile.column : tile.row * props_.width + first);
    add_body({Props::kReachingUp, tile.row, kTopTurn, y, x}, corners);
    own_ = -1;
}

// --- Rails and borders -----------------------------------------------------------------------------------------------

namespace {
constexpr double kLowFront = 3;  // their picture shows the tops, which lie so much further up than the place they stand on
}

// Where the drawing of a rail or a border is that has its colours: in its own tile, or where a bridge lies over that, in the next one that looks the
// same. Both have their pictures on one canvas (Atlas::kScenery).
Dot PropBuilder::find_drawing(const Tile& tile) const {
    constexpr int kFar = 6;
    const uint8_t form = prop(tile.plane, tile.column, tile.row).across;
    const auto is_seen = [&](int column, int row) {
        const Prop& there = prop(tile.plane, column, row);
        if (there.shape != Prop::kLow || there.across != form) return false;
        for (int plane = tile.plane + 1; plane < Props::kPlanes; plane++) {
            if (prop(plane, column, row).shape != Prop::kFlat) return false;
        }
        return true;
    };
    constexpr int kWays[4][2] = {{0, 1}, {0, -1}, {1, 0}, {-1, 0}};
    for (int far = 0; far <= kFar; far++) {
        for (const auto& [across, down] : kWays) {
            const int column = tile.column + across * far, row = tile.row + down * far;
            if (is_seen(column, row)) return {props_.x + column * kTile, props_.y + row * kTile};
        }
    }
    return {props_.x + tile.column * kTile, props_.y + tile.row * kTile};
}

void PropBuilder::add_low(const Tile& tile) {
    const Prop &here = prop(tile.plane, tile.column, tile.row), &north = prop(tile.plane, tile.column, tile.row - 1);
    if (here.across >= Prop::kParapet) return add_parapet(tile);
    const auto goes_on = [&](int across, int down) { return prop(tile.plane, tile.column + across, tile.row + down).shape == Prop::kLow; };
    const double x = props_.x + tile.column * kTile, y = props_.y + tile.row * kTile;
    const Dot drawn = find_drawing(tile);
    ModelSpace space = space_on_floor(x, y, tile.base, drawn.x, drawn.y);
    std::vector<Corner> corners;
    // Posts stand before what they hold.
    double front = y;
    if (here.across >= Prop::kRim) {
        Modeller to(space, fine_, corners);
        build_rim(to, RimTile::of_number(here.across - Prop::kRim), tile.column * 7 + tile.row * 13);
    } else if (here.across >= Prop::kBorder) {
        Modeller to(space, fine_, corners);
        build_border(to, {here.kind, here.across - Prop::kBorder, goes_on(0, -1), goes_on(0, 1), goes_on(-1, 0), goes_on(1, 0), here.at});
        if ((goes_on(0, -1) || goes_on(0, 1)) && (goes_on(-1, 0) || goes_on(1, 0))) front++;
    } else {
        RailTile rail{here.kind, static_cast<RailTile::Form>(here.across), 0, kTile, tile.column * 7 + tile.row * 13};
        if (rail.form == RailTile::kPost) {
            constexpr double kSize = 0.86;
            space.corner = space.corner + Vector{kTile / 2.0, kTile - kLowFront + 0.6, 0};
            for (Vector* const way : {&space.right, &space.down, &space.out}) *way = *way * kSize;
            front++;
        } else if (rail.form == RailTile::kAcross) {
            rail.from = goes_on(-1, 0) ? 0 : 1;
            rail.to = goes_on(1, 0) ? kTile : kTile - 1;
        } else {
            // Behind the front of a post it goes on without a gap.
            rail.from = north.shape != Prop::kLow ? kLowFront + 1 : north.gap ? 0 : kLowFront;
            rail.to = kTile + kLowFront;
        }
        Modeller to(space, fine_, corners);
        build_rail(to, rail);
    }
    Order order{tile.group, tile.row + 1, kBodyTurn, front, x};
    order.is_barrier = true;
    add_body(order, corners);
    add_low_foot(tile);
}

// All of a flight are built at the first of its tiles.
void PropBuilder::add_steps(const Tile& tile) {
    const auto goes_on = [&](int across, int down) { return prop(tile.plane, tile.column + across, tile.row + down).shape == Prop::kStep; };
    if (goes_on(-1, 0) || goes_on(0, -1)) return;
    PlatformSteps steps{prop(tile.plane, tile.column, tile.row).kind, 1, 1, tile.column * 7 + tile.row * 13};
    while (goes_on(steps.columns, 0)) steps.columns++;
    while (goes_on(0, steps.rows)) steps.rows++;
    const double x = props_.x + tile.column * kTile, y = props_.y + tile.row * kTile;
    std::vector<Corner> corners;
    Modeller to(space_on_floor(x, y, tile.base, x, y), fine_, corners);
    build_platform_steps(to, steps);
    add_body({tile.group, tile.row, kTopTurn, y, x}, corners);
}

// One that goes on over several tiles is built at the first of them, so that its stones need not end with a tile.
void PropBuilder::add_parapet(const Tile& tile) {
    const auto form_at = [&](int across, int down) {
        const Prop& there = prop(tile.plane, tile.column + across, tile.row + down);
        return there.shape == Prop::kLow && there.across >= Prop::kParapet ? static_cast<Parapet::Form>(there.across - Prop::kParapet) : Parapet::kRest;
    };
    Parapet parapet{prop(tile.plane, tile.column, tile.row).kind, form_at(0, 0), 1, tile.column * 7 + tile.row * 13};
    const int across = parapet.form == Parapet::kAcross, down = parapet.form == Parapet::kAlong;
    if (parapet.form == Parapet::kRest || ((across || down) && form_at(-across, -down) == parapet.form)) return;
    while ((across || down) && form_at(across * parapet.tiles, down * parapet.tiles) == parapet.form) parapet.tiles++;
    const double x = props_.x + tile.column * kTile, y = props_.y + tile.row * kTile;
    std::vector<Corner> corners;
    Modeller to(space_on_floor(x, y, tile.base, x, y), fine_, corners);
    build_parapet(to, parapet);
    const ParapetFoot foot = parapet_foot(parapet);
    // What runs to the south comes after the pillar where it begins and before the one where it ends.
    const int row = tile.row + 3;
    Order order{tile.group, row + down, kBodyTurn, y, x};
    order.is_barrier = true;
    add_body(order, corners);
    // Its shadow ends only at its free sides.
    constexpr double kOut = 3;
    const double feet_x[2] = {x + foot.left - (across ? 0 : kOut), x + foot.right + (across ? 0 : kOut)},
                 feet_y[2] = {y + foot.top - (down ? 0 : kOut), y + foot.bottom + (down ? 0 : kOut)};
    Corner feet[4];
    for (int i = 0; i < 4; i++) {
        feet[i] = {static_cast<float>(feet_x[i % 2]), static_cast<float>(feet_y[i / 2]), static_cast<float>(tile.base), 170,
                   across ? 0.0f : i % 2 ? 1.0f : -1.0f, down ? 0.0f : i / 2 ? 1.0f : -1.0f};
    }
    add({tile.base < 0 ? Props::kFeetLower : Props::kFeetUpper, row, kSideTurn, 0, 0}, feet);
}

// Where it touches the floor. The parts of a rail share one shadow, which ends only at its free sides.
void PropBuilder::add_low_foot(const Tile& tile) {
    constexpr double kOut = 2.6;
    const auto is_open = [&](int across, int down) { return prop(tile.plane, tile.column + across, tile.row + down).shape != Prop::kLow; };
    const Prop &here = prop(tile.plane, tile.column, tile.row), &north = prop(tile.plane, tile.column, tile.row - 1);
    const bool open[2] = {is_open(-1, 0), is_open(1, 0)}, up = !is_open(0, -1), down = !is_open(0, 1);
    const double x = props_.x + tile.column * kTile, y = props_.y + tile.row * kTile, back = up && north.gap ? y : y + !up + kLowFront,
        front = y + kTile + (here.gap ? 0 : kLowFront);
    const double feet_x[2] = {x + (open[0] ? 1 - kOut : 0), x + kTile + (open[1] ? kOut - 1 : 0)}, feet_y[2] = {back - (up ? 0 : kOut), front + (down ? 0 : kOut)};
    Corner feet[4];
    for (int i = 0; i < 4; i++) {
        feet[i] = {static_cast<float>(feet_x[i % 2]), static_cast<float>(feet_y[i / 2]), static_cast<float>(tile.base), 170,
                   static_cast<float>(i % 2 ? open[1] : -open[0]), static_cast<float>(i / 2 ? !down : -!up)};
    }
    add({tile.base < 0 ? Props::kFeetLower : Props::kFeetUpper, tile.row + 1, kSideTurn, 0, 0}, feet);
}

}  // namespace beyond
