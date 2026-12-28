#include "view/rills.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <limits>
#include <queue>
#include <utility>

#include "view/chance.h"
#include "view/growth.h"
#include "view/rings.h"
#include "view/shader_tools.h"

namespace beyond {

namespace {

constexpr double kStep = kRillStep;
constexpr float kNever = std::numeric_limits<float>::infinity();

// The ground with its puddles, and for each place outside of them the way down to the closest one.
class LowGround {
public:
    LowGround(const std::vector<float>& water, int width, int height)
        : water_(water), width_(width), height_(height), owners_(water.size(), -1), next_(water.size(), -1), far_(water.size(), kNever) {
        find_puddles();
        find_ways();
    }
    std::vector<Rill> connect() const;

private:
    template <typename Visit>
    void each_beside(int at, Visit&& visit) const {
        const int column = at % width_, row = at / width_;
        for (int down = -1; down <= 1; down++) {
            for (int across = -1; across <= 1; across++) {
                const int x = column + across, y = row + down;
                if ((across == 0 && down == 0) || x < 0 || y < 0 || x >= width_ || y >= height_ || water_[index(x, y)] < 0) continue;
                visit(y * width_ + x, across != 0 && down != 0 ? 1.4142f : 1.0f);
            }
        }
    }
    size_t index(int column, int row) const { return static_cast<size_t>(row * width_ + column); }
    void find_puddles();
    void find_ways();
    Rill trace(int one, int other) const;

