#include "view/kept_shards.h"

#include <algorithm>
#include <cmath>
#include <utility>

#include "view/pot_shards.h"

namespace beyond {

namespace {

constexpr int kLeastOld = 30;  // steps. Before that they still change how they look (look_of)

double across_floor(const Vector& way) { return std::hypot(way.x, way.y); }

// It is free to go, and has some time for that.
void set_off(FlyingShard& piece, int age) {
    piece.rests = false;
    piece.calm = 0;
    piece.age = std::min(piece.age, age);
}

}  // namespace

int KeptShards::count() const {
    size_t all = lying_.size() + woken_.pieces.size();
    for (const Breakage& broken : flying_) all += broken.pieces.size();
    return static_cast<int>(all);
}

// Those that go lie far away from there, or are nothing but chips.
void KeptShards::make_place(const Vector& from, int most) {
    const int more = count() - most;
    if (more <= 0) return;
    constexpr double kChip = 1000;  // They go before all others, however near they are.
    std::vector<std::pair<double, size_t>> far;
    for (size_t i = 0; i < lying_.size(); i++) far.emplace_back(across_floor(lying_[i].piece.at - from) + (lying_[i].piece.body.is_chip ? kChip : 0), i);
    const size_t go = std::min(static_cast<size_t>(more), far.size());
    std::partial_sort(far.begin(), far.begin() + static_cast<ptrdiff_t>(go), far.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
    for (size_t i = 0; i < go; i++) lying_[far[i].second].piece.is_gone = true;
    lying_.erase(std::remove_if(lying_.begin(), lying_.end(), [](const Lying& one) { return one.piece.is_gone; }), lying_.end());
    version_++;
}

void KeptShards::add(Breakage broken, bool fine) {
    const Vector from = broken.from;
    flying_.push_back(std::move(broken));
    make_place(from, most_of(fine));
}

void KeptShards::wake(size_t number) {
    woken_.pieces.push_back(std::move(lying_[number].piece));
    woken_.pieces.back().known = 0;  // Since it lies there something else may stand beside it.
    if (number + 1 < lying_.size()) lying_[number] = std::move(lying_.back());
    lying_.pop_back();
    version_++;
}

void KeptShards::keep_free(const std::vector<Vector>& places) {
    constexpr double kNear = 0.5;
    constexpr int kSoon = 40;
    for (size_t i = lying_.size(); i-- > 0;) {
        const FlyingShard& piece = lying_[i].piece;
        const bool is_there = std::any_of(places.begin(), places.end(), [&](const Vector& there) { return across_floor(piece.at - there) < Breakage::reach_of(piece) - kNear; });
        if (!is_there) continue;
        wake(i);
        set_off(woken_.pieces.back(), kSoon);
    }
    for (Breakage& broken : flying_) broken.treasures = places;
    woken_.treasures = places;
}

void KeptShards::push(double x, double y, bool low) {
    constexpr double kReach = 4.6, kWide = 0.35, kFast = 0.26, kHeavy = 0.7, kLow = 1.5, kNorth = 1.25, kTurns = 0.10;  // One sees his feet from above, so they are wider than deep.
    constexpr int kSoon = 40;  // It does not go on for long.
    const auto meets = [&](const FlyingShard& piece) {
        const Vector away{piece.at.x - x, (piece.at.y - y) * kNorth, 0};
        return piece.is_low == low && piece.low < kLow && length(away) < kReach + kWide * piece.body.far;
    };
    for (size_t i = lying_.size(); i-- > 0;) {
        if (meets(lying_[i].piece)) wake(i);
    }
    const auto kick = [&](Breakage& broken) {
        for (FlyingShard& piece : broken.pieces) {
            if (piece.is_gone || piece.waits > 0 || !meets(piece)) continue;
            Vector away{piece.at.x - x, (piece.at.y - y) * kNorth, 0};
            if (length(away) < 0.3) away = {std::cos(piece.at.x * 7), std::sin(piece.at.x * 7), 0};
            const double fast = kFast * (kReach + kWide * piece.body.far - length(away)) * (piece.body.is_large ? kHeavy : 1);
            const Vector goes = unit(away) * fast;
            const double turns = (goes.x - goes.y > 0 ? kTurns : -kTurns) * std::min(fast, 1.0);
            piece.goes.x += (goes.x - piece.goes.x) * 0.5;
            piece.goes.y += (goes.y - piece.goes.y) * 0.5;
            piece.whirls.z += (turns - piece.whirls.z) * 0.5;
            set_off(piece, kSoon);
        }
    };
    kick(woken_);
    for (Breakage& broken : flying_) {
        if (broken.age() > kSoon / 4) kick(broken);  // What still falls does so whoever stands there.
    }
}

void KeptShards::blow(double x, double y, double much) {
    constexpr double kFar = 46, kFast = 1.7, kUp = 1.1, kTurns = 0.16, kSoot = 0.8;
    const auto far_of = [&](const FlyingShard& piece) { return std::hypot(piece.at.x - x, piece.at.y - y); };
    for (size_t i = lying_.size(); i-- > 0;) {
        if (far_of(lying_[i].piece) < kFar) wake(i);
    }
    for (FlyingShard& piece : woken_.pieces) {
        const double far = far_of(piece), strong = much * (1 - far / kFar);
        if (strong <= 0) continue;
        const Vector way = unit({piece.at.x - x, piece.at.y - y + 0.01, 0});
        const double own = std::fabs(std::sin(piece.at.x * 5 + piece.at.y * 3));  // each another one
        piece.goes = way * (kFast * strong * (0.7 + 0.6 * own)) + Vector{0, 0, kUp * strong * (0.6 + 0.8 * own)};
        piece.whirls = cross(Vector{0, 0, 1}, way) * (kTurns * strong) + Vector{0, 0, kTurns * strong * (own - 0.5)};
        piece.soot = std::max(piece.soot, kSoot * strong);
        set_off(piece, 0);
    }
}

// What comes down does not lie down on what lies there already.
bool KeptShards::leave_the_others(Breakage& broken) const {
    constexpr double kLow = 1.2, kWide = 0.62;
    bool has_moved = false;
    for (FlyingShard& piece : broken.pieces) {
        if (piece.is_gone || piece.waits > 0 || piece.low > kLow || piece.is_leaving) continue;
        for (const Lying& other : lying_) {
            if (std::fabs(piece.floor - other.piece.floor) > kLow) continue;
            const double wide = (piece.body.far + other.piece.body.far) * kWide;
            if (std::fabs(piece.at.x - other.piece.at.x) < wide && std::fabs(piece.at.y - other.piece.at.y) < wide) has_moved = Breakage::give_way(piece, other.piece.at.x, other.piece.at.y, wide) || has_moved;
        }
    }
    return has_moved;
}

void KeptShards::lie_down(FlyingShard& piece) {
    Lying& one = lying_.emplace_back();
    add_lying(piece, look_of(piece), one.corners);
    one.shade = shade_of(piece, {piece.at, piece.turn});
    one.piece = std::move(piece);
    one.piece.was = {one.piece.at, one.piece.turn};
}

void KeptShards::look_again() {
    for (Lying& one : lying_) {
        one.corners.clear();
        add_lying(one.piece, look_of(one.piece), one.corners);
    }
    version_++;
}

void KeptShards::step(const Breakage::Ground& ground) {
    landing_ = {};
    sunk_.clear();
    bool may_lie = true;  // Only those of one thing in a step: that takes longer than all else, and nobody sees a difference.
    const auto go_on = [&](Breakage& broken) {
        broken.step(ground);
        for (const FlyingShard& piece : broken.pieces) {
            const double hard = piece.rings > 0 ? piece.meets * std::cbrt(piece.body.weight) : 0;
            if (hard > landing_.hard) landing_ = {hard, piece.body.weight, piece.rings};
            if (piece.under == 1) sunk_.push_back({{piece.at.x, piece.at.y, piece.floor}, piece.body.weight, piece.is_low});
        }
        if (leave_the_others(broken)) broken.stay_out(ground);
        broken.pieces.erase(std::remove_if(broken.pieces.begin(), broken.pieces.end(), [](const FlyingShard& piece) { return piece.is_gone; }), broken.pieces.end());
        const bool is_done = may_lie && broken.rests() && std::all_of(broken.pieces.begin(), broken.pieces.end(), [](const FlyingShard& piece) { return piece.old >= kLeastOld; });
        if (!is_done) return false;
        may_lie = false;
        // All at once, because whoever draws them has to do that anew then.
        for (FlyingShard& piece : broken.pieces) lie_down(piece);
        if (!broken.pieces.empty()) version_++;
        broken.pieces.clear();
        return true;
    };
    flying_.erase(std::remove_if(flying_.begin(), flying_.end(), go_on), flying_.end());
    if (!woken_.pieces.empty()) go_on(woken_);
}

}  // namespace beyond
