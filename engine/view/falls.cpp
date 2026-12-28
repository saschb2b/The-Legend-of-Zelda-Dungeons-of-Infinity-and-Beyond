#include "view/falls.h"

#include <algorithm>
#include <cmath>
#include <limits>

#include "view/hall.h"
#include "view/shader_tools.h"
#include "view/water.h"

namespace beyond {

namespace {

constexpr double kMistBeside = 20, kMistHigh = 44;  // so far the mist of a fall reaches to both sides and up. The shader knows it as well
constexpr float kWhiteFoam = 0.70f, kGreenFoam = 0.12f;  // how white its foam is. The water of the mines is green also where it is full of air

// The last row that is still on top of the wall.
size_t find_edge(const std::vector<FallRow>& rows) {
    size_t edge = 0;
    while (edge + 1 < rows.size() && rows[edge + 1].z > rows[0].z - 0.5) edge++;
    return edge;
}

// How far behind that it comes out of what rises over the wall there. 0: nothing does
double behind_edge(const RoomModel* room) { return room && room->hall ? room->hall->springs : 0; }

}  // namespace

// What falls is the faster the deeper it has fallen, and goes on to the south as it was.
double throw_out(std::vector<FallRow>& rows, double foot) {
    if (rows.empty()) return 0;
    const size_t edge = find_edge(rows);
    const double further = foot - rows.back().y, top = rows[edge].z, deep = top - rows.back().z;
    if (further <= 0 || deep <= 0) return 0;
    for (size_t i = edge + 1; i < rows.size(); i++) rows[i].y += further * std::sqrt((top - rows[i].z) / deep);
    return further;
}

void measure(std::vector<FallRow>& rows) {
    if (rows.size() < 2) return;
    for (size_t i = 0; i + 1 < rows.size(); i++) {
        const double down = rows[i + 1].y - rows[i].y, fallen = rows[i].z - rows[i + 1].z, length = std::hypot(down, fallen) + 0.001;
        rows[i].south = fallen / length;
        rows[i].up = down / length;
        rows[i + 1].along = rows[i].along + length;
    }
    rows.back().south = rows[rows.size() - 2].south;
    rows.back().up = rows[rows.size() - 2].up;
    const double before = rows[find_edge(rows)].along;
    for (FallRow& row : rows) row.along -= before;
}

void Falls::close() {
    for (const Model& model : models_) graphics_.remove_block(model.mesh);
    models_.clear();
}

void Falls::update(const std::vector<Fall>& falls) {
    const auto is_same = [](const Model& model, const Fall& fall) {
        return model.fall.x == fall.x && model.fall.y == fall.y && model.fall.wide == fall.wide && model.fall.tall == fall.tall && model.fall.green == fall.green;
    };
    if (version_ == rooms_.version() && models_.size() == falls.size() && std::equal(models_.begin(), models_.end(), falls.begin(), is_same)) return;
    version_ = rooms_.version();
    close();
    for (const Fall& fall : falls) models_.push_back(build(fall));
}

// From a stream on top of the wall over its edge down to the water. Through a meadow it comes from far, in a cave out of the dark.
std::vector<FallRow> Falls::find_rows(const Fall& fall, const RoomModel* room) const {
    constexpr int kStep = 4, kMostRows = 56;               // of the flat picture, and how many of them at most
    constexpr double kDeepest = 40, kDawn = 8;             // its edge is not further down, and it comes out of nothing
    const bool from_meadow = room && room->relief.meadow, tall = room && room->relief.tall;
    const double middle = fall.x + fall.wide / 2;
    std::vector<FallRow> rows;
    for (double row = fall.y; static_cast<int>(rows.size()) < kMostRows; row += kStep) {
        Walls::Place at;
        if (!rooms_.find_place(middle, row, tall, at)) {
            if (rows.empty() && row < fall.y + kDeepest) continue;
            at = {middle, row, rooms_.height_at(middle, row, true)};
        }
        if (rows.empty()) {
            const double land = from_meadow ? room->uplands.top : 0, behind = land > 0 ? at.y - room->top + land : from_meadow ? 96 : 0;
            rows.push_back({at.y - behind - kDawn, at.z});
            if (from_meadow) rows.push_back({at.y - behind, at.z});
        }
        rows.push_back({at.y, at.z});
        if (at.z <= kLowerFloor + 0.01) break;
    }
    const double springs = behind_edge(room);
    if (springs > 0 && !rows.empty()) {
        const size_t edge = find_edge(rows);
        const FallRow lip = rows[edge];
        rows.erase(rows.begin(), rows.begin() + static_cast<std::ptrdiff_t>(edge));
        rows.insert(rows.begin(), {{lip.y - springs - kDawn, lip.z}, {lip.y - springs, lip.z}});
    }
    return rows;
}

Falls::Model Falls::build(const Fall& fall) const {
    constexpr double kBefore = 1.2, kThick = 2.6, kEdge = 12;        // so far it stands off the wall, more in its middle, and so far down its edge reaches
    constexpr double kInto = 4, kStrays = 5;                         // it dives in, and to both sides of it is wet rock with single threads. The shader knows it as well
    const double middle = fall.x + fall.wide / 2;
    const RoomModel* const room = rooms_.room_at(middle, fall.y + 24);
    const bool tall = room && room->relief.tall;
    std::vector<FallRow> rows = find_rows(fall, room);
    Model model;
    model.fall = fall;
    model.tall = tall;
    model.springs = behind_edge(room) > 0;
    if (rows.size() < 2) return model;
    throw_out(rows, fall.y + fall.tall + kFallFoam * 2 / 3);
    model.foot = rows.back().y;
    rows.back().y += kInto;
    measure(rows);
    model.length = static_cast<float>(rows.back().along);
    std::vector<Corner> corners;
    const int columns = std::clamp(static_cast<int>(fall.wide / kTile), 3, 12);
    const auto add_corner = [&](int column, size_t number) {
        const FallRow &row = rows[number], &last = rows[number > 0 ? number - 1 : 0];
        const double part = static_cast<double>(column) / columns, aside = part * 2 - 1, faces = (row.south + last.south) / 2, lies = (row.up + last.up) / 2;
        const double off = kBefore + kThick * (1 - aside * aside) * std::clamp(row.along / 6 + 0.3, 0.0, 1.0);
        const double across = part * (fall.wide + 2 * kStrays) - kStrays;
        corners.push_back({static_cast<float>(fall.x + across), static_cast<float>(row.y + faces * off), static_cast<float>(row.z + lies * std::min(off, 1.5) + 0.3),
                           body_colour(aside * 0.45, faces * 0.9, 0, number == 0 ? 127 : 0), static_cast<float>(across), static_cast<float>(row.along)});
    };
    for (int part = kStanding; part < kParts; part++) {
        model.first[part] = static_cast<uint32_t>(corners.size() / 4);
        for (size_t i = 0; i + 1 < rows.size(); i++) {
            const bool is_upper = !tall && rows[i + 1].z >= -0.01, is_edge = rows[i].z > rows[0].z - kEdge, is_stream = rows[i].along < 0;
            if (part == kOverEdge ? !is_edge : is_stream || is_upper != (part == kAtUpper)) continue;
            for (int column = 0; column < columns; column++) {
                add_corner(column, i);
                add_corner(column + 1, i);
                add_corner(column + 1, i + 1);
                add_corner(column, i + 1);
            }
        }
        if (part != kStanding) continue;
        // The foam around its foot, and what the water takes along
        const double half = fall.wide / 2 + 14, y = rows.back().y, z = rows.back().z + 0.2, above = -10, below = 70;
        const double around[4][2] = {{-half, above}, {half, above}, {half, below}, {-half, below}};
        for (const auto& [across, down] : around) {
            corners.push_back({static_cast<float>(middle + across), static_cast<float>(y + down), static_cast<float>(z), body_colour(0, 0, 0, 255),
                               static_cast<float>(across), static_cast<float>(down)});
        }
        // The mist over it, in which it disappears
        const double wide = fall.wide / 2 + kMistBeside;
        const double mist[4][2] = {{-wide, kMistHigh}, {wide, kMistHigh}, {wide, 0}, {-wide, 0}};
        for (const auto& [across, up] : mist) {
            corners.push_back({static_cast<float>(middle + across), static_cast<float>(y + 1), static_cast<float>(z + up), body_colour(0, 0, 0, 190),
                               static_cast<float>(across), static_cast<float>(up)});
        }
    }
    model.first[kParts] = static_cast<uint32_t>(corners.size() / 4);
    model.mesh = graphics_.add_mesh(corners.data(), corners.size() / 4);
    return model;
}

void Falls::draw(const Frame& frame, Part part) const {
    draw_those(frame, part, [&](const Model& model) { return part != kOverEdge || !model.springs; });
}

void Falls::draw_springs(const Frame& frame) const {
    draw_those(frame, kOverEdge, [](const Model& model) { return model.springs; });
}

void Falls::leave_depths(const Frame& frame) const {
    const InDepth how(graphics_, Graphics::kTested | Graphics::kHiding);
    graphics_.set_colour_writes(false, false, false, false);
    for (const Part part : {kStanding, kAtUpper, kOverEdge}) draw_those(frame, part, [](const Model&) { return true; }, kOfSolid);
    graphics_.set_colour_writes(true, true, true, true);
}

double Falls::next(RoomModels::Which which, double done) const {
    double next = std::numeric_limits<double>::infinity();
    for (const Model& model : models_) {
        if (model.mesh && model.tall == (which == RoomModels::kTall) && model.foot > done) next = std::min(next, model.foot);
    }
    return next;
}

void Falls::draw_next(const Frame& frame, RoomModels::Which which, double done) const {
    const double foot = next(which, done);
    draw_those(frame, kStanding, [&](const Model& model) { return model.tall == (which == RoomModels::kTall) && model.foot == foot; });
}

template <typename Wanted>
void Falls::draw_those(const Frame& frame, Part part, Wanted&& wanted, float cut) const {
    const Look look(graphics_, shaders_, frame);
    bool begun = false;
    for (const Model& model : models_) {
        if (!wanted(model)) continue;
        const Fall& fall = model.fall;
        const TiltedCamera& camera = frame.camera;
        const uint32_t first = model.first[part], count = model.first[part + 1] - first;
        const bool seen = fall.x < camera.last_column(24) && fall.x + fall.wide > camera.first_column(24) &&
            fall.y < camera.south() + 40 && fall.y + fall.tall > camera.north() - 60;
        if (count == 0 || !seen) continue;
        if (!begun) {
            graphics_.set_shader(shaders_[ShaderSet::kFall]);
            look.put_lamps();
            look.put_patterns();
            put_texture(graphics_, "Water", water_.canvas(), Graphics::kFiltered);
            put(graphics_, "OnWater", water_.mapping(Water::kOnLower).numbers);
            put(graphics_, "Dense", frame.density.down);
            if (frame.camera.is_around()) put(graphics_, "CutAt", cut);
        }
        begun = true;
        const Lighting::Room& room = frame.lighting.room_at(fall.x + fall.wide / 2, fall.y + 24);
        const RoomModel* const place = rooms_.room_at(fall.x + fall.wide / 2, fall.y + 24);
        const float there = place && (place->relief.meadow || place->hall) ? place->present : 1;
        const bool rises = place && model.springs && part == kOverEdge;  // It goes out and dissolves with what it comes out of.
        const LiquidLook& liquid = look_of(fall.green ? Liquid::kGreen : Liquid::kBlue, place ? place->floor : 0, place && place->place.is_outdoors);
        look.put_room(room, there);
        put(graphics_, "Size", {static_cast<float>(fall.wide), model.length, frame.time, room.open});
        put(graphics_, "Left", {place && place->hall ? there * (rises ? place->above : 1) : 1, rises ? place->rises : 1});
        put(graphics_, "Deep", liquid.deep);
        put(graphics_, "Shallow", liquid.shallow);
        put(graphics_, "Web", {liquid.web[0], liquid.web[1], liquid.web[2], fall.green ? kGreenFoam : kWhiteFoam});
        graphics_.draw_mesh(model.mesh, first, count, graphics_.plain().texture);
    }
    if (begun) graphics_.set_shader(-1);
}

}  // namespace beyond
