#include "view/height_map.h"

#include <algorithm>
#include <cmath>
#include <cstring>

#include "view/matter.h"
#include "view/plants.h"
#include "view/solids.h"

namespace beyond {

namespace {

constexpr float kTallest = 500;    // that still fits
constexpr float kOfPlants = 1.15f; // the height of what grows for a pixel of its picture: it leans back like a card, but is no drawing
constexpr float kInward = 0.25f;   // what stands upright belongs to the pixel behind it, and not to the one before it
constexpr float kDeeper = 2.4f;    // than its upper half the lower one of a crown is, so that it reaches its foot, or the tub that it stands in
constexpr float kStands = 5;       // a body that is lower lies on the floor like a slab, and one sees nothing beside its foot

// The lower side of what is taken as solid down to the floor
int16_t foot_of(int16_t rise) { return rise ? int16_t{0} : HeightMap::kOpen; }

float byte_of(uint32_t colour, int which) { return static_cast<float>(colour >> (8 * which) & 0xff); }
float turned(uint32_t colour, int which) { return (byte_of(colour, which) - 128) / 127; }

// Of bodies only a shade, light and what lies on the floor stand in nobody's way.
bool throws_shade(uint32_t colour) {
    const int flags = static_cast<int>(colour >> 24), matter = flags & 31;
    return matter != Matter::kShade && matter != Matter::kFire && ((flags & kIsCard) || !(flags & kLies));
}

// The beam that a quad of a body belongs to. The snow on it bulges a little.
const Props::Beam* beam_of(const Corner* corners, const std::vector<Props::Beam>& beams) {
    constexpr float kBeside = 1;
    const auto is_part_of = [&](const Props::Beam& beam) {
        return std::all_of(corners, corners + 4, [&](const Corner& corner) {
            return corner.z >= beam.low && corner.x >= beam.left - kBeside && corner.x <= beam.right + kBeside && corner.y >= beam.back - kBeside && corner.y <= beam.front + kBeside;
        });
    };
    const auto found = std::find_if(beams.begin(), beams.end(), is_part_of);
    return found == beams.end() ? nullptr : &*found;
}

// Whether it is one of the bars of a cell. Below them lies a sill of stones.
const Props::Beam* bars_of(const Corner* corners, const std::vector<Props::Beam>& bars) {
    const auto across = std::minmax({corners[0].x, corners[1].x, corners[2].x, corners[3].x}), down = std::minmax({corners[0].y, corners[1].y, corners[2].y, corners[3].y});
    const float high = std::max({corners[0].z, corners[1].z, corners[2].z, corners[3].z});
    const auto found = std::find_if(bars.begin(), bars.end(), [&](const Props::Beam& one) {
        return high > one.low && across.first >= one.left && across.second <= one.right && down.first >= one.back && down.second <= one.front;
    });
    return found == bars.end() ? nullptr : &*found;
}

}  // namespace

HeightMap::HeightMap(const Rectangle& room, float level)
    : width(static_cast<int>(room.right - room.left)), height(static_cast<int>(room.bottom - room.top)), x(room.left), y(room.top), floor(level),
      rises(static_cast<size_t>(width) * static_cast<size_t>(height)) {}

void HeightMap::add(const Corner* corners, size_t quads, Sort sort, const Props* props) {
    if (rises.empty()) return;
    for (size_t quad = 0; quad < quads; quad++, corners += 4) {
        const bool carving = sort == kBodies && !throws_shade(corners[0].colour);
        if (carving) {
            // Thin reliefs such as the back of a throne lie in the floor shadow to spare their own face (add_throne).
            // A window can still cast them onto the seat. Leave flat trim, jewels on the wall and light itself alone.
            const int flags = static_cast<int>(corners[0].colour >> 24);
            if ((flags & ~31) != kLies || (flags & 31) == Matter::kShade || (flags & 31) == Matter::kFire ||
                std::none_of(corners, corners + 4, [&](const Corner& corner) { return corner.z - floor > kStands; })) continue;
        }
        if (sort == kPlants && corners[0].v < 0) continue;  // a tuft of the meadow (meadow.h)
        const PlantPart part = sort == kPlants ? part_of(corners[0]) : PlantPart::kStem;
        if (part == PlantPart::kNothing) continue;
        const bool is_card = sort == kBodies && (corners[0].colour >> 24 & kIsCard);
        Quad all;
        for (int i = 0; i < 4; i++) {
            const Corner& corner = corners[i];
            all.high[i] = corner.z - floor;
            if (is_card) all.high[i] += byte_of(corner.colour, 2) * static_cast<float>(kSolidRise);
            if (sort == kPlants) all.high[i] += static_cast<float>(high_of(corner)) * kOfPlants;
            all.x[i] = corner.x - x - (is_card ? 0 : turned(corner.colour, 0) * kInward);
            all.y[i] = corner.y - y - (is_card ? kInward : turned(corner.colour, 1) * kInward);
            if (part == PlantPart::kCrown) all.is_round = find_on_crown(corner, all.on[i]);
        }
        if (part == PlantPart::kCrown) all.middle = static_cast<float>(high_of(corners[0])) * kOfPlants;
        if (part == PlantPart::kWhole) stand_up(all, static_cast<int>(corners[0].colour >> 27) == kCactusPicture);
        if (sort != kRelief) all.bits = kHasFloor | (part == PlantPart::kCrown ? kIsCrown : 0);
        if (sort == kBodies) all.least = kStands;
        if (const Props::Beam* const beam = sort == kBodies && props ? beam_of(corners, props->beams) : nullptr) all.low = beam->low - floor;
        all.window_only = carving;
        if (const Props::Beam* const bars = sort == kBodies && props ? bars_of(corners, props->bars) : nullptr) {
            all.is_open = true;
            all.statue = bars->statue;
        }
        lay(all);
    }
}

// The model has every tile of it, but one sees through those without a picture.
void HeightMap::add_floor(const Corner* corners, size_t quads, const CellGrid& grid) {
    if (rises.empty()) return;
    const float left = static_cast<float>(grid.x), top = static_cast<float>(grid.y);
    const auto line = [&](int number) { return left + static_cast<float>(number * kTile); };
    for (const Corner* end = corners + 4 * quads; corners != end; corners += 4) {
        const auto [west, east] = std::minmax({corners[0].x, corners[1].x, corners[2].x, corners[3].x});
        const int row = static_cast<int>(std::floor(((corners[0].y + corners[1].y + corners[2].y + corners[3].y) / 4 - top) / kTile));
        const int first = static_cast<int>(std::floor((west - left) / kTile)), last = static_cast<int>(std::ceil((east - left) / kTile));
        const auto is_there = [&](int column) { return grid.has(column, row) && (grid.cell(column, row) & (kCellCover | kCellWall)); };
        for (int column = first, stop = first; column < last; column = stop) {
            const bool there = is_there(column);
            for (stop = column + 1; stop < last && is_there(stop) == there;) stop++;
            if (!there) continue;
            Quad all;
            for (int i = 0; i < 4; i++) {
                all.x[i] = std::clamp(corners[i].x, line(column), line(stop)) - x;
                all.y[i] = corners[i].y - y;
                all.high[i] = corners[i].z - floor;
            }
            lay(all);
        }
    }
}

void HeightMap::add_walls(const Walls& walls) {
    if (rises.empty()) return;
    const auto rise = [&](int column, int row) { return !walls.has(column, row) ? walls.high() : walls.kind(column, row) == Walls::kHigh ? static_cast<double>(walls.tile(column, row).height) : 0; };
    for (int row = 0; row < walls.height(); row++) {
        for (int column = 0; column < walls.width(); column++) {
            if (rise(column, row) <= 0) continue;
            Quad all;
            for (int i = 0; i < 4; i++) {
                // It leans back from its foot by a tile.
                const int right = column + (i == 1 || i == 2), low = row + (i > 1);
                all.x[i] = static_cast<float>(walls.x() + right * kTile) - x;
                all.y[i] = static_cast<float>(walls.y() + low * kTile) - y;
                all.high[i] = static_cast<float>(walls.base() + std::min({rise(right - 1, low - 1), rise(right, low - 1), rise(right - 1, low), rise(right, low)})) - floor;
            }
            lay(all);
        }
    }
}

void HeightMap::add_feet(const Corner* corners, size_t quads) {
    if (rises.empty()) return;
    for (const Corner* end = corners + 4 * quads; corners != end; corners += 4) {
        // They go round from the first corner, or run on in the next row.
        const auto [left, right] = std::minmax({corners[0].x, corners[1].x, corners[2].x, corners[3].x});
        const auto [top, bottom] = std::minmax({corners[0].y, corners[1].y, corners[2].y, corners[3].y});
        feet.push_back({(left + right) / 2 - x, (top + bottom) / 2 - y, (right - left) / 2, (bottom - top) / 2, byte_of(corners[0].colour, 2) > 0});
    }
}

// A face ends where the top of its wall begins, and that belongs to a pass of its own. A wall without it would be a box without a lid: it is dark in there, and the
// lighter qualities had that on the stones of the top.
void HeightMap::add_tops(const Walls& walls) {
    const int left = static_cast<int>(walls.x() - static_cast<double>(x)), top = static_cast<int>(walls.y() - static_cast<double>(y));
    if (rises.empty()) return;
    for (int row = 0; row < walls.height(); row++) {
        for (int column = 0; column < walls.width(); column++) {
            const Walls::Tile& tile = walls.tile(column, row);
            if (tile.kind != Walls::kHigh) continue;
            const int rise = static_cast<int>((walls.base() + tile.height - static_cast<double>(floor)) * kSteps) & ~kBits;
            const int first = std::max(left + column * kTile, 0), last = std::min(left + (column + 1) * kTile, width);
            for (int down = std::max(top + row * kTile, 0); down < std::min(top + (row + 1) * kTile, height) && first < last; down++) {
                const auto line = rises.begin() + static_cast<std::ptrdiff_t>(down) * width;
                std::replace(line + first, line + last, int16_t{0}, static_cast<int16_t>(rise));
            }
        }
    }
}

void HeightMap::take_in(const HeightMap& other) {
    const int across = static_cast<int>(other.x - x), down = static_cast<int>(other.y - y);
    const int left = std::max(across, 0), right = std::min(across + other.width, width), top = std::max(down, 0), bottom = std::min(down + other.height, height);
    if (left >= right || top >= bottom) return;
    if (under.empty() && !other.under.empty()) {
        under.resize(rises.size());
        std::transform(rises.begin(), rises.end(), under.begin(), foot_of);
    }
    for (int row = top; row < bottom; row++) {
        const auto from = static_cast<std::ptrdiff_t>(row - down) * other.width + left - across, to = static_cast<std::ptrdiff_t>(row) * width + left;
        const auto begin = other.rises.begin() + from, end = begin + (right - left);
        std::copy(begin, end, rises.begin() + to);
        if (!other.under.empty()) std::copy(other.under.begin() + from, other.under.begin() + from + (right - left), under.begin() + to);
        else if (!under.empty()) std::transform(begin, end, under.begin() + to, foot_of);
    }
    any = any || other.any;
}

// A low plant in one picture. That is twice as wide as the plant, and leans back by 1.34 pixels for each of height.
void HeightMap::stand_up(Quad& quad, bool tall) {
    constexpr float kLeans = 1.337f, kBehind = 1;
    const float rise = quad.high[0] - quad.high[3], middle = (quad.x[0] + quad.x[1]) / 2, half = std::fabs(quad.x[1] - quad.x[0]) / 4;
    const float foot = quad.y[0] + kLeans * rise - half - kBehind, high = quad.high[3] + rise * (tall ? 1.6f : 1.0f);
    for (int i = 0; i < 4; i++) {
        quad.on[i][0] = i == 1 || i == 2 ? 1.0f : -1.0f;
        quad.on[i][1] = i < 2 ? -1.0f : 1.0f;
        quad.x[i] = middle + half * quad.on[i][0];
        quad.y[i] = foot + half * quad.on[i][1];
        quad.high[i] = high;
    }
    quad.is_round = true;
}

// Many points of the quad, close enough to leave out no pixel, and none on its edges. So one that is upright is laid down as well.
void HeightMap::lay(const Quad& quad) {
    const float (&at_x)[4] = quad.x, (&at_y)[4] = quad.y, (&high)[4] = quad.high;
    if (std::max({high[0], high[1], high[2], high[3]}) <= 0.05f) return;
    if ((quad.middle > 0 || quad.low > 0) && under.empty()) {
        under.resize(rises.size());
        std::transform(rises.begin(), rises.end(), under.begin(), foot_of);
    }
    if (quad.is_open && through.empty()) through = rises;
    if ((quad.window_only || quad.statue) && panes.empty()) panes = for_lamps();
    constexpr float kApart = 0.75f;
    const auto way = [&](int from, int to) { return std::max(std::fabs(at_x[to] - at_x[from]), std::fabs(at_y[to] - at_y[from])); };
    const int across = static_cast<int>(std::max(way(0, 1), way(3, 2)) / kApart) + 1, down = static_cast<int>(std::max(way(0, 3), way(1, 2)) / kApart) + 1;
    for (int row = 0; row < down; row++) {
        const float b = (static_cast<float>(row) + 0.5f) / static_cast<float>(down);
        const auto side = [&](const float (&of)[4], int from, int to) { return of[from] + (of[to] - of[from]) * b; };
        const float x0 = side(at_x, 0, 3), y0 = side(at_y, 0, 3), z0 = side(high, 0, 3), x1 = side(at_x, 1, 2) - x0, y1 = side(at_y, 1, 2) - y0, z1 = side(high, 1, 2) - z0;
        for (int column = 0; column < across; column++) {
            const float a = (static_cast<float>(column) + 0.5f) / static_cast<float>(across), here_x = x0 + x1 * a, here_y = y0 + y1 * a;
            if (here_x < 0 || here_y < 0 || here_x >= static_cast<float>(width) || here_y >= static_cast<float>(height)) continue;
            if (quad.is_round) {
                const auto between = [&](int which) { return (quad.on[0][which] * (1 - a) + quad.on[1][which] * a) * (1 - b) + (quad.on[3][which] * (1 - a) + quad.on[2][which] * a) * b; };
                if (std::hypot(between(0), between(1)) > 1) continue;
            }
            const size_t place = static_cast<size_t>(here_y) * static_cast<size_t>(width) + static_cast<size_t>(here_x);
            const float rise = std::clamp(z0 + z1 * a, 0.0f, kTallest);
            const int16_t code = static_cast<int16_t>((static_cast<int>(rise * kSteps) & ~kBits) | (rise > quad.least ? quad.bits : 0));
            if (!panes.empty() && (!quad.is_open || quad.statue)) panes[place] = std::max(panes[place], code);
            if (quad.window_only) continue;
            rises[place] = std::max(rises[place], code);
            if (!quad.is_open && !through.empty()) through[place] = std::max(through[place], code);
            if (under.empty()) continue;
            const float low = quad.middle > 0 ? std::clamp(quad.middle - (rise - quad.middle) * kDeeper, 0.0f, rise) : quad.low;
            under[place] = std::min(under[place], static_cast<int16_t>(low * kSteps));
        }
    }
    any = true;
}

int HeightMap::rise_at(const std::vector<int16_t>& from, double at_x, double at_y) const {
    const int column = static_cast<int>(std::floor(at_x - static_cast<double>(x))), row = static_cast<int>(std::floor(at_y - static_cast<double>(y)));
    if (column < 0 || row < 0 || column >= width || row >= height || from.empty()) return 0;
    return from[static_cast<size_t>(row) * static_cast<size_t>(width) + static_cast<size_t>(column)];
}

float HeightMap::at(double at_x, double at_y) const { return static_cast<float>(rise_at(rises, at_x, at_y)) / kSteps; }

float HeightMap::for_lamps_at(double at_x, double at_y) const { return static_cast<float>(rise_at(for_lamps(), at_x, at_y)) / kSteps; }

bool HeightMap::has_scenery(double at_x, double at_y) const { return rise_at(rises, at_x, at_y) & kHasFloor; }

uint64_t HeightMap::sum() const {
    uint64_t sum = static_cast<uint64_t>(width) << 32 | static_cast<uint32_t>(height);
    for (const std::vector<int16_t>* const all : {&rises, &under, &panes}) {
        constexpr size_t kOnce = 4;
        uint64_t some = 0;
        for (size_t i = 0; i + kOnce <= all->size(); i += kOnce) {
            std::memcpy(&some, all->data() + i, sizeof some);
            sum = (sum ^ some) * 0x9E3779B97F4A7C15u;
            sum ^= sum >> 29;
        }
        sum += all->size();
    }
    return sum;
}

void RoomHeights::begin(const Relief& relief, const CellGrid& grid, const Rectangle& room) {
    // The walls of a closed room go on over those of others, and behind their faces there is nothing (closed_walls.h). Neither is a reason for another light.
    const auto add_walls = [&relief](HeightMap& to, const Corner* corners, size_t quads) {
        constexpr float kNearTop = 2;
        if (!relief.closed) return to.add(corners, quads, HeightMap::kRelief);
        for (const Corner* const end = corners + 4 * quads; corners != end; corners += 4) {
            if (std::any_of(corners, corners + 4, [](const Corner& corner) { return corner.z < kWallHeight - kNearTop; })) to.add(corners, 1, HeightMap::kRelief);
        }
    };
    const bool has_lower = relief.tall || relief.below || !relief.depths.empty();
    lower = has_lower ? HeightMap(room, kLowerFloor) : HeightMap();
    upper = relief.tall ? HeightMap() : HeightMap(room, 0);
    for (const Relief::Part& part : relief.parts) {
        // The rest shows the same once more.
        if (part.pass == Relief::kBetween || part.pass > Relief::kUpper) continue;
        const bool is_lower = part.pass <= Relief::kLower;
        const Corner* const corners = relief.corners.data() + 4 * static_cast<size_t>(part.first);
        if (part.layer == Relief::kLevel) {
            if (!is_lower) lower.add_floor(corners, part.count, grid);
            continue;
        }
        add_walls(lower, corners, part.count);
        if (!is_lower) add_walls(upper, corners, part.count);
    }
    for (HeightMap* const map : {&lower, &upper}) add_walls(*map, relief.hidden.data(), relief.hidden.size() / 4);
    for (const Walls* const walls : {relief.below.get(), relief.walls.get()}) {
        if (!relief.closed || !walls) continue;
        lower.add_walls(*walls);
        if (!walls->is_lower()) upper.add_walls(*walls);
    }
    // The way between the stars has a gate at its end, but nothing beside it.
    constexpr float kLowWall = 20;
    const HeightMap& level = upper.rises.empty() ? lower : upper;
    const auto is_high = [](int16_t rise) { return rise > static_cast<int>(kLowWall * HeightMap::kSteps); };
    int between = 0;  // rows with a wall on both sides
    for (auto row = level.rises.begin(); row != level.rises.end(); row += level.width) {
        const auto middle = row + level.width / 2;
        between += std::any_of(row, middle, is_high) && std::any_of(middle, row + level.width, is_high);
    }
    enclosed = between * 4 > level.height;
    if (!relief.walls || !relief.indoors) return;
    lower.add_tops(*relief.walls);
    upper.add_tops(*relief.walls);
}

void RoomHeights::add(const Props& props) {
    constexpr double kEverywhere = 1e6;
    for (int group = Props::kOnLower; group < Props::kGroups; group++) {
        if (group == Props::kFeetLower || group == Props::kFeetUpper) {
            const Props::Range range = props.between(static_cast<Props::Group>(group), -kEverywhere, kEverywhere, Props::kBodies);
            (group == Props::kFeetLower ? lower : upper).add_feet(props.corners.data() + 4 * static_cast<size_t>(range.first), range.count);
            continue;
        }
        const bool is_lower = group == Props::kOnLower || group == Props::kReachingUp || group == Props::kHungLower;
        for (const Props::Kind kind : {Props::kPlants, Props::kBodies, Props::kShades}) {
            const Props::Range range = props.between(static_cast<Props::Group>(group), -kEverywhere, kEverywhere, kind);
            (is_lower ? lower : upper).add(props.corners.data() + 4 * static_cast<size_t>(range.first), range.count, kind == Props::kPlants ? HeightMap::kPlants : HeightMap::kBodies, &props);
        }
    }
}

}  // namespace beyond