    const std::vector<float>& water_;
    const int width_, height_;
    std::vector<int> owners_, next_;  // the puddle that a place belongs to, and the next place on the way there. -1: none
    std::vector<float> far_;
    int puddles_ = 0;
};

void LowGround::find_puddles() {
    constexpr size_t kSmallest = 8;  // places. What is smaller is only a wet spot
    std::vector<int> found;
    std::vector<bool> seen(water_.size());
    for (size_t first = 0; first < water_.size(); first++) {
        if (seen[first] || water_[first] <= Rings::kFull) continue;
        found.assign(1, static_cast<int>(first));
        seen[first] = true;
        for (size_t i = 0; i < found.size(); i++) {
            each_beside(found[i], [&](int at, float) {
                if (seen[static_cast<size_t>(at)] || water_[static_cast<size_t>(at)] <= Rings::kFull) return;
                seen[static_cast<size_t>(at)] = true;
                found.push_back(at);
            });
        }
        if (found.size() < kSmallest) continue;
        for (const int at : found) {
            owners_[static_cast<size_t>(at)] = puddles_;
            far_[static_cast<size_t>(at)] = 0;
        }
        puddles_++;
    }
}

// The higher the ground, the longer a way over it counts.
void LowGround::find_ways() {
    using Way = std::pair<float, int>;
    std::priority_queue<Way, std::vector<Way>, std::greater<>> open;
    for (size_t at = 0; at < water_.size(); at++) {
        if (owners_[at] >= 0) open.push({0.0f, static_cast<int>(at)});
    }
    while (!open.empty()) {
        const auto [far, here] = open.top();
        open.pop();
        if (far > far_[static_cast<size_t>(here)]) continue;
        const float way = far;
        const int from = here;
        each_beside(from, [&](int at, float length) {
            const size_t there = static_cast<size_t>(at);
            const float total = way + length * (1 + 14 * std::max(Rings::kFull - water_[there], 0.0f));
            if (total >= far_[there]) return;
            far_[there] = total;
            owners_[there] = owners_[static_cast<size_t>(from)];
            next_[there] = from;
            open.push({total, at});
        });
    }
}

// The lowest way over nearly level ground is a straight line, and water never runs in one.
void wind(Rill& rill) {
    constexpr double kAside = 1.5, kFrom = 5;  // at most, and so far from both ends
    const auto far = [](const RillPlace& a, const RillPlace& b) { return std::hypot(b.x - a.x, b.y - a.y); };
    const Rill straight = rill;
    double length = 0, along = 0;
    for (size_t i = 0; i + 1 < rill.size(); i++) length += far(straight[i], straight[i + 1]);
    for (size_t i = 1; i + 1 < rill.size(); i++) {
        const RillPlace &before = straight[i - 1], &here = straight[i], &after = straight[i + 1];
        along += far(before, here);
        const double much = kAside * std::min(std::min(along, length - along) / kFrom, 1.0) * (0.65 * std::sin(along * 0.40 + straight[0].x) + 0.35 * std::sin(along * 0.93 + straight[0].y));
        const double way = std::max(far(before, after), 0.01);
        rill[i] = {here.x - (after.y - before.y) / way * much, here.y + (after.x - before.x) / way * much};
    }
}

Rill LowGround::trace(int one, int other) const {
    Rill rill;
    const auto place = [&](int at) { return RillPlace{(at % width_ + 0.5) * kStep, (at / width_ + 0.5) * kStep}; };
    for (int at = one; at >= 0; at = next_[static_cast<size_t>(at)]) rill.push_back(place(at));
    std::reverse(rill.begin(), rill.end());
    for (int at = other; at >= 0; at = next_[static_cast<size_t>(at)]) rill.push_back(place(at));
    // Both ends reach into the water.
    constexpr double kInto = 3;
    const auto beyond = [](const RillPlace& last, const RillPlace& before) {
        const double x = last.x - before.x, y = last.y - before.y, length = std::hypot(x, y);
        return RillPlace{last.x + x / length * kInto, last.y + y / length * kInto};
    };
    rill.insert(rill.begin(), beyond(rill[0], rill[1]));
    rill.push_back(beyond(rill[rill.size() - 1], rill[rill.size() - 2]));
    for (int pass = 0; pass < 4; pass++) {
        RillPlace before = rill[0];
        for (size_t i = 1; i + 1 < rill.size(); i++) {
            const RillPlace here = rill[i];
            rill[i] = {(before.x + 2 * here.x + rill[i + 1].x) / 4, (before.y + 2 * here.y + rill[i + 1].y) / 4};
            before = here;
        }
    }
    wind(rill);
    if (rill.front().y > rill.back().y) std::reverse(rill.begin(), rill.end());
    return rill;
}

// Every puddle is connected with the others, but only once and not from far away.
std::vector<Rill> LowGround::connect() const {
    constexpr float kFarthest = 40;
    struct Meeting {
        float far;
        int one, other;
    };
    std::vector<Meeting> meetings;
    for (size_t at = 0; at < water_.size(); at++) {
        if (owners_[at] < 0) continue;
        each_beside(static_cast<int>(at), [&](int beside, float length) {
            const size_t there = static_cast<size_t>(beside);
            const float far = far_[at] + far_[there] + length;
            if (there > at && owners_[there] >= 0 && owners_[there] != owners_[at] && far < kFarthest) meetings.push_back({far, static_cast<int>(at), beside});
        });
    }
    std::sort(meetings.begin(), meetings.end(), [](const Meeting& a, const Meeting& b) { return a.far != b.far ? a.far < b.far : a.one < b.one; });
    std::vector<int> groups(static_cast<size_t>(puddles_));
    for (size_t i = 0; i < groups.size(); i++) groups[i] = static_cast<int>(i);
    std::vector<Rill> rills;
    for (const Meeting& meeting : meetings) {
        const int one = groups[static_cast<size_t>(owners_[static_cast<size_t>(meeting.one)])], other = groups[static_cast<size_t>(owners_[static_cast<size_t>(meeting.other)])];
        if (one == other) continue;
        std::replace(groups.begin(), groups.end(), other, one);
        rills.push_back(trace(meeting.one, meeting.other));
    }
    return rills;
}

// How much water has collected in the places of a room, where its upper floor is of bare earth that is seen.
std::vector<float> water_of(const RoomModel& room, const Rings& rings) {
    constexpr int kPlaces = kTile / kRillStep;  // in a tile, across and down
    const CellGrid& grid = room.grid;
    const int columns = room.props.width, rows = room.props.height;
    std::vector<float> water(static_cast<size_t>(columns * rows * kPlaces * kPlaces), -1.0f);
    if (grid.matters.empty() || room.props.cells.empty()) return water;
    for (int row = 0; row < rows; row++) {
        for (int column = 0; column < columns; column++) {
            const size_t at = grid.at(column + kRim, row + kRim);
            const PropCell& here = room.props.cell(Props::kUpper, column, row);
            const GrowthLine* const line = line_of(here.grows);
            if (!(grid.cells[at] & kCellCover) || (grid.cells[at] & (kCellWall | kCellWay | kCellWater)) || here.prop.shape != Prop::kFlat) continue;
            if (!line && grid.matters[grid.cells.size() * CellGrid::kUpper + at] != Matter::kEarth) continue;
            for (int i = 0; i < kPlaces * kPlaces; i++) {
                const int across = i % kPlaces, down = i / kPlaces;
                const double x = (across + 0.5) * kStep, y = (down + 0.5) * kStep;
                if (line && line->has_grass(x, y, -1)) continue;
                water[static_cast<size_t>((row * kPlaces + down) * columns * kPlaces + column * kPlaces + across)] =
                    rings.water_at(static_cast<float>(room.props.x + column * kTile + x), static_cast<float>(room.props.y + row * kTile + y));
            }
        }
    }
    return water;
}

// Strips with some of the mud at both sides. u goes from -1 to 1 across them, and v along them. Red says how far it is to the next
// end, and green is a number of their own.
void lay(const Rill& rill, double left, double top, int number, std::vector<Corner>& corners) {
    constexpr double kHalf = 2.6, kEnd = 9;
    double length = 0, along = 0;
    for (size_t i = 0; i + 1 < rill.size(); i++) length += std::hypot(rill[i + 1].x - rill[i].x, rill[i + 1].y - rill[i].y);
    const uint32_t own = static_cast<uint32_t>(chance(number, static_cast<int>(rill.size()), 201) * 255) << 8;
    Corner last[2];
    for (size_t i = 0; i < rill.size(); i++) {
        const RillPlace &here = rill[i], &before = rill[i > 0 ? i - 1 : 0], &after = rill[std::min(i + 1, rill.size() - 1)];
        const double x = after.x - before.x, y = after.y - before.y, way = std::max(std::hypot(x, y), 0.01);
        if (i > 0) along += std::hypot(here.x - before.x, here.y - before.y);
        const uint32_t much = static_cast<uint32_t>(std::lround(std::clamp(std::min(along, length - along) / kEnd, 0.0, 1.0) * 255));
        Corner now[2];
        for (const int side : {0, 1}) {
            const double aside = (side * 2 - 1) * kHalf;
            now[side] = {static_cast<float>(left + here.x - y / way * aside), static_cast<float>(top + here.y + x / way * aside), 0, 0xff000000 | own | much,
                         static_cast<float>(side * 2 - 1), static_cast<float>(along)};
        }
        if (i > 0) corners.insert(corners.end(), {last[0], last[1], now[1], now[0]});
        last[0] = now[0];
        last[1] = now[1];
    }
}

}  // namespace

std::vector<Rill> find_rills(const std::vector<float>& water, int width, int height) { return LowGround(water, width, height).connect(); }

void Rills::close() {
    for (const Model& model : models_) {
        if (model.mesh) graphics_.remove_block(model.mesh);
    }
    models_.clear();
}

const Rills::Model* Rills::find(const RoomModel& room) const {
    const auto known = std::find_if(models_.begin(), models_.end(), [&](const Model& model) { return model.serial == room.serial; });
    return known == models_.end() ? nullptr : &*known;
}

bool Rills::prepare() {
    if (shaders_.noise().rgba.empty()) return false;
    bool has_found = false;
    rooms_.each([&](const RoomModel& room) {
        if (has_found || room.props.cells.empty() || find(room)) return;
        model_of(room);
        has_found = true;
    });
    return has_found;
}

const Rills::Model& Rills::model_of(const RoomModel& room) {
    if (const Model* const known = find(room)) return *known;
    constexpr size_t kMost = 4;  // rooms
    if (models_.size() == kMost) close();
    Rings rings;
    rings.read(&shaders_.noise());
    Model model;
    model.serial = room.serial;
    if (rings.ready()) {
        std::vector<Corner> corners;
        const std::vector<Rill> rills = find_rills(water_of(room, rings), room.props.width * kTile / kRillStep, room.props.height * kTile / kRillStep);
        for (size_t i = 0; i < rills.size(); i++) lay(rills[i], room.props.x, room.props.y, static_cast<int>(i), corners);
        model.quads = static_cast<uint32_t>(corners.size() / 4);
        if (model.quads > 0) model.mesh = graphics_.add_mesh(corners.data(), model.quads);
    }
    return models_.emplace_back(model);
}

void Rills::draw(const Frame& frame) {
    if (!frame.lighting.rain()) return;
    const Look look(graphics_, shaders_, frame);
    bool begun = false;
    rooms_.each([&](const RoomModel& room) {
        const Lighting::Room& light = frame.lighting.room(room.index);
        if (!light.rain || room.props.cells.empty()) return;
        const Model& model = model_of(room);
        if (!model.mesh) return;
        if (!begun) {
            graphics_.set_shader(shaders_[ShaderSet::kRill]);
            look.put_lamps();
            look.put_wind();
        }
        begun = true;
        look.put_room(light, room.present);
        graphics_.draw_mesh(model.mesh, 0, model.quads, graphics_.plain().texture);
    });
    if (begun) graphics_.set_shader(-1);
}

}  // namespace beyond
