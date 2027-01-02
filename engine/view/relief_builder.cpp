#include "view/relief_builder.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <utility>

#include "view/all_around.h"
#include "view/closed_walls.h"
#include "view/lava_banks.h"
#include "view/matter.h"
#include "view/slopes.h"
#include "view/wall_faces.h"

namespace beyond {

#if defined(__3DS__)
Relief ReliefBuilder::take() {
    rows_.reset();
    courses_.reset();
    drawing_.reset();
    given_ = {};
    closed_ = {};
    std::vector<Door>().swap(doors_);
    std::vector<uint8_t>().swap(ground_[0]);
    std::vector<uint8_t>().swap(ground_[1]);
    if (relief_.chunked) {
        relief_.corner_chunks = std::move(corners_);
        corners_.clear();
    } else {
        corners_.drain_to(relief_.corners);
    }
    return std::move(relief_);
}
#endif

ReliefBuilder::ReliefBuilder(const CellGrid& given, std::vector<Stairs> stairs, bool meadow) : given_(given), closed_(given) {
    relief_.width = given.width;
    relief_.height = given.height;
    relief_.x = static_cast<float>(given.x);
    relief_.y = static_cast<float>(given.y);
    relief_.meadow = meadow;
    relief_.wall_kind = given.wall_kind;
    relief_.stairs = std::move(stairs);
}

void ReliefBuilder::lower_walls() {
    if (deep_ && relief_.indoors && !relief_.tall && !relief_.meadow) {
        relief_.below = std::make_unique<const Walls>(given_, relief_.stairs);
        open_ways();
    }
}

Relief ReliefBuilder::outline() {
    look_around();
    lower_walls();
    if (relief_.indoors) raise_walls();
    return take();
}

void ReliefBuilder::raise_walls() {
    relief_.walls = std::make_unique<const Walls>(given_, closed_, relief_.tall, relief_.meadow, relief_.below.get());
}

bool ReliefBuilder::step() {
    constexpr Relief::Pass kPasses[] = {Relief::kUpperRim, Relief::kLower, Relief::kUpper, Relief::kBetween, Relief::kHigher, Relief::kRoof,
                                        Relief::kWays};
    constexpr int kFirst = 3, kLast = kFirst + static_cast<int>(std::size(kPasses));
    if (rows_) {
        if (!add_rows()) end_pass();
        return true;
    }
    const int stage = stage_++;
    if (stage == 0) {
        look_around();
    } else if (stage == 1) {
        lower_walls();
        if (!relief_.indoors) stage_ = kLast;
        add_slopes();
    } else if (stage == 2) {
        raise_walls();
        if (given_.wall_kind >= 0) courses_ = std::make_unique<WallCourses>(given_, in_stone_);
        else if (given_.beam) drawing_ = std::make_unique<const WallDrawing>(given_);
        if (spares_ && is_house_kind(given_.wall_kind)) courses_->set_hidden(&relief_.hidden);
        relief_.closed = AllAround::is_on() && !relief_.meadow;
        if (relief_.closed) {
            AllAround::set(false);
            if (relief_.below) relief_.own_below = std::make_unique<const Walls>(given_, relief_.stairs);
            relief_.own_walls = std::make_unique<const Walls>(given_, closed_, relief_.tall, relief_.meadow, relief_.own_below.get());
            AllAround::set(true);
        }
    } else if (stage < kLast) {
        add_walls(kPasses[stage - kFirst]);
    }
    if (stage < kLast) return true;
    if (relief_.closed || (AllAround::is_on() && relief_.meadow && relief_.walls)) close();
    if (relief_.meadow) relief_.indoors = false;  // its walls are cliffs under the open sky
    return false;
}

// --- What a room is --------------------------------------------------------------------------------------------------

// Whether no place on the upper floor is as large as a wall is thick. The frames of doors reach there too.
bool ReliefBuilder::is_only_lower() const {
    for (int row = 0; row + 3 <= given_.height; row++) {
        for (int column = 0; column + 3 <= given_.width; column++) {
            bool is_floor = true;
            for (int i = 0; i < 9 && is_floor; i++) {
                is_floor = (given_.cell(column + i % 3, row + i / 3) & (kCellCover | kCellWall | kCellInner)) == (kCellCover | kCellInner);
            }
            if (is_floor) return false;
        }
    }
    return true;
}

// Whether there are only walls around a tile.
bool ReliefBuilder::is_buried(int column, int row) const {
    for (int y = std::max(row - 2, 0); y <= std::min(row + 2, given_.height - 1); y++) {
        for (int x = std::max(column - 2, 0); x <= std::min(column + 2, given_.width - 1); x++) {
            if ((given_.cell(x, y) & (kCellWall | kCellInner)) == kCellInner) return false;
        }
    }
    return true;
}

// Whether a tile without a wall lies in a gap between walls that is no wider than a doorway.
bool ReliefBuilder::is_doorway(int column, int row, bool across) const {
    constexpr int kWidest = 6;
    // So many tiles are open from this one on, itself included. The last tile of the rim does not count.
    const auto count = [&](int way, int most) {
        int open = 0;
        while (open <= kWidest && open < most &&
               !(given_.cell(across ? column + way * open : column, across ? row : row + way * open) & kCellWall)) open++;
        return open;
    };
    const int at = across ? column : row, last = (across ? given_.width : given_.height) - 1;
    return count(-1, at) + count(1, last - at) - 1 <= kWidest;
}

// A doorway is painted on the wall around it, so it rises with that wall.
void ReliefBuilder::close_doorways() {
    for (int row = 0; row < given_.height; row++) {
        for (int column = 0; column < given_.width; column++) {
            if (given_.cell(column, row) & kCellWall) continue;
            const bool ends = row < band_ || row >= given_.height - band_, sides = column < band_ || column >= given_.width - band_;
            if ((ends && is_doorway(column, row, true)) ||
                (sides && is_doorway(column, row, false))) closed_.cell(column, row) |= kCellWall;
        }
    }
}

// A way out below the upper floor goes on under its wall. East and west there is a top over it outside as over the others. In the north
// it is hidden behind that wall, and south of the lower floor its own wall has it.
void ReliefBuilder::open_ways() {
    for (int row = 0; row < given_.height; row++) {
        for (int column = 0; column < given_.width; column++) {
            if ((given_.cell(column, row) & (kCellWay | kCellWall | kCellCover)) != kCellWay) continue;
            const int west = column, east = given_.width - 1 - column, side = std::min(west, east);
            if (std::min(row, given_.height - 1 - row) < side) continue;
            for (int far = 1; far <= std::min(5, side); far++) {
                uint16_t& cell = given_.cell(column + (west <= east ? -far : far), row);
                if (!(cell & kCellWall)) continue;
                cell |= kCellWay;
                break;
            }
        }
    }
}

void ReliefBuilder::look_around() {
    relief_.sky = true;
    for (int column = 0; column < given_.width; column++) {
        if (given_.height > kRim && (given_.cell(column, kRim) & kCellWall)) relief_.sky = false;
    }
    for (size_t i = 0; i < given_.cells.size(); i++) {
        deep_ = deep_ || !(given_.cells[i] & kCellCover);
        if (relief_.indoors || !(given_.cells[i] & kCellRoof)) continue;
        relief_.indoors = true;
        if (!given_.matters.empty()) roof_ = given_.matters[given_.cells.size() * CellGrid::kTops + i];
    }
    relief_.tall = deep_ && relief_.indoors && is_only_lower();
    band_ = kRim + (relief_.tall ? 8 : 5);
    for (size_t i = 0; i < given_.cells.size() && relief_.tall; i++) {
        if (given_.cells[i] & (kCellUnder | kCellCover)) given_.cells[i] |= kCellWall, closed_.cells[i] |= kCellWall;
    }
    if (relief_.indoors) close_doorways();
}

// --- Its faces -------------------------------------------------------------------------------------------------------

void ReliefBuilder::add_slopes() {
    Slopes slopes(relief_, closed_);
    if (deep_ && !relief_.tall && !relief_.below) {
        const auto is_covered = [&](int column, int row) {
            for (int y = std::max(row - 2, 0); y <= std::min(row + 4, given_.height - 1); y++) {
                for (int x = std::max(column - 2, 0); x <= std::min(column + 2, given_.width - 1); x++) {
                    const unsigned cell = closed_.cell(x, y);
                    if (!(cell & kCellCover) || (cell & kCellRagged)) return false;
                    const double at_x = (x - kRim + 0.5) * kTile, at_y = (y - kRim + 0.5) * kTile;
                    for (const Stairs& stairs : relief_.stairs) {
                        if (stairs.has(at_x, at_y)) return false;
                    }
                }
            }
            return true;
        };
        slopes.add_lower(mark([&](int column, int row) { return (closed_.cell(column, row) & kCellInner) &&
                                                        !(relief_.indoors ? is_buried(column, row) : is_covered(column, row)); }));
    }
    if (!relief_.indoors) slopes.add_upper();
    const std::vector<Corner> plain = std::move(relief_.corners);
    relief_.corners = {};
    for (Relief::Part& part : relief_.parts) {
        const uint32_t from = part.first, first = static_cast<uint32_t>(corner_count() / 4);
        std::vector<Corner> own(plain.data() + from * 4, plain.data() + (from + part.count) * 4);
        if (part.pass == Relief::kLower || part.pass == Relief::kUpper) raise(own, 0, own, storey_of(part.pass));
        for (size_t corner = 0; corner < own.size(); corner += 4) add_quad(&own[corner], storey_of(part.pass));
        part.first = first;
        part.count = static_cast<uint32_t>(corner_count() / 4) - first;
    }
}

void ReliefBuilder::add_walls(Relief::Pass pass) {
    if (relief_.closed && pass != Relief::kLower && pass != Relief::kUpper) return;  // They only have floors.
    const Walls& walls = *relief_.walls;
    // Past the cliffs of a meadow another room begins.
    const auto is_past = [&](int column, int row) { return relief_.meadow &&
                                                   (given_.cell(column, row) & (kCellInner | kCellBed)) == kCellBed; };
    const auto is_way = [&](int column, int row) { return walls.tile(column, row).way == Walls::kOutside; };
    const auto is_inner = [&](int column, int row) { return (closed_.cell(column, row) & kCellInner) != 0; };
    const auto over = [&](uint16_t bit) { return mark([&](int column, int row) { return is_inner(column, row) &&
                                                                                (given_.cell(column, row) & bit); }); };
    switch (pass) {
        case Relief::kUpperRim:
            if (relief_.tall) break;
            begin_pass(pass, mark([&](int column, int row) {
                return !is_inner(column, row) && !is_way(column, row) && (closed_.cell(column, row) & (kCellWall | kCellCover)) &&
                    !is_past(column, row);
            }), {});
            break;
        case Relief::kLower:
            if (relief_.tall || relief_.below) begin_pass(pass, mark(is_inner), {});
            break;
        case Relief::kBetween:
            if (relief_.tall) begin_pass(pass, mark(is_inner), {});
            break;
        case Relief::kRoof:
            begin_pass(pass, mark([&](int column, int row) { return column >= kRim && column < given_.width - kRim && !is_past(column, row);
                                                            }), over(kCellAbove));
            break;
        case Relief::kWays: begin_pass(pass, mark(is_way), {}); break;
        default: begin_pass(pass, mark(is_inner), over(kCellHigher)); break;
    }
}

void ReliefBuilder::begin_pass(Relief::Pass pass, Tiles only, Tiles over) {
    rows_ = std::make_unique<Rows>();
    Rows& rows = *rows_;
    rows.pass = pass;
    rows.only = std::move(only);
    rows.over = std::move(over);
#if defined(__3DS__)
    rows.use_chunks = !AllAround::is_on();
#endif
    rows.own = std::make_unique<WallFaces>(*relief_.walls, courses_.get(), drawing_.get(), given_.wall_kind, rows.under, rows.level, rows.steep);
    if (in_stone_) rows.own->stand_in_stone();
    // The walls around the lower floor lie below the edge of the upper one where that has its turn.
    std::vector<Corner>& low = pass == Relief::kUpper ? rows.under : rows.steep;
    if (relief_.below) rows.lower = std::make_unique<WallFaces>(*relief_.below, courses_.get(), drawing_.get(), given_.wall_kind, low, rows.level, low);
}

// Some rows of it. False if none was left.
bool ReliefBuilder::add_rows() {
    constexpr int kAtOnce = 12;
    Rows& rows = *rows_;
    if (rows.row >= given_.height) return false;
    WallFaces &own = *rows.own, *const lower = rows.lower.get();
    for (const int last = std::min(rows.row + kAtOnce, given_.height); rows.row < last; rows.row++) {
        const int row = rows.row;
        const size_t first = rows.level.size();
        switch (rows.pass) {
            case Relief::kLowerRim: break;
            case Relief::kLower: (lower ? *lower : own).add_row(row, WallFaces::kLowerPart, rows.only); break;
            case Relief::kUpperRim: own.add_row(row, WallFaces::kPlain, rows.only); break;
            case Relief::kUpper:
                // The frames of doors below come with the pictures of the upper floor.
                if (lower) lower->add_row(row, WallFaces::kBetween, rows.only);
                // What stands on this floor hides the tops of low walls around the lower one.
                if (lower) lower->add_row(row, WallFaces::kTops, rows.only);
                own.add_row(row, WallFaces::kPlain, rows.only);
                break;
            case Relief::kBetween: own.add_row(row, WallFaces::kBetween, rows.only); break;
            case Relief::kHigher: own.add_row(row, WallFaces::kOver, rows.over); break;
            case Relief::kRoof:
                own.add_row(row, WallFaces::kOver, rows.over);
                own.add_row(row, WallFaces::kTops, rows.only);
                break;
            case Relief::kWays: own.add_row(row, WallFaces::kWays, rows.only); break;
        }
        if (rows.pass == Relief::kLower || rows.pass == Relief::kUpper) raise(rows.level, first, rows.steep, storey_of(rows.pass));
        if ((row + 1) % WallFaces::kPartRows != 0 && row + 1 != given_.height) continue;
        if (rows.pass == Relief::kLower && lower && courses_ && courses_->has(CellGrid::kLower)) lay_lava_banks(*courses_, given_, row / WallFaces::kPartRows * WallFaces::kPartRows, row + 1, rows.steep);
#if defined(__3DS__)
        if (rows.use_chunks) {
            const bool do_run_out = given_.is_seen_beside && (rows.pass == Relief::kWays || (relief_.indoors && !relief_.meadow));
            const auto flush = [&](std::vector<Corner>& src, Relief::CornerChunks& dst) {
                if (do_run_out) run_out(src);
                if (!src.empty()) dst.append(src.data(), src.size());
                src.clear();
            };
            flush(rows.under, rows.under_chunks);
            flush(rows.level, rows.level_chunks);
            flush(rows.steep, rows.steep_chunks);
            rows.ends.push_back({rows.under_chunks.size(), rows.level_chunks.size(), rows.steep_chunks.size()});
        } else {
            rows.ends.push_back({rows.under.size(), rows.level.size(), rows.steep.size()});
        }
#else
        rows.ends.push_back({rows.under.size(), rows.level.size(), rows.steep.size()});
#endif
    }
    return true;
}

void ReliefBuilder::end_pass() {
    constexpr int kPartRows = WallFaces::kPartRows;
    Rows& rows = *rows_;
    const bool are_ways = rows.pass == Relief::kWays;
#if defined(__3DS__)
    if (rows.use_chunks) {
        std::vector<Corner>().swap(rows.under);
        std::vector<Corner>().swap(rows.level);
        std::vector<Corner>().swap(rows.steep);
        const bool has_feet = relief_.tall && rows.pass > Relief::kUpper;
        const auto is_foot = [&](const Corner* quad) { return has_feet && std::any_of(quad, quad + 4, [](const Corner& corner) { return corner.z < -0.01f; }); };
        const auto add_chunk_layer = [&](Relief::Layer layer, Relief::CornerChunks& chunks, size_t Rows::End::*end, bool release_as_read) {
            size_t corner = 0, released = 0;
            for (size_t i = 0; i < rows.ends.size(); i++) {
                const size_t begin = corner;
                const float top = relief_.y + static_cast<float>(i) * kPartRows * kTile;
                const float bottom = std::min(top + kPartRows * kTile, relief_.y + static_cast<float>(given_.height * kTile));
                for (int side = 0; side < (are_ways ? Relief::kSides : 1); side++) {
                    const uint32_t first = static_cast<uint32_t>(corner_count() / 4);
                    for (corner = begin; corner < rows.ends[i].*end; corner += 4) {
                        const Corner* const quad = chunks.quad_at(corner);
                        if (layer >= Relief::kFoot && is_foot(quad) != (layer == Relief::kFoot)) continue;
                        if (!are_ways || side_of(quad) == side) add_quad(quad, storey_of(rows.pass));
                    }
                    const uint32_t count = static_cast<uint32_t>(corner_count() / 4) - first;
                    if (count > 0) relief_.parts.push_back({rows.pass, layer, first, count, top, bottom, static_cast<Relief::Side>(side)});
                }
                if (release_as_read) {
                    const size_t done_blocks = corner / Relief::CornerChunks::kChunk;
                    while (released < done_blocks) chunks.chunks[released++].reset();
                }
            }
            if (release_as_read) chunks.clear();
        };
        add_chunk_layer(Relief::kUnder, rows.under_chunks, &Rows::End::under, true);
        add_chunk_layer(Relief::kLevel, rows.level_chunks, &Rows::End::level, true);
        if (has_feet) add_chunk_layer(Relief::kFoot, rows.steep_chunks, &Rows::End::steep, false);
        add_chunk_layer(Relief::kSteep, rows.steep_chunks, &Rows::End::steep, true);
        rows_.reset();
        return;
    }
#endif
    for (std::vector<Corner>* const corners : {&rows.under, &rows.level, &rows.steep}) {
        // On the last floor a wall, too, goes on beyond its room: that between the two. Cliffs lead into the land around them.
        if (given_.is_seen_beside && (are_ways || (relief_.indoors && !relief_.meadow))) run_out(*corners);
    }
    if (AllAround::is_on() && relief_.meadow && !doors_.empty()) {
        const std::vector<Corner> whole = std::move(rows.steep);
        rows.steep.clear();
        size_t corner = 0;
        for (Rows::End& end : rows.ends) {
            for (; corner < end.steep; corner += 4) ClosedWalls::open_cliffs(*relief_.walls, doors_, &whole[corner], rows.steep);
            end.steep = rows.steep.size();
        }
    }
    // What stands on the lower floor has the light of that one. Low walls come with its pictures only beside a high one, and elsewhere with the roof: one wall
    // would have two lights. So would the walls between the ways.
    const bool has_feet = relief_.tall && rows.pass > Relief::kUpper;
    const auto is_foot = [&](const Corner* quad) { return has_feet && std::any_of(quad, quad + 4, [](const Corner& corner) { return corner.z < -0.01f; }); };
    const auto add_layer = [&](Relief::Layer layer, const std::vector<Corner>& corners, size_t Rows::End::*end) {
        size_t corner = 0;
        for (size_t i = 0; i < rows.ends.size(); i++) {
            const size_t begin = corner;
            const float top = relief_.y + static_cast<float>(i) * kPartRows * kTile;
            const float bottom = std::min(top + kPartRows * kTile, relief_.y + static_cast<float>(given_.height * kTile));
            for (int side = 0; side < (are_ways ? Relief::kSides : 1); side++) {
                const uint32_t first = static_cast<uint32_t>(corner_count() / 4);
                for (corner = begin; corner < rows.ends[i].*end; corner += 4) {
                    if (layer >= Relief::kFoot && is_foot(&corners[corner]) != (layer == Relief::kFoot)) continue;
                    if (!are_ways || side_of(&corners[corner]) == side) add_quad(&corners[corner], storey_of(rows.pass));
                }
                const uint32_t count = static_cast<uint32_t>(corner_count() / 4) - first;
                if (count > 0) relief_.parts.push_back({rows.pass, layer, first, count, top, bottom, static_cast<Relief::Side>(side)});
            }
        }
    };
    add_layer(Relief::kUnder, rows.under, &Rows::End::under);
    std::vector<Corner>().swap(rows.under);
    add_layer(Relief::kLevel, rows.level, &Rows::End::level);
    std::vector<Corner>().swap(rows.level);
    if (has_feet) add_layer(Relief::kFoot, rows.steep, &Rows::End::steep);
    add_layer(Relief::kSteep, rows.steep, &Rows::End::steep);
    rows_.reset();
}

// Its walls, all around every floor, and of cliffs what looks to the north
void ReliefBuilder::close() {
    std::vector<Corner> corners;
    std::vector<ClosedWalls::Face> faces;
    const float top = relief_.y, bottom = relief_.y + static_cast<float>(given_.height * kTile);
    for (const Relief::Pass pass : {Relief::kLower, Relief::kUpper}) {
        const CellGrid::Storey storey = storey_of(pass);
        corners.clear();
        faces.clear();
        for (const Walls* const walls : {relief_.below.get(), relief_.walls.get()}) {
            if (walls) ClosedWalls(*walls, courses_.get(), drawing_.get(), doors_, given_.over).add(storey, corners, faces);
        }
        if (relief_.meadow && !faces.empty()) faces.resize(1);  // From behind one sees those of a cliff as well.
        for (size_t face = 0; face < faces.size(); face++) {
            const uint32_t first = static_cast<uint32_t>(corner_count() / 4);
            const size_t end = face + 1 < faces.size() ? faces[face + 1].first : corners.size();
            for (size_t corner = faces[face].first; corner < end; corner += 4) add_quad(&corners[corner], storey);
            const uint32_t count = static_cast<uint32_t>(corner_count() / 4) - first;
            if (count == 0) continue;
            Relief::Part part{pass, Relief::kSteep, first, count, top, bottom};
            if (!relief_.meadow) part.across = faces[face].across, part.down = faces[face].down, part.line = static_cast<float>(faces[face].line), part.above = faces[face].above, part.cap = faces[face].cap;
            relief_.parts.push_back(part);
        }
    }
    if (!relief_.meadow) return;
    close_ends();
    add_ground_below();
}

// Every room breaks the stones of its cliffs by itself, so at its edge one of them stands up to three pixels before that of the next room. Its end is
// closed, or whoever looks along both sees through that gap into the rock.
void ReliefBuilder::close_ends() {
    constexpr float kDeep = 6, kOn = 0.05f;  // pixels into the rock, and from the edge
    const float rim = kRim * kTile, left = relief_.x + rim, top = relief_.y + rim, right = relief_.x + static_cast<float>(given_.width * kTile) - rim,
                bottom = relief_.y + static_cast<float>(given_.height * kTile) - rim;
    const size_t parts = relief_.parts.size();
    for (size_t part = 0; part < parts; part++) {
        const Relief::Part from = relief_.parts[part];
        if (from.layer != Relief::kSteep || from.pass == Relief::kWays) continue;
        const uint32_t first = static_cast<uint32_t>(corner_count() / 4);
        for (size_t quad = from.first * size_t{4}; quad < (from.first + from.count) * size_t{4}; quad += 4) {
            for (size_t side = 0; side < 4; side++) {
                Corner ends[4];
#if defined(__3DS__)
                ends[0] = ends[3] = corners_[quad + side];
                ends[1] = ends[2] = corners_[quad + (side + 1) % 4];
#else
                ends[0] = ends[3] = relief_.corners[quad + side];
                ends[1] = ends[2] = relief_.corners[quad + (side + 1) % 4];
#endif
                if (std::fabs(ends[0].z - ends[1].z) < kOn) continue;
                const auto lies_on = [&](float Corner::*across, float edge) { return std::fabs(ends[0].*across - edge) < kOn && std::fabs(ends[1].*across - edge) < kOn; };
                const bool is_aside = lies_on(&Corner::x, left) || lies_on(&Corner::x, right);
                if (!is_aside && !lies_on(&Corner::y, top) && !lies_on(&Corner::y, bottom)) continue;
                const bool is_far = is_aside ? ends[0].x > (left + right) / 2 : ends[0].y > (top + bottom) / 2;
                // The rock is where no floor is. A cliff leans back, and it may be thin.
                const auto is_rock = [&](float further) {
                    const float inside = is_far ? -1.0f : 1.0f, x = (ends[0].x + ends[1].x) / 2 + (is_aside ? inside : further), y = (ends[0].y + ends[1].y) / 2 + (is_aside ? further : inside);
                    return relief_.walls->kind(static_cast<int>((x - relief_.x) / kTile), static_cast<int>((y - relief_.y) / kTile)) != Walls::kOpen;
                };
                float deep = 0;
                for (float away = 4; away <= 12 && deep == 0; away += 4) {
                    if (is_rock(away) != is_rock(-away)) deep = is_rock(away) ? kDeep : -kDeep;
                }
                if (deep == 0) continue;
                for (Corner* const end : {&ends[2], &ends[3]}) (is_aside ? end->y : end->x) += deep;
#if defined(__3DS__)
                corners_.append(ends, 4);
#else
                relief_.corners.insert(relief_.corners.end(), ends, ends + 4);
#endif
            }
        }
        const uint32_t count = static_cast<uint32_t>(corner_count() / 4) - first;
        if (count > 0) relief_.parts.push_back({from.pass, Relief::kSteep, first, count, from.top, from.bottom});
    }
}

// Below its cliffs the ground goes on as it is beside them: an eye that is in one of them sees him through that (Scene::put_cut).
void ReliefBuilder::add_ground_below() {
    constexpr double kFurthest = 96;        // pixels
    constexpr float kFurther = 3, kLower = 0.6f;  // The lowest stones stand a little beyond their tile: it reaches below the floor there.
    constexpr uint32_t kDim = 0xff608080u;  // It lies level, and not much light comes there from above.
    const Walls& walls = *relief_.walls;
    const uint32_t first = static_cast<uint32_t>(corner_count() / 4);
    for (int row = 0; row < walls.height(); row++) {
        for (int column = 0; column < walls.width(); column++) {
            const double left = walls.x() + column * kTile, top = walls.y() + row * kTile, x = left + kTile / 2.0, y = top + kTile / 2.0;
            Walls::Place foot;
            if (walls.kind(column, row) == Walls::kOpen || !walls.find_foot(x, y, foot)) continue;
            const double across = foot.x - x, down = foot.y - y, far = std::hypot(across, down);
            if (far > kFurthest || far < 0.01) continue;
            // It has the picture of the nearest floor, and not that of its edge if that is wide enough.
            int from_column = 0, from_row = 0;
            for (const double further : {1.5, 0.5}) {
                from_column = static_cast<int>(std::floor((foot.x + across / far * kTile * further - walls.x()) / kTile));
                from_row = static_cast<int>(std::floor((foot.y + down / far * kTile * further - walls.y()) / kTile));
                if (walls.kind(from_column, from_row) == Walls::kOpen) break;
            }
            const double u = walls.x() + from_column * kTile, v = walls.y() + from_row * kTile;
            Corner quad[4];
            for (int i = 0; i < 4; i++) {
                const int right = (i == 0 || i == 3) * kTile, below = i / 2 * kTile, aside = right ? 1 : -1, ahead = below ? 1 : -1;
                const auto more = [&](int across_by, int down_by) {
                    return walls.has(column + across_by, row + down_by) && walls.kind(column + across_by, row + down_by) == Walls::kOpen ? kFurther : 0.0f;
                };
                quad[i] = {static_cast<float>(left + right) + static_cast<float>(aside) * more(aside, 0), static_cast<float>(top + below) + static_cast<float>(ahead) * more(0, ahead),
                           static_cast<float>(walls.base()) - kLower, kDim, static_cast<float>(u + right), static_cast<float>(v + below)};
            }
            add_quad(quad, walls.is_lower() ? CellGrid::kLower : CellGrid::kUpper);
        }
    }
    const uint32_t count = static_cast<uint32_t>(corner_count() / 4) - first;
    if (count > 0) relief_.parts.push_back({walls.is_lower() ? Relief::kLower : Relief::kUpper, Relief::kLevel, first, count, relief_.y, relief_.y + static_cast<float>(given_.height * kTile)});
}

// The side of the room to which a way leads, by one of its faces.
Relief::Side ReliefBuilder::side_of(const Corner* quad) const {
    const float x = (quad[0].x + quad[2].x) / 2 - relief_.x, y = (quad[0].y + quad[2].y) / 2 - relief_.y;
    const float away[] = {y, x, static_cast<float>(given_.width * kTile) - x, static_cast<float>(given_.height * kTile) - y};
    return static_cast<Relief::Side>(std::min_element(std::begin(away), std::end(away)) - std::begin(away));
}

// Where a window shows the ends of what goes on beyond a room they lie in the dark: over the last tile but one the light goes, and over the last one it
// dissolves.
void ReliefBuilder::run_out(std::vector<Corner>& corners) const {
    // Alpha is how much of all light is there, and up to 0.35 also how much of the way. With as much of it as the pale edge of a top has, and so little
    // light from above, that edge is no paler than the top (kTop in relief_shaders.h).
    constexpr float kEdge = 0.46f, kDim = 0.28f;
    const float right = relief_.x + static_cast<float>(given_.width * kTile), bottom = relief_.y + static_cast<float>(given_.height * kTile);
    for (Corner& corner : corners) {
        const float left_over = std::min({corner.x - relief_.x, right - corner.x, corner.y - relief_.y, bottom - corner.y}) / kTile;  // tiles
        if (left_over >= 2) continue;
        const float lit = std::clamp(left_over - 1, 0.0f, 1.0f), there = std::clamp(left_over, 0.0f, 1.0f);
        const auto fades = [&](int shift, float to, float then) {
            const float own = static_cast<float>(corner.colour >> shift & 0xff), low = std::min(own, to * 255);
            return static_cast<uint32_t>(std::lrint((low + (own - low) * lit) * then)) << shift;
        };
        corner.colour = (corner.colour & 0xffff) | fades(16, kDim, 1) | fades(24, kEdge, there);
    }
}

// --- What lies on the floors -----------------------------------------------------------------------------------------

// Lays the last ones of a row of level quads as high as the sand and the carpets there (ground_form.h). They are cut where tiles meet. What
// rises before a wall comes after that in `steep`, or it would be hidden behind it.
void ReliefBuilder::raise(std::vector<Corner>& level, size_t first, std::vector<Corner>& steep, CellGrid::Storey storey) const {
    const GroundForm& form = relief_.forms[storey != CellGrid::kLower];
    if (form.empty()) return;
    constexpr float kLeans = 0.1f, kHeap = 2;  // pixels. What rises further before a wall leans on it, or is a heap there
    constexpr int kPieces = 4;                 // of a tile, across and down
    constexpr float kLevelNormal = 128;
    const float left = relief_.x + kRim * kTile, top = relief_.y + kRim * kTile, floor = storey == CellGrid::kLower ? kLowerFloor : 0;
    const auto is_wall = [&](int column, int row) {
        const unsigned cell = given_.cell(std::clamp(column + kRim, 0, given_.width - 1), std::clamp(row + kRim, 0, given_.height - 1));
        return (cell & (kCellWall | (storey == CellGrid::kLower ? kCellUnder : 0))) != 0;
    };
    // Of a tile: 0 for one that lies flat, 1 for one under a carpet and 2 for sand
    const auto sort_at = [&](int column, int row) {
        if (form.is_cloth(column, row)) return 1;
        if (is_wall(column, row)) return 0;
        for (int i = 0; i < 4; i++) {
            if (form.height(column + i % 2, row + i / 2) != 0) return 2;
        }
        return 0;
    };
    // Whether sand lies against a wall there, where one sees its outline
    const auto is_heap = [&](int column, int row) {
        if (!leans_ || sort_at(column, row) != 2 || !(is_wall(column, row - 1) || is_wall(column - 1, row) || is_wall(column + 1, row))) return false;
        return std::max({form.height(column, row), form.height(column + 1, row), form.height(column, row + 1), form.height(column + 1, row + 1)}) > kHeap;
    };
    const std::vector<Corner> flat(level.begin() + static_cast<ptrdiff_t>(first), level.end());
    level.resize(first);
    std::vector<Corner> late, blades;
    const auto byte = [](float part) { return static_cast<uint32_t>(std::lrint(kLevelNormal + 127 * part)); };
    for (size_t at = 0; at < flat.size(); at += 4) {
        // The upper right corner, the upper left, the lower left and the lower right
        const Corner* const quad = &flat[at];
        const bool is_level = quad[0].z == floor && quad[1].z == floor && quad[2].z == floor && quad[3].z == floor && quad[1].x == quad[2].x && quad[0].x == quad[3].x;
        const float west = quad[1].x, east = quad[0].x, north = quad[1].y, south = quad[2].y;
        const int row = static_cast<int>(std::floor(((north + south) / 2 - top) / kTile));
        if (!is_level || south - north > kTile + 0.01f || south <= north || east <= west) {
            level.insert(level.end(), quad, quad + 4);
            continue;
        }
        if (!form.land.empty()) {
            for (int column = static_cast<int>(std::floor((west - left) / kTile + 0.001f)); left + static_cast<float>(column * kTile) < east - 0.01f; column++) add_land(form.land, quad, left, top, column, row, level);
            continue;
        }
        const auto sort_of = [&](int column) { return sort_at(column, row); };
        const auto between = [&](const Corner& from, const Corner& to, float x) {
            const float part = (x - from.x) / (to.x - from.x);
            Corner corner = part < 0.5f ? from : to;
            corner.x = x;
            corner.u = from.u + (to.u - from.u) * part;
            corner.v = from.v + (to.v - from.v) * part;
            return corner;
        };
        const auto lift = [&](Corner corner, int sort, float high) {
            if (sort == 1) corner.z += GroundForm::kCloth;
            if (sort < 2) return corner;
            const float across = corner.x - left, down = corner.y - top;
            corner.z += high;
            const float slope_x = (form.height_at(across - kTile, down) - form.height_at(across + kTile, down)) / (2 * kTile);
            const float slope_y = (form.height_at(across, down - kTile) - form.height_at(across, down + kTile)) / (2 * kTile);
            const float length = std::sqrt(slope_x * slope_x + slope_y * slope_y + 1);
            corner.colour = (corner.colour & 0xffff0000) | byte(slope_x / length) | byte(slope_y / length) << 8;
            return corner;
        };
        const auto lay = [&](float x, bool lower, int sort) {
            const Corner corner = lower ? between(quad[2], quad[3], x) : between(quad[1], quad[0], x);
            return lift(corner, sort, sort < 2 ? 0 : form.height_at(corner.x - left, corner.y - top));
        };
        // A heap in small pieces. Beside a tile that is laid whole its edge is as straight as that.
        const auto heap = [&](std::vector<Corner>& into, int column, float from, float to) {
            const auto high_at = [&](float across, float down) {
                const auto is_straight = [&](float edge, int beside, int behind) { return std::fabs(edge) < 0.01f && !is_wall(beside, behind) && !is_heap(beside, behind); };
                const float x = across - static_cast<float>(column * kTile), y = down - static_cast<float>(row * kTile);
                const bool straight = is_straight(x, column - 1, row) || is_straight(x - kTile, column + 1, row) || is_straight(y, column, row - 1) || is_straight(y - kTile, column, row + 1);
                return straight ? form.height_at(across, down) : form.round_at(across, down);
            };
            const auto corner_at = [&](int across, int down) {
                const float x = from + (to - from) * static_cast<float>(across) / kPieces, part = static_cast<float>(down) / kPieces;
                const Corner upper = between(quad[1], quad[0], x), lower = between(quad[2], quad[3], x);
                Corner corner = upper;
                corner.y = upper.y + (lower.y - upper.y) * part;
                corner.v = upper.v + (lower.v - upper.v) * part;
                corner.u = upper.u + (lower.u - upper.u) * part;
                return lift(corner, 2, high_at(corner.x - left, corner.y - top));
            };
            for (int i = 0; i < kPieces * kPieces; i++) {
                const int across = i % kPieces, down = i / kPieces;
                const Corner corners[] = {corner_at(across + 1, down), corner_at(across, down), corner_at(across, down + 1), corner_at(across + 1, down + 1)};
                into.insert(into.end(), corners, corners + 4);
            }
        };
        for (int column = static_cast<int>(std::floor((west - left) / kTile + 0.001f)); left + static_cast<float>(column * kTile) < east - 0.01f; column++) {
            if (form.has_spikes(column, row)) add_blades(quad[1], left + static_cast<float>(column * kTile), top + static_cast<float>(row * kTile), blades);
        }
        for (float from = west; from < east;) {
            const int column = static_cast<int>(std::floor((from - left) / kTile + 0.001f)), sort = sort_of(column);
            int end = column + 1;
            while (sort < 2 && left + static_cast<float>(end * kTile) < east && sort_of(end) == sort) end++;
            const float to = std::min(left + static_cast<float>(end * kTile), east);
            const Corner corners[] = {lay(to, false, sort), lay(from, false, sort), lay(from, true, sort), lay(to, true, sort)};
            const float highest = std::max({corners[0].z, corners[1].z, corners[2].z, corners[3].z}) - quad[0].z;
            std::vector<Corner>& into = leans_ && sort == 2 && is_wall(column, row - 1) && highest > kLeans ? late : level;
            if (sort == 2 && is_heap(column, row)) heap(into, column, from, to);
            else into.insert(into.end(), corners, corners + 4);
            if (sort == 1) {
                // Its sides, as far as one sees them: only an eye that goes around sees the one in the north. They show the last thread of its picture.
                constexpr float kThread = 0.7f;
                const auto add_side = [&](Corner upper_right, Corner upper_left, float normal_x, float normal_y) {
                    Corner side[] = {upper_right, upper_left, upper_left, upper_right};
                    for (Corner& corner : side) {
                        corner.u -= normal_x * kThread, corner.v -= normal_y * kThread;
                        corner.colour = (corner.colour & 0xffff0000) | byte(normal_x * 0.75f) | byte(normal_y * 0.75f) << 8;
                    }
                    side[2].z -= GroundForm::kCloth, side[3].z -= GroundForm::kCloth;
                    level.insert(level.end(), side, side + 4);
                };
                if (!form.is_cloth(column - 1, row)) add_side(corners[2], corners[1], -1, 0);
                if (!form.is_cloth(end, row)) add_side(corners[0], corners[3], 1, 0);
                for (const bool is_lower : {true, false}) {
                    const int beside = is_lower ? row + 1 : row - 1;
                    for (int next = column; next < end && (is_lower || AllAround::is_on()); next++) {
                        if (form.is_cloth(next, beside)) continue;
                        int last = next + 1;
                        while (last < end && !form.is_cloth(last, beside)) last++;
                        const float begins = std::max(left + static_cast<float>(next * kTile), from), ends = std::min(left + static_cast<float>(last * kTile), to);
                        if (is_lower) add_side(lay(ends, true, 1), lay(begins, true, 1), 0, 1);
                        else add_side(lay(begins, false, 1), lay(ends, false, 1), 0, -1);
                        next = last;
                    }
                }
            }
            from = to;
        }
    }
    level.insert(level.end(), blades.begin(), blades.end());
    steep.insert(steep.end(), late.begin(), late.end());
}

// One tile of the forest's ground. A quad of the floor there says all the rest.
void ReliefBuilder::add_land(const GroundForm::Land& land, const Corner* quad, float left, float top, int column, int row, std::vector<Corner>& to) {
    using Land = GroundForm::Land;
    constexpr int kPieces = kTile / Land::kStep;  // across and down
    constexpr float kSteeper = 1.6f;              // than it is: so it looks in the light,
    constexpr float kSteepest = 0.30f;            // and no more than what the shaders still take for a level floor
    const int first_column = column * kPieces, first_row = row * kPieces;
    const Land::Edge edge = land.edge(column, row);
    bool is_plain = !edge.is_here();
    for (int i = 0; i < (kPieces + 1) * (kPieces + 1); i++) is_plain = is_plain && land.point(first_column + i % (kPieces + 1), first_row + i / (kPieces + 1)).is_plain();
    const auto byte = [](float part) { return static_cast<uint32_t>(std::lrint(128 + 127 * part)); };
    const auto corner_at = [&](int across, int down) {
        const int at_column = first_column + across, at_row = first_row + down;
        const Land::Point& here = land.point(at_column, at_row);
        Corner corner = quad[1];
        corner.x = corner.u = left + static_cast<float>(at_column * Land::kStep);
        corner.y = corner.v = top + static_cast<float>(at_row * Land::kStep);
        corner.z += here.high;
        float slope_x = (land.point(at_column - 1, at_row).high - land.point(at_column + 1, at_row).high) * kSteeper / (2 * Land::kStep);
        float slope_y = (land.point(at_column, at_row - 1).high - land.point(at_column, at_row + 1).high) * kSteeper / (2 * Land::kStep);
        const float less = std::min(kSteepest / std::max(std::hypot(slope_x, slope_y), 0.01f), 1.0f);
        slope_x *= less;
        slope_y *= less;
        const float length = std::sqrt(slope_x * slope_x + slope_y * slope_y + 1);
        const uint32_t open = static_cast<uint32_t>(std::lrint(static_cast<float>(corner.colour >> 16 & 255) * here.open));
        corner.colour = (corner.colour & 0xff000000) | open << 16 | byte(slope_x / length) | byte(slope_y / length) << 8;
        if (!edge.is_here()) return corner;
        corner.u += Relief::kTrodden + Relief::kBeside * static_cast<float>(edge.number());
        const uint32_t far = static_cast<uint32_t>(std::lrint((std::clamp(here.lawn / Relief::kEdge, -1.0f, 1.0f) + 1) * 127.5f));
        corner.colour = (corner.colour & 0x00ffffff) | far << 24;
        return corner;
    };
    const int pieces = is_plain ? 1 : kPieces, size = kPieces / pieces;
    for (int i = 0; i < pieces * pieces; i++) {
        const int across = i % pieces * size, down = i / pieces * size;
        const Corner corners[] = {corner_at(across + size, down), corner_at(across, down), corner_at(across, down + size), corner_at(across + size, down + size)};
        to.insert(to.end(), corners, corners + 4);
    }
}

// The two blades of a tile with its corner there, each on one quad that turns to us. `floor` is a corner of the floor around them.
void ReliefBuilder::add_blades(const Corner& floor, float left, float top, std::vector<Corner>& to) {
    constexpr uint32_t kFacing = 0xff0000 | 233 << 8 | 128;  // between up and the front
    // Its upper right corner, the upper left, the lower left and the lower right
    constexpr struct {
        float side, up;
    } kCorners[] = {{1, 1}, {-1, 1}, {-1, 0}, {1, 0}};
    for (const GroundForm::Blade& blade : GroundForm::kBlades) {
        Corner corner = floor;
        corner.u = left + blade.across;
        corner.v = top + static_cast<float>(blade.row()) + 0.5f + static_cast<float>(Matter::kBlade) * Relief::kMatter;
        corner.y = top + blade.down;
        for (const auto& [side, up] : kCorners) {
            corner.x = corner.u + side * GroundForm::kBladeHalf;
            corner.z = floor.z + up * GroundForm::kBladeQuad;
            corner.colour = kFacing | (up > 0 ? 0xff000000 : 0);
            to.push_back(corner);
        }
    }
}

// --- What they are made of -------------------------------------------------------------------------------------------

// Whose pictures a pass shows.
CellGrid::Storey ReliefBuilder::storey_of(Relief::Pass pass) {
    return pass <= Relief::kLower ? CellGrid::kLower : pass <= Relief::kBetween ? CellGrid::kUpper : CellGrid::kTops;
}

uint8_t ReliefBuilder::matter_at(CellGrid::Storey storey, double x, double y) const {
    const int column = std::clamp(static_cast<int>((x - given_.x) / kTile), 0, given_.width - 1);
    const int row = std::clamp(static_cast<int>((y - given_.y) / kTile), 0, given_.height - 1);
    const int inner_x = column - kRim, inner_y = row - kRim, columns = given_.width - 2 * kRim, rows = given_.height - 2 * kRim;
    const Tiles* const ground = storey == CellGrid::kLower ? &ground_[0] : storey == CellGrid::kUpper ? &ground_[1] : nullptr;
    if (ground && !ground->empty() && inner_x >= 0 && inner_y >= 0 && inner_x < columns && inner_y < rows && (*ground)[static_cast<size_t>(inner_y * columns + inner_x)]) return Matter::kGround;
    return given_.matters[given_.cells.size() * storey + given_.at(column, row)];
}

// The picture of a face says what it is made of. Floors, which are as long as a row, are cut where that changes.
void ReliefBuilder::add_quad(const Corner* quad, CellGrid::Storey storey) {
    const auto add = [&](Corner corner, uint8_t matter) {
        corner.v += static_cast<float>(matter) * Relief::kMatter;
#if defined(__3DS__)
        corners_.push_back(corner);
#else
        relief_.corners.push_back(corner);
#endif
    };
    if (quad[0].v >= Relief::kMatter) {  // a blade, which is of steel on any floor
#if defined(__3DS__)
        corners_.append(quad, 4);
#else
        relief_.corners.insert(relief_.corners.end(), quad, quad + 4);
#endif
        return;
    }
    const auto [left, right] = std::minmax({quad[0].u, quad[1].u, quad[2].u, quad[3].u});
    if (left > Relief::kTrodden - Relief::kMatter) {
        // The shader knows which part of it is grass.
        const double way = std::fmod((left + right) / 2.0, Relief::kBeside), down = (quad[0].v + quad[1].v + quad[2].v + quad[3].v) / 4.0;
        for (int i = 0; i < 4; i++) add(quad[i], matter_at(storey, way, down));
        return;
    }
    const double middle = (quad[0].v + quad[1].v + quad[2].v + quad[3].v) / 4.0;
    if (given_.matters.empty() || left >= WallFaces::kRoof) {
        // The colour of a stone is that of a pixel in the drawing.
        const float from = std::fmod(left, WallFaces::kPit);
        const bool drawn = left >= WallCourses::kPlain && from < WallFaces::kRoof;
        const bool is_beam = drawing_ && middle >= WallStones::kLedge;
        const uint8_t matter = drawn && !given_.matters.empty() ? matter_at(storey, from, middle) : is_beam ? uint8_t{Matter::kPlaster} : roof_;
        for (int i = 0; i < 4; i++) add(quad[i], matter);
        return;
    }
    // On a wall at the side the picture lies turned.
    const bool is_floor = quad[0].u - quad[1].u > (right - left) / 2 && quad[3].u - quad[2].u > (right - left) / 2;
    if (right - left <= kTile + 1 || !is_floor) {
        const uint8_t matter = matter_at(storey, (left + right) / 2.0, middle);
        for (int i = 0; i < 4; i++) add(quad[i], matter);
        return;
    }
    // Its corners are the upper right one, the upper left, the lower left and the lower right.
    const auto between = [&](const Corner& from, const Corner& to, float u) {
        const float part = (u - from.u) / (to.u - from.u);
        Corner corner = part < 0.5f ? from : to;
        corner.x = from.x + (to.x - from.x) * part;
        corner.y = from.y + (to.y - from.y) * part;
        corner.z = from.z + (to.z - from.z) * part;
        corner.u = u;
        corner.v = from.v + (to.v - from.v) * part;
        return corner;
    };
    for (float from = left; from < right;) {
        const uint8_t matter = matter_at(storey, from + 0.5, middle);
        float to = from;
        while (to < right && matter_at(storey, to + 0.5, middle) == matter) to = std::min((std::floor(to / kTile) + 1) * kTile, right);
        add(between(quad[1], quad[0], to), matter);
        add(between(quad[1], quad[0], from), matter);
        add(between(quad[2], quad[3], from), matter);
        add(between(quad[2], quad[3], to), matter);
        from = to;
    }
}

}  // namespace beyond
