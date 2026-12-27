#include "view/wood_form.h"

#include <utility>

#include "view/chance.h"

namespace beyond {

namespace {

double between(double from, double to, double part) { return from + (to - from) * part; }

// Softly changing numbers in space, from -1 to 1
double waves(const Vector& at, int which) {
    const double left = std::floor(at.x), top = std::floor(at.y), low = std::floor(at.z);
    const auto ease = [](double part) { return part * part * (3 - 2 * part); };
    const double right = ease(at.x - left), down = ease(at.y - top), up = ease(at.z - low);
    const int x = static_cast<int>(left), y = static_cast<int>(top), z = which + static_cast<int>(low) * 31;
    const auto across = [&](int south, int above) { return between(chance(x, y + south, z + above), chance(x + 1, y + south, z + above), right); };
    return between(between(across(0, 0), across(1, 0), down), between(across(0, 31), across(1, 31), down), up) * 2 - 1;
}

// The smaller of two distances, and softly from one to the other where they are about the same.
double joined(double one, double other, double soft) {
    const double near = std::max(soft - std::fabs(one - other), 0.0) / soft;
    return std::min(one, other) - near * near * soft / 4;
}

constexpr double kMostUneven = 0.6;  // how far uneven() and all ridges move the skin at most, about

}  // namespace

WoodForm::Ball WoodForm::around(const Bead* beads, size_t count) {
    Vector low = beads[0].at, high = low;
    for (size_t i = 1; i < count; i++) {
        const Vector& at = beads[i].at;
        low = {std::min(low.x, at.x), std::min(low.y, at.y), std::min(low.z, at.z)};
        high = {std::max(high.x, at.x), std::max(high.y, at.y), std::max(high.z, at.z)};
    }
    Ball ball{(low + high) * 0.5, 0};
    for (size_t i = 0; i < count; i++) ball.reach = std::max(ball.reach, length(beads[i].at - ball.middle) + beads[i].thick);
    return ball;
}

void WoodForm::add(Strand like) {
    Kept strand;
    const std::vector<Bead>& beads = like.beads;
    for (size_t i = 0; i + 1 < beads.size(); i += kPiece) strand.pieces.push_back(around(beads.data() + i, std::min(kPiece + 1, beads.size() - i)));
    for (size_t i = 0; i + 1 < beads.size(); i++) {
        const Vector way = beads[i + 1].at - beads[i].at;
        strand.spans.push_back({beads[i].at, way, unit(way), 1 / std::max(dot(way, way), 1e-9), beads[i].thick, beads[i + 1].thick - beads[i].thick});
        if (i == 0) continue;
        Span& span = strand.spans[i];
        const Span& before = strand.spans[i - 1];
        const Vector outside = (before.along - span.along) * beads[i].thick;
        span.longer_up = before.longer_up + dot(outside, beads[i].up);
        span.longer_beside = before.longer_beside + dot(outside, cross(span.along, beads[i].up));
    }
    strand.like = std::move(like);
    strands_.push_back(std::move(strand));
    blocks_.clear();
}

// Squares are compared as long as it goes, because roots take time.
bool WoodForm::find_near(const Kept& strand, const Vector& at, double most, Near& near, size_t first) {
    near.far = most;
    bool is_found = false;
    for (size_t number = 0; number < strand.pieces.size(); number++) {
        const size_t piece = number == 0 ? first : number <= first ? number - 1 : number;
        const Ball& ball = strand.pieces[piece];
        const Vector off = at - ball.middle;
        const double reach = near.far + ball.reach;
        if (reach <= 0 || dot(off, off) >= reach * reach) continue;
        const size_t end = std::min((piece + 1) * kPiece, strand.spans.size());
        for (size_t i = piece * kPiece; i < end; i++) {
            const Span& span = strand.spans[i];
            const Vector there = at - span.from;
            const double part = std::clamp(dot(there, span.way) * span.each, 0.0, 1.0), thick = span.thick + span.grows * part, highest = near.far + thick;
            const Vector out = there - span.way * part;
            const double square = dot(out, out);
            if (highest <= 0 || square >= highest * highest) continue;
            near = {i, part, std::sqrt(square) - thick};
            is_found = true;
        }
    }
    return is_found;
}

// `most`, if it is further
double WoodForm::far_from(size_t which, const Vector& at, double most, size_t first) const {
    const Kept& strand = strands_[which];
    Near near;
    if (!find_near(strand, at, most + kMostUneven, near, first)) return most;
    const Bead &from = strand.like.beads[near.bead], &to = strand.like.beads[near.bead + 1];
    const Span& span = strand.spans[near.bead];
    const Vector way = at - (span.from + span.way * near.part), &along = span.along;
    const double thick = span.thick + span.grows * near.part, out = near.far + thick;
    if (out < thick * 0.3) return near.far;  // close to its line there is no side
    const Vector above = unit(from.up + (to.up - from.up) * near.part), aside = cross(along, above);
    const double upper = dot(way, above), sideways = dot(way, aside), flat = std::max(std::sqrt(upper * upper + sideways * sideways), 1e-6), up = upper / flat, beside = sideways / flat;
    // cos and sin of twice and three times the turn around it
    const double two = up * up - beside * beside, two_beside = 2 * up * beside, three = up * (4 * up * up - 3), three_beside = beside * (3 - 4 * beside * beside);
    const double twisted = between(from.twisted, to.twisted, near.part), ridged = between(from.ridged, to.ridged, near.part);
    const double thicker = between(from.broad, to.broad, near.part) * two + between(from.turned, to.turned, near.part) * two_beside + ridged * (three * (1 - twisted * twisted) + 2 * three_beside * twisted) / (1 + twisted * twisted);
    double dent = 0;
    for (const Fold& fold : strand.like.folds) {
        const double away = between(from.way, to.way, near.part) - fold.way - (fold.slant_up * up + fold.slant_beside * beside) * thick;
        if (std::fabs(away) >= 3) continue;
        const double near_by = 1 / (1 + away * away * 1.6);
        dent = std::max(dent, deep_of(fold, up, beside) * near_by * near_by);
    }
    return std::min(near.far - thicker * thick * (flat / std::max(out, 1e-6)) + 0.42 * dent, most);
}

// Wood that has grown for a hundred years is nowhere quite round.
double WoodForm::uneven(const Vector& at) const { return 0.34 * waves(at * 0.23, 571) + 0.17 * waves(at * 0.52 + Vector{9, 5, 2}, 572); }

WoodForm::Block WoodForm::weigh(const Vector& at) const {
    constexpr double kBlock = 3.0, kApart = kBlock * 1.7321;  // from one corner of a block to the opposite one
    constexpr int kAcross = 22, kDown = 17, kUp = 36;
    constexpr Vector kLow{-33, -28, -5};
    const Vector there = (at - kLow) * (1 / kBlock);
    const int x = static_cast<int>(std::floor(there.x)), y = static_cast<int>(std::floor(there.y)), z = static_cast<int>(std::floor(there.z));
    if (x < 0 || y < 0 || z < 0 || x >= kAcross || y >= kDown || z >= kUp) return {~0u, 0, 0};
    if (blocks_.empty()) blocks_.assign(static_cast<size_t>(kAcross * kDown * kUp), {});
    Block& block = blocks_[static_cast<size_t>((z * kDown + y) * kAcross + x)];
    if (block.strands) return block;
    const Vector middle = kLow + Vector{x + 0.5, y + 0.5, z + 0.5} * kBlock;
    double far[kMost] = {}, nearest = 1e9;
    for (size_t i = 0; i < strands_.size(); i++) {
        Near near;
        find_near(strands_[i], middle, nearest + kApart + strands_[i].like.soft * 1.5 + 2 * kMostUneven, near);
        far[i] = near.far;
        if (near.far >= nearest) continue;
        nearest = near.far;
        block.nearest = static_cast<uint8_t>(i);
        block.piece = static_cast<uint8_t>(near.bead / kPiece);
    }
    for (size_t i = 0; i < strands_.size(); i++) {
        if (far[i] < nearest + kApart + strands_[i].like.soft * 1.5 + 2 * kMostUneven) block.strands |= 1u << i;
    }
    return block;
}

double WoodForm::far(const Vector& at, size_t* nearest) const {
    const Block block = weigh(at);
    // One that is much further away than the one that is probably the nearest does not count.
    const size_t first = block.nearest;
    const double close = far_from(first, at, 1e9, block.piece);
    double joint = 1e9, least = close;
    if (nearest) *nearest = first;
    for (size_t i = 0; i < strands_.size(); i++) {
        if (!(block.strands >> i & 1)) continue;
        const double soft = strands_[i].like.soft, most = std::min(joint, close + soft * 0.5) + soft, here = i == first ? close : far_from(i, at, most, 0);
        if (i != first && here >= most) continue;
        if (nearest && here < least) *nearest = i, least = here;
        joint = joined(joint, here, soft);
    }
    return joint < 5 ? joint - uneven(at) : joint;
}

Vector WoodForm::normal(const Vector& at) const {
    // Four points around it that lie as far from each other
    constexpr double kNear = 0.36;
    constexpr Vector kAround[4] = {{1, -1, -1}, {-1, -1, 1}, {-1, 1, -1}, {1, 1, 1}};
    Vector sum;
    for (const Vector& way : kAround) sum = sum + way * far(at + way * kNear);
    return unit(sum);
}

double WoodForm::open(const Vector& at, const Vector& normal) const {
    constexpr double kSteps[] = {0.8, 2.0, 4.5}, kTakes[] = {0.34, 0.36, 0.30};
    const Vector up = unit(normal + Vector{0, 0.10, 0.45});
    double left = 1;
    for (int i = 0; i < 3; i++) {
        const Vector there = at + up * kSteps[i];
        const double free = std::min(far(there), there.z + 0.8);
        left -= kTakes[i] * std::clamp(1 - free / kSteps[i], 0.0, 1.0);
    }
    return std::max(left, 0.0);
}

WoodForm::Place WoodForm::place_on(size_t which, const Vector& at) const {
    const Kept& strand = strands_[which];
    Near near;
    find_near(strand, at, 1e9, near);
    const std::vector<Bead>& beads = strand.like.beads;
    const Bead &from = beads[near.bead], &to = beads[near.bead + 1];
    const Vector straight = unit(to.at - from.at), before = near.bead > 0 ? unit(from.at - beads[near.bead - 1].at) : straight;
    const Vector after = near.bead + 2 < beads.size() ? unit(beads[near.bead + 2].at - to.at) : straight;
    const Vector way = at - (from.at + (to.at - from.at) * near.part), above = unit(from.up + (to.up - from.up) * near.part), aside = cross(straight, above);
    const double up = dot(way, above), beside = dot(way, aside);
    Place place;
    place.along = unit((before + straight) * (1 - near.part) + (straight + after) * near.part);
    place.out = std::max(std::hypot(up, beside), 1e-6);
    place.turn = std::atan2(beside, up);
    place.up = up / place.out;
    place.beside = beside / place.out;
    place.thick = between(from.thick, to.thick, near.part);
    const double over = dot(way, straight);
    const bool is_end = (near.bead == 0 && near.part <= 0) || (near.bead + 2 == beads.size() && near.part >= 1);
    place.wide = place.thick * (is_end ? place.out / std::hypot(place.out, over) : 1);
    place.line = between(from.way, to.way, near.part) + place.thick * std::atan2(over, place.out);
    place.way = place.line + place.up * strand.spans[near.bead].longer_up + place.beside * strand.spans[near.bead].longer_beside;
    return place;
}

double WoodForm::fold_from(size_t which, int number, const Place& place) const {
    const Fold& fold = strands_[which].like.folds[static_cast<size_t>(number)];
    return place.line - fold.way - (fold.slant_up * place.up + fold.slant_beside * place.beside) * place.thick;
}

int WoodForm::next_fold(size_t which, const Place& place) const {
    int next = -1;
    double nearest = 1e9;
    for (int i = 0; i < static_cast<int>(strands_[which].like.folds.size()); i++) {
        const double far = std::fabs(fold_from(which, i, place));
        if (far < nearest) nearest = far, next = i;
    }
    return next;
}

}  // namespace beyond
