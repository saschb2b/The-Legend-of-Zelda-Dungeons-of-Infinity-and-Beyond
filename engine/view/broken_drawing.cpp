#include "view/broken_drawing.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <tuple>

#include "view/matter.h"
#include "view/pot_shards.h"

namespace beyond {

namespace {

constexpr double kInfinity = std::numeric_limits<double>::infinity();

// Where the turn of a piece is that lies on something: after that, and after whoever stands on it further to the north. A pot keeps so much away from its foot.
double row_of(const FlyingShard& piece, const Vector& at) {
    constexpr double kBefore = 2.5;
    return piece.order > FlyingShard::kAnywhere ? std::max(piece.order, at.y + kBefore) : -kInfinity;
}

}  // namespace

void BrokenDrawing::close() {
    for (int* const mesh : {&lying_mesh_, &flying_mesh_}) {
        if (*mesh) graphics_.remove_block(*mesh);
        *mesh = 0;
    }
    bone_.close();
    scenes_.clear();
    known_.clear();
    lying_.clear();
    runs_.clear();
    flying_.clear();
    at_ = end_ = 0;
}

// What follows on its own kind is drawn together with it, unless it is so much nearer that it is blurred less.
void BrokenDrawing::add_to(std::vector<Run>& runs, const Run& next) {
    constexpr double kAlike = 24;
    if (!runs.empty()) {
        Run& last = runs.back();
        const bool follows = last.part == next.part && last.row == next.row && last.room == next.room && last.shows == next.shows && last.mesh == next.mesh && last.first + last.count == next.first;
        if (follows && std::fabs(next.y - last.from) < kAlike) {
            last.count += next.count;
            last.has_glass = last.has_glass || next.has_glass;
            last.y = (last.from + next.y) / 2;
            return;
        }
    }
    runs.push_back(next);
    runs.back().from = next.y;
}

// --- Whose turn it is ------------------------------------------------------------------------------------------------

// It stays where it is, so this is only asked again when there are other rooms in the picture.
void BrokenDrawing::find_scenery() {
    constexpr double kAfter = 0.5, kBelow = 16;
    std::vector<std::pair<int, int>> now;
    double top = kInfinity, bottom = -kInfinity;
    rooms_.each([&](const RoomModel& model) {
        now.emplace_back(model.serial, model.meadow_mesh);
        top = std::min(top, static_cast<double>(model.top)), bottom = std::max(bottom, static_cast<double>(model.bottom));
    });
    if (now == scenes_) return;
    scenes_ = std::move(now);
    for (int part = 0; part < kParts; part++) {
        const Meadow::Layer layer = part == kUpper ? Meadow::kOnUpper : Meadow::kOnLower;
        const RoomModels::Which which = part == kLower ? RoomModels::kPlain : part == kLowerTall ? RoomModels::kTall : RoomModels::kEvery;
        scenery_[part].clear();
        for (double row = std::floor(top / kTile) * kTile; row < bottom + kBelow; row += Props::kRow) {
            // Grass grows in all rows, so that is only taken tile by tile.
            const bool has_grass = std::fmod(row, kTile) == 0 && rooms_.has_meadow(layer, which, row - kTile, row);
            if (has_grass || has_scenery(part, row, row + Props::kRow)) scenery_[part].push_back(row + kAfter);
        }
    }
}

bool BrokenDrawing::has_scenery(int part, double from, double to) const {
    const RoomModels::Which which = part == kLower ? RoomModels::kPlain : part == kLowerTall ? RoomModels::kTall : RoomModels::kEvery;
    for (const Props::Group group : {Props::kOnLower, Props::kReachingUp, Props::kOnUpper}) {
        if (part == kUpper ? group == Props::kOnLower : group == Props::kOnUpper || (part == kLower && group == Props::kReachingUp)) continue;
        if (rooms_.has_props(group, which, from, to) || rooms_.has_props(group, which, from, to, Props::kPlants)) return true;
    }
    return false;
}

void BrokenDrawing::find_things(const Frame& frame) {
    for (std::vector<double>& rows : things_) rows.clear();
    for (const Stand& stand : frame.stands) {
        if (stand.is_painted() || (stand.level != kLevelLower && stand.level != kLevelUpper)) continue;
        std::vector<double>& rows = things_[part_of(stand.level == kLevelLower, stand.tall)];
        const double row = std::floor(stand.spot.order + 4) + 1;  // as each_from_the_back has it
        if (rows.empty() || row > rows.back()) rows.push_back(row);
    }
}

// Right after the last thing behind it, so all that lie between two things have their turn together.
double BrokenDrawing::turn_of(int part, double row) const {
    if (around_) return 0;
    const auto last_of = [row](const std::vector<double>& rows) {
        const auto after = std::upper_bound(rows.begin(), rows.end(), row);
        return after == rows.begin() ? -kInfinity : *std::prev(after);
    };
    return std::max(last_of(scenery_[part]), last_of(things_[part]));
}

// --- What lies there -------------------------------------------------------------------------------------------------

void BrokenDrawing::lay(const BrokenThings& things) {
    std::vector<Known> now;
    std::vector<std::pair<const BrokenThings::Room*, const RoomModel*>> seen;
    rooms_.each([&](const RoomModel& model) {
        for (const BrokenThings::Room& room : things.rooms()) {
            if (room.index != model.index || room.shards.lying().empty()) continue;
            now.push_back({room.index, model.serial, room.shards.version()});
            seen.emplace_back(&room, &model);
        }
    });
    if (now == known_) return;
    known_ = now;
    lying_.clear();
    std::vector<Lies> all;
    for (const auto& [room, model] : seen) {
        for (const KeptShards::Lying& one : room->shards.lying()) {
            const bool is_low = one.piece.is_low;
            // What is on the floor lies under everybody's feet.
            all.push_back({&one, model, part_of(is_low, model->relief.tall), row_of(one.piece, one.piece.at)});
        }
    }
    std::sort(all.begin(), all.end(), [](const Lies& a, const Lies& b) {
        const auto key = [](const Lies& one) { return std::make_tuple(one.part, one.row, one.room->index, one.one->piece.at.y, one.one->piece.at.x); };
        return key(a) < key(b);
    });
    if (all.empty()) return;
    if (!lying_mesh_) lying_mesh_ = graphics_.add_mesh(nullptr, 0);
    corners_.clear();
    for (const Lies& lies : all) {
        const std::vector<Corner>& corners = lies.one->corners;
        Run run;
        run.part = lies.part, run.row = lies.row, run.room = lies.room, run.mesh = lying_mesh_;
        run.is_low = lies.one->piece.is_low, run.lies = true, run.shows = lies.one->piece.shows, run.has_glass = lies.one->piece.body.glass != Shard::kNone;
        run.x = lies.one->piece.at.x, run.y = lies.one->piece.at.y;
        run.first = static_cast<uint32_t>(corners_.size() / 4), run.count = static_cast<uint32_t>(corners.size() / 4);
        corners_.insert(corners_.end(), corners.begin(), corners.end());
        lying_.push_back(run);
    }
    graphics_.fill_mesh(lying_mesh_, corners_.data(), corners_.size() / 4);
}

// --- What is on its way ----------------------------------------------------------------------------------------------

void BrokenDrawing::let_fly(const Frame& frame, const BrokenThings& things, float early) {
    constexpr double kBefore = 5, kLow = 3;  // What flies is in front of whoever stands in its row, and what is on the floor lies under his feet.
    flying_.clear();
    const auto shown = static_cast<double>(early);
    const TiltedCamera::Way at = frame.camera.eye();
    const Vector eye{static_cast<double>(at.x), static_cast<double>(at.y), static_cast<double>(at.z)};
    rooms_.each([&](const RoomModel& model) {
        for (const BrokenThings::Room& room : things.rooms()) {
            if (room.index != model.index || !room.shards.is_busy()) continue;
            const auto add = [&](const Breakage& broken) {
                const bool is_whole = broken.age() < Breakage::kTogether && broken.order > FlyingShard::kAnywhere;
                for (const FlyingShard& piece : broken.pieces) {
                    if (piece.is_gone) continue;
                    Flying& one = flying_.emplace_back();
                    one.piece = &piece;
                    one.room = &model;
                    one.place = piece.seen(shown);
                    one.part = part_of(piece.is_low, model.relief.tall);
                    one.row = is_whole ? broken.order + kBefore : std::max(one.place.at.y + kBefore * std::clamp(piece.low / kLow, 0.0, 1.0), row_of(piece, one.place.at));
                    one.far = length(eye - one.place.at);
                }
            };
            for (const Breakage& broken : room.shards.flying()) add(broken);
            add(room.shards.woken());
        }
    });
    if (flying_.empty()) return;
    for (Flying& one : flying_) one.row = turn_of(one.part, one.row);
    std::sort(flying_.begin(), flying_.end(), [](const Flying& a, const Flying& b) {
        return std::make_tuple(a.part, a.row, a.room->index, -a.far) < std::make_tuple(b.part, b.row, b.room->index, -b.far);
    });
    if (!flying_mesh_) flying_mesh_ = graphics_.add_mesh(nullptr, 0);
    corners_.clear();
    for (const Flying& one : flying_) {
        Run run;
        run.part = one.part, run.row = one.row, run.room = one.room, run.mesh = flying_mesh_;
        run.is_low = one.piece->is_low, run.shows = one.piece->shows, run.has_glass = one.piece->body.glass != Shard::kNone;
        run.x = one.place.at.x, run.y = one.place.at.y;
        run.first = static_cast<uint32_t>(corners_.size() / 4);
        add_flying(one.piece->body, one.place, look_of(*one.piece), eye, corners_);
        run.count = static_cast<uint32_t>(corners_.size() / 4) - run.first;
        if (run.count > 0) add_to(runs_, run);
    }
    graphics_.fill_mesh(flying_mesh_, corners_.data(), corners_.size() / 4);
}

// --- One after the other ---------------------------------------------------------------------------------------------

void BrokenDrawing::begin(const Frame& frame, float early) {
    runs_.clear();
    at_ = end_ = 0;
    if (!frame.broken || frame.kinds) return;
    if (frame.broken->rooms().empty()) return known_.clear(), lying_.clear();  // All rooms are clean, and what breaks from now on is something else.
    lay(*frame.broken);
    around_ = frame.camera.is_around();
    if (!around_) find_scenery(), find_things(frame);
    for (Run lies : lying_) {
        lies.row = turn_of(lies.part, lies.row);
        add_to(runs_, lies);
    }
    let_fly(frame, *frame.broken, early);
    std::stable_sort(runs_.begin(), runs_.end(), [](const Run& a, const Run& b) { return a.part != b.part ? a.part < b.part : a.row < b.row; });
}

void BrokenDrawing::start(int level, RoomModels::Which which) {
    at_ = end_ = 0;
    if (level != kLevelLower && level != kLevelUpper) return;
    const int part = part_of(level == kLevelLower, which == RoomModels::kTall);
    while (at_ < runs_.size() && runs_[at_].part < part) at_++;
    end_ = at_;
    while (end_ < runs_.size() && runs_[end_].part == part) end_++;
}

double BrokenDrawing::next() const { return at_ < end_ ? runs_[at_].row : kInfinity; }

const BrokenDrawing::Run* BrokenDrawing::take(double until) { return at_ < end_ && runs_[at_].row <= until ? &runs_[at_++] : nullptr; }

}  // namespace beyond
