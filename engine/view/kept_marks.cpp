#include "view/kept_marks.h"

#include <algorithm>
#include <cmath>

namespace beyond {

namespace {

constexpr float kMelts = 780, kDries = 380;         // steps until frost is water, and until that is gone, too
constexpr float kPrintDries = 540;                  // and the print of a wet boot
constexpr float kGoes = 150;                        // and until a mark is gone that has to make room for another one
constexpr float kPushed = 5, kFar = 46;             // pixels: so far a foot keeps pieces away, and so far a blast throws them
constexpr float kSame = 6;                          // What is nearer than that is on the same place,
constexpr float kSameStep = 1.6f;                   // and of steps in dust this
constexpr int kWaits = 20;                          // pictures that such a step waits for the next one, where several of them are painted at once
constexpr int kTogether = 1 << 13;                  // pixels of one part that is painted at once

}  // namespace

int KeptMarks::most_of(GroundMark::Kind kind, Quality quality) {
    const bool is_smallest = quality == Quality::kSmallest;
    switch (kind) {
        case GroundMark::kStep: return 256;  // One sees where he has been, in every quality.
        case GroundMark::kSoot: return is_smallest ? 8 : 12;
        case GroundMark::kPrint: return is_smallest ? 0 : 8;
        case GroundMark::kFrost: return is_smallest ? 4 : 10;
        case GroundMark::kStubble: return is_smallest ? 0 : 36;
        case GroundMark::kCrumbs: return is_smallest ? 0 : 24;
        case GroundMark::kPiece: return is_smallest ? 24 : 44;
    }
    return 0;
}

// This part of the picture is to be painted anew. Parts that lie over each other become one, unless that would be a large one.
void KeptMarks::spoil(const GroundArea& area) {
    GroundArea all = area;
    for (size_t i = stale_.size(); i-- > 0;) {
        const GroundArea both = all.with(stale_[i]);
        if (!all.meets(stale_[i]) || both.width() * both.height() > kTogether) continue;
        all = both;
        stale_.erase(stale_.begin() + static_cast<ptrdiff_t>(i));
    }
    stale_.push_back(all);
}

void KeptMarks::add(const GroundMark& mark, Quality quality, int now) {
    // On the same place it only gets stronger again. Each piece, each print and what one thing left of crumbs is one of its own.
    const bool is_one = mark.kind == GroundMark::kPiece || mark.kind == GroundMark::kPrint || mark.kind == GroundMark::kCrumbs;
    if (mark.kind == GroundMark::kStep) {
        together_ = is_full(quality) ? 1 : 3;
        // Where he sets his foot down once more nothing changes.
        const auto same = std::find_if(kept_.begin(), kept_.end(), [&](const Kept& kept) {
            return kept.mark.kind == mark.kind && !kept.leaves && std::hypot(kept.mark.x - mark.x, kept.mark.y - mark.y) < kSameStep && std::cos(kept.mark.turn - mark.turn) > 0.7f;
        });
        if (same != kept_.end()) {
            same->since = now;
            return;
        }
    }
    for (Kept& kept : kept_) {
        if (is_one || mark.kind == GroundMark::kStep || kept.mark.kind != mark.kind || std::hypot(kept.mark.x - mark.x, kept.mark.y - mark.y) > kSame) continue;
        kept.full = std::max(kept.full, mark.much);
        kept.mark.size = std::max(kept.mark.size, mark.size);
        kept.mark.melted = kept.goes = 0;
        kept.since = now;
        kept.leaves = false;
        is_busy_ = true;
        return;
    }
    if (most_of(mark.kind, quality) == 0) return;
    make_place(mark.kind, quality);
    Kept& kept = kept_.emplace_back();
    kept.mark = mark;
    kept.full = mark.much;
    kept.since = now;
    is_busy_ = true;
}

void KeptMarks::burn(const GroundMark& mark, float much, Quality quality, int now) {
    constexpr float kFirst = 0.16f, kInStep = 0.018f, kMost = 0.78f, kAll = 0.01f;
    const auto here = std::find_if(kept_.begin(), kept_.end(), [&](const Kept& kept) {
        return kept.mark.kind == GroundMark::kSoot && !kept.leaves && std::hypot(kept.mark.x - mark.x, kept.mark.y - mark.y) < kSame;
    });
    if (here != kept_.end()) {
        if (here->full >= kMost - kAll) return;
        here->full += (kMost - here->full) * (1 - std::exp(-much * kInStep));  // most of it in the first second
        is_busy_ = true;
        return;
    }
    GroundMark begun = mark;
    begun.much = kFirst;
    add(begun, quality, now);
}

void KeptMarks::make_place(GroundMark::Kind kind, Quality quality) {
    Kept* oldest = nullptr;
    int count = 1;
    for (Kept& kept : kept_) {
        if (kept.mark.kind != kind || kept.leaves) continue;
        count++;
        if (!oldest || kept.since < oldest->since) oldest = &kept;
    }
    if (count > most_of(kind, quality)) oldest->leaves = true;
}

void KeptMarks::blow(float x, float y, float much) {
    constexpr float kFast = 3.4f;
    for (Kept& kept : kept_) {
        const float across = kept.mark.x - x, down = kept.mark.y - y, far = std::hypot(across, down);
        if (kept.mark.kind != GroundMark::kPiece || far > kFar || far < 0.5f) continue;
        const float fast = kFast * much * (1 - far / kFar);
        kept.across += across / far * fast;
        kept.down += down / far * fast;
        is_busy_ = true;
    }
}

void KeptMarks::push(float x, float y) {
    for (Kept& kept : kept_) {
        if (kept.mark.kind != GroundMark::kPiece) continue;
        const float across = kept.mark.x - x, down = (kept.mark.y - y) * 1.3f, far = std::hypot(across, down);
        if (far >= kPushed) continue;
        const float fast = 0.30f * (kPushed - far), way = std::max(far, 0.5f);
        kept.across += (across / way * fast - kept.across) * 0.5f;
        kept.down += (down / way * fast - kept.down) * 0.5f;
        if (far < 0.5f) kept.across += 0.4f * std::cos(kept.mark.turn), kept.down += 0.4f * std::sin(kept.mark.turn);
        is_busy_ = true;
    }
}

// It goes on along a wall, and stops in a corner.
void KeptMarks::slide(Kept& piece, const IsFree& is_free) {
    constexpr float kStops = 0.05f, kKept = 0.84f, kEdge = 1.6f;
    if (std::hypot(piece.across, piece.down) < kStops) {
        piece.across = piece.down = 0;
        return;
    }
    const auto can_go = [&](float across, float down) {
        const auto ahead = [&](float way) { return way > 0 ? kEdge : way < 0 ? -kEdge : 0; };
        return is_free(piece.mark.x + across + ahead(across), piece.mark.y + down + ahead(down));
    };
    if (!can_go(piece.across, 0)) piece.across = 0;
    if (!can_go(0, piece.down)) piece.down = 0;
    if (piece.across != 0 && piece.down != 0 && !can_go(piece.across, piece.down)) piece.down = 0;
    piece.mark.x += piece.across;
    piece.mark.y += piece.down;
    piece.mark.turn += 0.16f * (piece.across - piece.down);
    piece.across *= kKept;
    piece.down *= kKept;
}

void KeptMarks::step(int now, const IsFree& is_free) {
    for (Kept& kept : kept_) {
        if (kept.leaves) kept.goes = std::min(kept.goes + 1 / kGoes, 1.0f);
        if (kept.mark.kind == GroundMark::kPrint) kept.goes = std::min(kept.goes + 1 / kPrintDries, 1.0f);
        if (kept.mark.kind == GroundMark::kFrost) {
            const float age = static_cast<float>(now - kept.since);
            kept.mark.melted = age < kMelts ? age / kMelts : 1 + (age - kMelts) / kDries;
        }
        if (is_free && (kept.across != 0 || kept.down != 0)) slide(kept, is_free);
    }
}

void KeptMarks::look_over() {
    constexpr float kMuch = 0.09f, kMelted = 0.045f, kMoved = 0.3f;
    const auto changed = [&](const GroundMark& mark) {
        if (mark.kind == GroundMark::kSoot) soot_ = soot_.with(mark.area());
    };
    // A small part of a picture costs a weak device nearly as much as a large one, so some steps of the player come into it together.
    const auto steps = std::count_if(kept_.begin(), kept_.end(), [](const Kept& kept) { return kept.is_new && kept.mark.kind == GroundMark::kStep; });
    const bool are_few = steps > 0 && steps < together_ && ++waited_ < kWaits;
    if (!are_few) waited_ = 0;
    for (Kept& kept : kept_) {
        GroundMark& mark = kept.mark;
        if (are_few && kept.is_new && mark.kind == GroundMark::kStep) continue;
        mark.much = kept.full * (1 - kept.goes);
        const bool is_other = std::fabs(mark.much - kept.laid.much) > kMuch || std::fabs(mark.melted - kept.laid.melted) > kMelted || mark.size != kept.laid.size ||
            std::hypot(mark.x - kept.laid.x, mark.y - kept.laid.y) > kMoved;
        if (!kept.is_new && !is_other) continue;
        spoil(kept.is_new ? mark.area() : mark.area().with(kept.laid.area()));
        kept.laid = mark;
        kept.is_new = false;
        changed(mark);
    }
    kept_.erase(std::remove_if(kept_.begin(), kept_.end(), [&](const Kept& kept) {
        const bool is_gone = kept.goes >= 1 || kept.mark.melted >= 2;
        if (!is_gone) return false;
        spoil(kept.laid.area());
        changed(kept.laid);
        return true;
    }), kept_.end());
    is_busy_ = std::any_of(kept_.begin(), kept_.end(), [](const Kept& kept) {
        return kept.is_new || kept.leaves || kept.mark.kind == GroundMark::kFrost || kept.mark.kind == GroundMark::kPrint || kept.across != 0 || kept.down != 0;
    });
}

GroundArea KeptMarks::take_stale() {
    const GroundArea area = stale_.back();
    stale_.pop_back();
    return area;
}

void KeptMarks::find(const GroundArea& area, std::vector<GroundMark>& marks) const {
    marks.clear();
    for (const Kept& kept : kept_) {
        if (!kept.is_new && kept.laid.area().meets(area)) marks.push_back(kept.laid);
    }
    std::stable_sort(marks.begin(), marks.end(), [](const GroundMark& a, const GroundMark& b) { return a.kind < b.kind; });
}

void KeptMarks::lay_again() {
    stale_.clear();
    for (const Kept& kept : kept_) {
        if (!kept.is_new) spoil(kept.laid.area());
    }
}

GroundArea KeptMarks::take_soot() {
    const GroundArea area = soot_;
    soot_ = {};
    return area;
}

}  // namespace beyond
