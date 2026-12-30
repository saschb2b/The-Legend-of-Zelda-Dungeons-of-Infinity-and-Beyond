#include "view/closed_walls.h"

#include <algorithm>
#include <cmath>

#include "view/cut_faces.h"
#include "view/gate_arch.h"

namespace beyond {

namespace {
constexpr double kPast = 64;     // pixels. A stone at the end of a wall may reach that far over its last tile
constexpr double kBevel = 1.5;   // of the edge of an upper floor
constexpr double kLap = 1.5;     // so far below the ledge of a wall the next one begins that stands on it: its stones are not all as high
constexpr WallCourses::Way kWays[] = {WallCourses::kSouth, WallCourses::kNorth, WallCourses::kEast, WallCourses::kWest};

bool goes_across(WallCourses::Way way) { return way == WallCourses::kSouth || way == WallCourses::kNorth; }
// The way from the foot of a wall into it
int inward(WallCourses::Way way) { return way == WallCourses::kWest || way == WallCourses::kNorth ? 1 : -1; }
// Of the room: a wall that faces south is the northern one.
WallMark::Side side_of(WallCourses::Way way) {
    return way == WallCourses::kSouth ? WallMark::kNorth : way == WallCourses::kEast ? WallMark::kWest : way == WallCourses::kWest ? WallMark::kEast : WallMark::kSouth;
}
// Seen from the room, x and y grow to the right along two of the four.
uint32_t byte(double part) { return static_cast<uint32_t>(std::clamp(part, 0.0, 255.0) + 0.5); }
}  // namespace

ClosedWalls::ClosedWalls(const Walls& walls, const WallCourses* courses, const WallDrawing* drawing, const std::vector<Door>& doors, CellGrid::Over over)
    : walls_(walls), courses_(courses), drawing_(drawing), over_(over), storeys_(over == CellGrid::kStorey ? find_upper_runs(walls) : over == CellGrid::kRoof ? find_runs_around(walls) : std::vector<UpperStorey::Run>()), openings_(openings_of(walls, doors)) {
    for (const Way way : kWays) {
        // Of a cliff wall_faces.h has all the others.
        if (!walls.is_cliff() || way == WallCourses::kNorth) find(way);
    }
}

std::vector<ClosedWalls::Opening> ClosedWalls::openings_of(const Walls& walls, const std::vector<Door>& doors) {
    std::vector<Opening> openings;
    for (const Door& door : doors) {
        const bool is_ours = door.lower == walls.is_lower();
        if (!is_ours) continue;
        const Way way = door.across < 0 ? WallCourses::kEast : door.across > 0 ? WallCourses::kWest : door.down > 0 ? WallCourses::kNorth : WallCourses::kSouth;
        const double line = door.across < 0 ? door.x + Door::kDeep : door.across > 0 ? door.x : door.down > 0 ? door.y : door.y + Door::kDeep;
        const double start = door.across ? door.y : door.x;
        // Those below an upper floor are not as high as he is tall. There the wall is open up to that floor, behind the lintel, or he would go into the stones.
        const double high = walls.is_storey() ? walls.high() : kWallHeight * (1 - kRow / Door::kDeep);
        if (door.gate) {
            const double half = gate_cut(door.scale());
            openings.push_back({way, line, start + 16 - half, start + 16 + half, walls.base() + gate_high(door.scale()) + 2, door.lower});
        } else openings.push_back({way, line, start + kLeft, start + kRight, walls.base() + high, door.lower});
    }
    // Along a wall they are cut out one after the other.
    std::sort(openings.begin(), openings.end(), [](const Opening& one, const Opening& other) { return one.from < other.from; });
    return openings;
}

void ClosedWalls::open_gates(const StoreySite& site, const UpperStorey::Run& run, size_t first, std::vector<Corner>& to) {
    const auto along = run.side == WallFrame::kNorth ? &Corner::x : &Corner::y;
    for (const UpperStorey::Mark& mark : site.marks) {
        if (!mark.gate || mark.side != run.side || std::fabs(mark.across - run.at) > kTile) continue;
        const double left = mark.at - mark.gate / 2.0, right = mark.at + mark.gate / 2.0, high = kGateCornice * mark.gate / Door::kWide - 0.8;
        std::vector<Corner> cut;
        size_t kept = first;
        for (size_t i = first; i < to.size(); i += 4) {
            CutFace face = CutFace::of(&to[i]);
            const auto outside = [&](auto test) { return std::all_of(face.around, face.around + 4, test); };
            if (outside([&](const Corner& c) { return c.*along <= left; }) || outside([&](const Corner& c) { return c.*along >= right; }) ||
                outside([&](const Corner& c) { return c.z >= high; })) {
                for (int j = 0; j < 4; j++) to[kept++] = face.around[j];
                continue;
            }
            std::swap(face.around[2], face.around[3]);
            face.cut(along, left, false).add(cut);
            const CutFace rest = face.cut(along, left, true);
            rest.cut(along, right, false).cut(&Corner::z, high, true).add(cut);
            rest.cut(along, right, true).add(cut);
        }
        to.resize(kept);
        for (size_t i = 0; i < cut.size(); i += 4) std::swap(cut[i + 2], cut[i + 3]);
        to.insert(to.end(), cut.begin(), cut.end());
    }
}

void ClosedWalls::open_cliffs(const Walls& walls, const std::vector<Door>& doors, const Corner* quad, std::vector<Corner>& to) {
    constexpr double kBefore = 8, kBehind = 24;  // pixels: the stones of a cliff stand out of it, and it leans back
    CutFace rest = CutFace::of(quad);
    for (const Opening& opening : openings_of(walls, doors)) {
        const bool across = goes_across(opening.way);
        float Corner::*const along = across ? &Corner::x : &Corner::y;
        double deep = 0;
        for (size_t i = 0; i < rest.count; i++) deep += (static_cast<double>(across ? rest.around[i].y : rest.around[i].x) - opening.line) * inward(opening.way) / static_cast<double>(rest.count);
        if (rest.count == 0 || deep < -kBefore || deep > kBehind) continue;
        rest.cut(along, opening.from, false).add(to);
        const CutFace further = rest.cut(along, opening.from, true);
        further.cut(along, opening.to, false).cut(&Corner::z, opening.top, true).add(to);
        rest = further.cut(along, opening.to, true);
    }
    rest.add(to);
}

// Past the room's own tiles there is nothing to see: more stone, or the open sky. Cliffs go on there as they end, and where there are none the next room begins.
bool ClosedWalls::is_solid(int column, int row) const {
    const Walls::Tile& tile = walls_.tile(column, row);
    return tile.inner || walls_.is_cliff() ? tile.firm : over_ != CellGrid::kSky;
}

bool ClosedWalls::has_face(Way way, int line, int at) const {
    const bool across = goes_across(way);
    const int column = across ? at : line, row = across ? line : at, out = -inward(way);
    if (!is_solid(column, row)) return false;
    const int beside_x = column + (across ? 0 : out), beside_y = row + (across ? out : 0);
    const Walls::Tile& beside = walls_.tile(beside_x, beside_y);
    return !is_solid(beside_x, beside_y) && !beside.shaft && (beside.inner || walls_.tile(column, row).inner);
}

// In tiles, of the wall that has its face there
int ClosedWalls::thickness(Way way, int line, int at) const {
    const int limit = goes_across(way) ? walls_.height() : walls_.width();
    int deep = 0;
    while (deep < limit && (goes_across(way) ? is_solid(at, line + inward(way) * deep) : is_solid(line + inward(way) * deep, at))) deep++;
    return deep;
}

void ClosedWalls::find(Way way) {
    const bool across = goes_across(way);
    const int lines = across ? walls_.height() : walls_.width(), length = across ? walls_.width() : walls_.height();
    const double start = across ? walls_.x() : walls_.y(), zero = across ? walls_.y() : walls_.x(), lean = walls_.is_cliff() ? Walls::kCut : kTile * walls_.lean();
    const auto end_of = [&](int line, int at) {
        WallCourses::End end;
        end.kind = is_solid(across ? at : line, across ? line : at) ? WallCourses::End::kInner : WallCourses::End::kOuter;
        return end;
    };
    for (int line = 0; line < lines; line++) {
        for (int at = 0; at < length; at++) {
            if (!has_face(way, line, at)) continue;
            const int begin = at;
            Run run;
            run.first = end_of(line, at - 1);
            run.from = start + at * kTile;
            while (has_face(way, line, at + 1)) at++;
            run.last = end_of(line, at + 1);
            run.to = start + (at + 1) * kTile;
            run.way = way;
            run.line = zero + (line + (inward(way) < 0 ? 1 : 0)) * kTile;
            run.lean = lean;
            run.other = walls_.is_cliff() ? kTile * walls_.lean_aside() : lean;
            run.around = true;
            run.undrawn = walls_.is_cliff();
            // One sees over those under the open sky, and over walls that stand in the room once the eye is higher than their crown.
            if (walls_.is_cliff()) run.far = Walls::kReach * kTile - Walls::kCut;
            else if (over_ == CellGrid::kSky) run.far = std::min(thickness(way, line, begin), at + 1 - begin) * kTile / 2.0;
            else if (!has_storey(run) && is_inner(run)) {
                int thin = thickness(way, line, begin);
                for (int t = begin + 1; t <= at; t++) thin = std::min(thin, thickness(way, line, t));
                run.far = std::min({thin, at + 1 - begin, 4}) * kTile / 2.0;
            } else run.far = 0;
            runs_.push_back(run);
        }
    }
}

void ClosedWalls::add(CellGrid::Storey storey, std::vector<Corner>& to, std::vector<Face>& faces) const {
    const bool lower = storey == CellGrid::kLower, is_tall = walls_.is_lower() && !walls_.is_storey();
    if (lower != walls_.is_lower() && !is_tall) return;
    std::vector<Run> inner_runs;
    for (Run run : runs_) {
        run.base = walls_.base();
        run.high = walls_.high() - (walls_.is_storey() ? kBevel : 0);
        run.storey = storey;
        run.part = lower ? WallPart::kLower : WallPart::kUpper;
        if (is_tall) {
            run.lower = lower ? 0 : walls_.part_of(Walls::kDeep);
            run.upper = lower ? walls_.part_of(Walls::kDeep) : 1;
            run.deep = lower ? 0 : Walls::kDeep;
        }
        const size_t first = to.size();
        const int out = -inward(run.way);
        faces.push_back({goes_across(run.way) ? 0 : out, goes_across(run.way) ? out : 0, run.line, first, false, false});
        add_run(run, storey, to);
        if (walls_.is_cliff()) {
            close_corners(run, first, to);
            // An eye over it sees its edge from above, as the other sides have it.
            if (courses_ && courses_->has(storey) && run.upper >= 1) courses_->add_top(run, run.from - kPast, run.to + kPast, to);
            continue;
        }
        if (lower || has_storey(run)) continue;
        if (over_ == CellGrid::kSky) {
            const size_t top = to.size();
            if (courses_ && courses_->has(storey)) courses_->add_top(run, run.from - kPast, run.to + kPast, to);
            turn(run, top, to);
            continue;
        }
        const bool inner = is_inner(run);
        if (inner) inner_runs.push_back(run);
        // The next ones stand on them, a little further back.
        const double back = run.lean;
        const auto moves = [&](const WallCourses::End& end) { return end.kind == WallCourses::End::kInner ? back : -back; };
        run.from -= moves(run.first);
        run.to += moves(run.last);
        run.line += inward(run.way) * back;
        run.base += run.high - kLap;
        run.high = kMore + kLap;
        run.far = 0;
        run.lower = 0;
        run.upper = 1;
        run.part = WallPart::kAbove;
        run.undrawn = true;  // what the drawing has on the wall, a door above all, ends where the drawing does
        if (inner) faces.push_back({goes_across(run.way) ? 0 : out, goes_across(run.way) ? out : 0, run.line, to.size(), true, false});
        add_run(run, storey, to);
    }
    if (!lower && !walls_.is_cliff() && over_ != CellGrid::kSky) {
        faces.push_back({0, 0, 0, to.size(), false, true});
        if (courses_ && courses_->has(storey)) {
            for (const Run& run : inner_runs) {
                const size_t top = to.size();
                courses_->add_top(run, run.from - kPast, run.to + kPast, to);
                turn(run, top, to);
            }
        }
        add_wall_caps(storey, inner_runs, to);
    }
}

bool ClosedWalls::is_inner(const Run& run) const {
    const bool across = goes_across(run.way);
    const int in = inward(run.way), lines = across ? walls_.height() : walls_.width();
    const double start = across ? walls_.x() : walls_.y(), zero = across ? walls_.y() : walls_.x();
    const int line = static_cast<int>(std::lround((run.line - zero) / kTile)) - (in < 0 ? 1 : 0);
    const int first_tile = static_cast<int>(std::lround((run.from - start) / kTile));
    const int last_tile = static_cast<int>(std::lround((run.to - start) / kTile));
    for (int at = first_tile; at < last_tile; at++) {
        for (int deep = 1; ; deep++) {
            const int step = line + in * deep;
            if (step < 0 || step >= lines) break;
            const int column = across ? at : step, row = across ? step : at;
            const Walls::Tile& tile = walls_.tile(column, row);
            if (!tile.inner) break;
            if (!is_solid(column, row) && !tile.shaft) return true;
        }
    }
    return run.first.kind == WallCourses::End::kOuter && run.last.kind == WallCourses::End::kOuter;
}

// Level stone caps over solid wall tiles (inner blocks, outer perimeter walls, and a stone apron around the room)
// so leaning or cleared wall crowns always expose solid masonry with zero void or joint seams.
void ClosedWalls::add_wall_caps(CellGrid::Storey storey, const std::vector<Run>& inner_runs, std::vector<Corner>& to) const {
    const int width = walls_.width(), height = walls_.height();
    std::vector<uint8_t> inner_marked(static_cast<size_t>(width * height), 0);
    for (const Run& run : inner_runs) {
        const bool across = goes_across(run.way);
        const int in = inward(run.way), lines = across ? height : width;
        const double start = across ? walls_.x() : walls_.y(), zero = across ? walls_.y() : walls_.x();
        const int line = static_cast<int>(std::lround((run.line - zero) / kTile)) - (in < 0 ? 1 : 0);
        const int first_tile = static_cast<int>(std::lround((run.from - start) / kTile));
        const int last_tile = static_cast<int>(std::lround((run.to - start) / kTile));
        for (int at = first_tile; at < last_tile; at++) {
            int reach = 0;
            for (int deep = 0; ; deep++) {
                const int step = line + in * deep;
                if (step < 0 || step >= lines) break;
                const int column = across ? at : step, row = across ? step : at;
                if (!walls_.tile(column, row).inner) break;
                if (!is_solid(column, row)) {
                    reach = deep;
                    break;
                }
            }
            if (reach == 0) reach = std::min(2, lines);
            for (int deep = 0; deep < reach; deep++) {
                const int step = line + in * deep;
                if (step < 0 || step >= lines) break;
                const int column = across ? at : step, row = across ? step : at;
                if (column >= 0 && column < width && row >= 0 && row < height && walls_.tile(column, row).inner && is_solid(column, row)) {
                    inner_marked[static_cast<size_t>(row * width + column)] = 1;
                }
            }
        }
    }
    const bool has_courses = courses_ && courses_->has(storey);
    const double top_z = walls_.base() + walls_.high() - (has_courses ? 0.35 : 0.0);
    const double seal_z = walls_.base() + walls_.high() - 2.0;
    const double lean = kTile * walls_.lean();
    const WallStones::Spot spot = WallStones::colour(WallStones::kOfTops);
    // Crisp rim tone along wall edges next to open floor; clean lit masonry across solid wall interiors and apron (never pitch-black void).
    const uint32_t rim_colour = 0x80u | (0x80u << 8) | (byte(255 * WallCourses::kPlainInStone) << 16) | (byte(255 * WallCourses::kOnEdge) << 24);
    const uint32_t mass_colour = 0x80u | (0x80u << 8) | (byte(255 * (WallCourses::kPlainInStone * 0.72)) << 16) | (byte(255 * WallCourses::kOnEdge) << 24);
    const uint32_t seal_colour = 0x80u | (0x80u << 8) | (byte(255 * 0.25) << 16) | (byte(255 * 0.70) << 24);
    const auto add_quad = [&](double west, double east, double north, double south, double z, uint32_t colour) {
        if (east <= west || south <= north) return;
        const float u0 = static_cast<float>(has_courses ? spot.x + 0.25 + WallCourses::kRoof + WallCourses::kPlain : west);
        const float u1 = static_cast<float>(has_courses ? spot.x + 0.75 + WallCourses::kRoof + WallCourses::kPlain : east);
        const float v0 = static_cast<float>(has_courses ? spot.y + 0.25 : north);
        const float v1 = static_cast<float>(has_courses ? spot.y + 0.75 : south);
        const float fz = static_cast<float>(z);
        to.push_back({static_cast<float>(east), static_cast<float>(north), fz, colour, u1, v0});
        to.push_back({static_cast<float>(west), static_cast<float>(north), fz, colour, u0, v0});
        to.push_back({static_cast<float>(west), static_cast<float>(south), fz, colour, u0, v1});
        to.push_back({static_cast<float>(east), static_cast<float>(south), fz, colour, u1, v1});
    };
    constexpr int kApron = 5;
    const double bevel = has_courses ? 2.2 : 0.0;
    for (int row = -kApron; row < height + kApron; row++) {
        const double top = walls_.y() + row * kTile, bottom = top + kTile;
        for (int column = -kApron; column < width + kApron; column++) {
            if (!is_solid(column, row)) continue;
            const bool inside = column >= 0 && column < width && row >= 0 && row < height;
            const bool is_inner_tile = inside && inner_marked[static_cast<size_t>(row * width + column)] != 0;
            const bool open_w = !is_solid(column - 1, row), open_e = !is_solid(column + 1, row);
            const bool open_n = !is_solid(column, row - 1), open_s = !is_solid(column, row + 1);
            const bool has_open = open_w || open_e || open_n || open_s;
            const double left = walls_.x() + column * kTile, right = left + kTile;
            const double inset = is_inner_tile ? lean + bevel : lean;
            const double w = left + (open_w ? inset : 0), e = right - (open_e ? inset : 0);
            const double n = top + (open_n ? inset : 0), s = bottom - (open_s ? inset : 0);
            const uint32_t col = has_open || is_inner_tile ? rim_colour : mass_colour;
            add_quad(w, e, n, s, top_z, col);
            if (has_courses && is_inner_tile && has_open) {
                add_quad(left + (open_w ? lean - 0.4 : 0), right - (open_e ? lean - 0.4 : 0),
                         top + (open_n ? lean - 0.4 : 0), bottom - (open_s ? lean - 0.4 : 0), seal_z, seal_colour);
            }
        }
    }
}

bool ClosedWalls::has_storey(const Run& run) const {
    constexpr double kNear = 1;
    const bool across = goes_across(run.way);
    const WallFrame::Side side = run.way == WallCourses::kSouth ? WallFrame::kNorth : run.way == WallCourses::kNorth ? WallFrame::kSouth : run.way == WallCourses::kWest ? WallFrame::kEast : WallFrame::kWest;
    const double at = run.line + inward(run.way) * ((across ? walls_.lean() : walls_.lean_aside()) * kTile + UpperStorey::kBehind);
    double covered = 0;
    for (const UpperStorey::Run& storey : storeys_) {
        if (storey.side == side && std::fabs(storey.at - at) < kNear) covered += std::max(std::min(storey.to, run.to) - std::max(storey.from, run.from), 0.0);
    }
    return covered > (run.to - run.from) / 2;
}

// The other walls of a cliff end upright where this one leans back. What is open between the two has the colour of the stone beside it.
void ClosedWalls::close_corners(const Run& run, size_t first, std::vector<Corner>& to) const {
    constexpr double kOver = 1;  // pixels into both
    const size_t end = to.size();
    if (first == end) return;
    for (const bool is_last : {false, true}) {
        if ((is_last ? run.last : run.first).kind != WallCourses::End::kInner) continue;
        const double place = is_last ? run.to : run.from, middle = run.base + run.high * run.risen(0.5);
        const auto away = [&](const Corner& corner) { return std::fabs(static_cast<double>(corner.x) - place) + std::fabs(static_cast<double>(corner.z) - middle); };
        const auto from = to.begin() + static_cast<std::ptrdiff_t>(first), until = to.begin() + static_cast<std::ptrdiff_t>(end);
        Corner corner = *std::min_element(from, until, [&](const Corner& a, const Corner& b) { return away(a) < away(b); });
        const uint32_t open = (corner.colour >> 16 & 0xff) / 2;
        corner.colour = (corner.colour & 0xff000000u) | open << 16 | 0x8000u | (is_last ? 0x01u : 0xffu);
        Corner quad[4];
        for (int i = 0; i < 4; i++) {
            const double up = run.risen(i / 2);
            const bool is_deep = i == 1 || i == 2;
            quad[i] = corner;
            quad[i].x = static_cast<float>(is_last ? run.ends(run.other * up, run.high * up) : run.begins(run.other * up, run.high * up));
            quad[i].y = static_cast<float>(run.line + (is_deep ? run.lean * up + kOver : -kOver));
            quad[i].z = static_cast<float>(run.base + run.high * up);
        }
        to.insert(to.end(), quad, quad + 4);
    }
}

bool ClosedWalls::opens(const Run& run, const Opening& opening) const {
    return opening.way == run.way && std::fabs(opening.line - run.line) <= kTile && opening.from >= run.from && opening.to <= run.to && run.base < opening.top;
}

void ClosedWalls::add_run(const Run& run, CellGrid::Storey storey, std::vector<Corner>& to) const {
    const size_t first = to.size();
    std::vector<Corner> over;
    if (!courses_ || !courses_->has(storey)) {
        add_drawing(run, to);
    } else {
        const bool begins = run.lower <= 0;
        double at = run.from - kPast;
        for (const Opening& opening : openings_) {
            if ((!begins && !opening.lower) || !opens(run, opening) || opening.from < at) continue;
            courses_->add_all(run, at, opening.from, to);
            over.clear();
            courses_->add_all(run, opening.from, opening.to, over);
            cut_below(over, 0, opening.top);
            to.insert(to.end(), over.begin(), over.end());
            at = opening.to;
        }
        courses_->add_all(run, at, run.to + kPast, to);
        courses_->add_cracks(run, run.from, run.to, to);
    }
    turn(run, first, to);
}

void ClosedWalls::turn(const Run& run, size_t first, std::vector<Corner>& quads) {
    for (size_t quad = first; WallCourses::is_turned(run.way) && quad + 4 <= quads.size(); quad += 4) std::swap(quads[quad + 1], quads[quad + 3]);
}

ClosedWalls::Away ClosedWalls::find_piece(const Run& run, double x, double y, int deep) const {
    const WallMark::Side side = side_of(run.way);
    const WallDrawing::Place own{static_cast<int>(std::floor((x - walls_.x()) / kTile)), static_cast<int>(std::floor((y - walls_.y()) / kTile))};
    WallDrawing::Place at = own;
    if (!drawing_ || run.storey != CellGrid::kUpper || drawing_->has(side, deep, own) || !drawing_->find(side, deep, at)) return {};
    return {static_cast<double>((at.column - own.column) * kTile), static_cast<double>((at.row - own.row) * kTile)};
}

// The game's drawing, tile by tile. What goes on above has the colours of its last row. At a corner that stands out it has the courses of the other wall, and
// over a door the frame, which is a body of its own here (door_drawing.h).
void ClosedWalls::add_drawing(const Run& run, std::vector<Corner>& to) const {
    constexpr double kInside = 0.04;
    const bool across = goes_across(run.way), above = run.part == WallPart::kAbove;
    const int in = inward(run.way), tiles = static_cast<int>(std::lround((run.to - run.from) / kTile));
    const double steep = run.high / std::hypot(run.high, run.lean);
    for (int tile = 0; tile < tiles; tile++) {
        const double from = run.from + (run.to - run.from) * tile / tiles, until = run.from + (run.to - run.from) * (tile + 1) / tiles;
        const double middle = (from + until) / 2, foot = run.line - (above ? in * run.lean : 0);  // It has moved back with the wall that it stands on.
        double open_to = run.base;
        bool is_framed = false;
        for (const Opening& opening : openings_) {
            if (!opens(run, opening)) continue;
            is_framed = is_framed || (middle > opening.from - kLeft && middle < opening.to + Door::kWide - kRight);
            if (middle > opening.from && middle < opening.to) open_to = std::max(open_to, opening.top);
        }
        // The drawing of a corner that stands out is as wide as a wall is deep.
        const bool turns = (run.first.kind == WallCourses::End::kOuter && tile < Walls::kDeep) || (run.last.kind == WallCourses::End::kOuter && tiles - 1 - tile < Walls::kDeep);
        for (int row = 0; row < (above ? 1 : Walls::kDeep); row++) {
            const double starts = above ? 0 : static_cast<double>(row) / Walls::kDeep, high = above ? 1 : static_cast<double>(row + 1) / Walls::kDeep;
            const double bottom = run.base + run.high * run.risen(starts), top_of_it = run.base + run.high * run.risen(high);
            if (top_of_it < open_to + 0.1) continue;
            const double open = std::clamp((open_to - bottom) / (top_of_it - bottom), 0.0, 1.0), low = starts + (high - starts) * open;
            const int deepest = run.deep + (above ? Walls::kDeep - 1 : row);
            const double in_it = foot + in * (deepest + 0.5) * kTile;
            const Away away = above || turns || (is_framed && row + 1 == Walls::kDeep) ? find_piece(run, across ? middle : in_it, across ? in_it : middle, deepest) : Away{};
            const auto place = [&](bool right, bool top) {
                const double part = top ? high : low, risen = run.risen(part), z = run.high * risen, behind = run.other * risen, back = run.lean * risen;
                const double along = right ? (tile + 1 == tiles ? run.ends(behind, z) : until) : tile == 0 ? run.begins(behind, z) : from;
                const double shown = right ? until - kInside : from + kInside;
                const double deep = above ? run.deep + Walls::kDeep - kInside : run.deep + row + (top ? 1 - kInside : std::max(open, kInside)), line = run.line + in * back;
                const double seen = foot + in * deep * kTile, u = (across ? shown : seen) + away.x, v = (across ? seen : shown) + away.y;
                const double x = across ? along : line, y = across ? line : along, bright = above ? 1 : 0.5 + 0.5 * std::sqrt(risen);
                const uint32_t colour = byte(128 + 127 * (across ? 0 : -in * steep)) | byte(128 + 127 * (across ? -in * steep : 0)) << 8 | byte(255 * bright) << 16 | 0xff000000u;
                return Corner{static_cast<float>(x), static_cast<float>(y), static_cast<float>(run.base + z), colour, static_cast<float>(u), static_cast<float>(v)};
            };
            for (const Corner& corner : {place(false, false), place(true, false), place(true, true), place(false, true)}) to.push_back(corner);
        }
    }
}

// Takes away what of these quads lies below a height.
void ClosedWalls::cut_below(std::vector<Corner>& quads, size_t first, double height) {
    std::vector<Corner> kept;
    for (size_t quad = first; quad + 4 <= quads.size(); quad += 4) CutFace::of(&quads[quad]).cut(&Corner::z, height, true).add(kept);
    quads.resize(first);
    quads.insert(quads.end(), kept.begin(), kept.end());
}

}  // namespace beyond
