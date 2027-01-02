#include "view/ground_fields.h"

#include <cmath>
#include <utility>

#include "view/cells.h"
#include "view/ground_track.h"
#include "view/soft_noise.h"

namespace beyond {

// So many pixels away one wants to know the edge of a carpet, and that of a path or of lava.
constexpr float kNearby = 5, kAway = 40;

// Every number becomes the mean of those around it. Twice along the rows (even passes) and twice down (odd ones) make a soft field.
template <int kReach>
static void soften(std::vector<float>& field, int width, int height, int pass) {
    if (width <= 0 || height <= 0) return;
    constexpr float kEach = 1.0f / (2 * kReach + 1);
    const size_t stride = static_cast<size_t>(width);
    if (pass % 2) {
        constexpr int kRing = kReach + 1;
        std::vector<float> first_row(field.begin(), field.begin() + static_cast<ptrdiff_t>(stride));
        std::vector<float> saved(static_cast<size_t>(kRing) * stride);
        std::vector<float> sums(stride);
        for (int i = -kReach; i <= kReach; i++) {
            const float* const row = &field[static_cast<size_t>(std::clamp(i, 0, height - 1)) * stride];
            std::transform(sums.begin(), sums.end(), row, sums.begin(), [](float sum, float more) { return sum + more; });
        }
        for (int y = 0; y < height; y++) {
            float* const to = &field[static_cast<size_t>(y) * stride];
            float* const slot = &saved[static_cast<size_t>(y % kRing) * stride];
            std::copy_n(to, stride, slot);
            const float* const comes = y + kReach + 1 < height ? &field[static_cast<size_t>(y + kReach + 1) * stride]
                                     : y < height - 1          ? &field[static_cast<size_t>(height - 1) * stride]
                                                               : slot;
            const float* const goes = y - kReach <= 0 ? first_row.data() : &saved[static_cast<size_t>((y - kReach) % kRing) * stride];
            for (size_t x = 0; x < stride; x++) to[x] = sums[x] * kEach, sums[x] += comes[x] - goes[x];
        }
        return;
    }
    std::vector<float> row(stride);
    for (int y = 0; y < height; y++) {
        float* const to = &field[static_cast<size_t>(y) * stride];
        std::copy_n(to, stride, row.data());
        const auto value = [&](int x) { return row[static_cast<size_t>(std::clamp(x, 0, width - 1))]; };
        float sum = 0;
        for (int i = -kReach; i <= kReach; i++) sum += value(i);
        for (int x = 0; x < width; x++) to[x] = sum * kEach, sum += value(x + kReach + 1) - value(x - kReach);
    }
}

#if defined(__3DS__)
template <int kReach>
static void soften(RowField& field, int pass) {
    const int width = field.width(), height = field.height();
    if (width <= 0 || height <= 0) return;
    constexpr float kEach = 1.0f / (2 * kReach + 1);
    const size_t stride = static_cast<size_t>(width);
    if (pass % 2) {
        constexpr int kRing = kReach + 1;
        std::vector<float> first_row(field.row(0), field.row(0) + stride);
        std::vector<float> saved(static_cast<size_t>(kRing) * stride);
        std::vector<float> sums(stride);
        for (int i = -kReach; i <= kReach; i++) {
            const float* const src = field.row(std::clamp(i, 0, height - 1));
            std::transform(sums.begin(), sums.end(), src, sums.begin(), [](float sum, float more) { return sum + more; });
        }
        for (int y = 0; y < height; y++) {
            float* const to = field.row(y);
            float* const slot = &saved[static_cast<size_t>(y % kRing) * stride];
            std::copy_n(to, stride, slot);
            const float* const comes = y + kReach + 1 < height ? field.row(y + kReach + 1)
                                     : y < height - 1          ? field.row(height - 1)
                                                               : slot;
            const float* const goes = y - kReach <= 0 ? first_row.data() : &saved[static_cast<size_t>((y - kReach) % kRing) * stride];
            for (size_t x = 0; x < stride; x++) to[x] = sums[x] * kEach, sums[x] += comes[x] - goes[x];
        }
        return;
    }
    std::vector<float> row(stride);
    for (int y = 0; y < height; y++) {
        float* const to = field.row(y);
        std::copy_n(to, stride, row.data());
        const auto value = [&](int x) { return row[static_cast<size_t>(std::clamp(x, 0, width - 1))]; };
        float sum = 0;
        for (int i = -kReach; i <= kReach; i++) sum += value(i);
        for (int x = 0; x < width; x++) to[x] = sum * kEach, sum += value(x + kReach + 1) - value(x - kReach);
    }
}
#endif

GroundFields::GroundFields(const GroundPlan& ground, int fine) : ground_(ground), fine_(fine), texels_(ground.width() * fine) {
    for (std::vector<float>& row : rows_) row.assign(static_cast<size_t>(texels_), 0.0f);
    for (const Edge edge : {kCloth, kInner, kTeeth, kPath, kPaved, kFire}) std::fill(rows_[edge].begin(), rows_[edge].end(), -kAway);
}

bool GroundFields::is_part(Edge edge, const GroundStyle& style) {
    switch (edge) {
        case kCloth: return style.sort == GroundStyle::kCloth || style.sort == GroundStyle::kHem;
        case kInner: return style.sort == GroundStyle::kCloth;
        case kTeeth: return style.sort == GroundStyle::kTeeth;
        case kPath: return style.sort == GroundStyle::kPath && style.outdoors;
        case kPaved: return style.sort == GroundStyle::kStones && style.outdoors;
        default: return false;
    }
}

float GroundFields::most_of(Edge edge) { return edge == kCloth || edge == kInner || edge == kTeeth ? kNearby : kAway; }

// Which pixels lie inside of that edge. Nothing if none does.
std::vector<uint8_t> GroundFields::all_of(Edge edge) const {
    std::vector<uint8_t> inside;
    if (edge == kPath && !ground_.trodden.empty()) return inside;  // It is known already.
    if (edge == kFire) {
        if (ground_.fire.empty()) return inside;
        inside.resize(ground_.grounds.size());
        for (int at = 0; at < ground_.columns * ground_.rows; at++) {
            if (!ground_.fire[static_cast<size_t>(at)]) continue;
            for (int line = 0; line < kTile; line++) std::fill_n(inside.begin() + (at / ground_.columns * kTile + line) * ground_.width() + at % ground_.columns * kTile, kTile, uint8_t{1});
        }
        return inside;
    }
    uint8_t kinds[GroundStyle::kKinds];
    bool any = false;
    for (int kind = 0; kind < GroundStyle::kKinds; kind++) kinds[kind] = ground_.kinds[static_cast<size_t>(kind)].is_there && is_part(edge, style_of(kind)), any = any || kinds[kind];
    if (!any) return inside;
    inside.resize(ground_.grounds.size());
    for (size_t at = 0; at < inside.size(); at++) inside[at] = kinds[ground_.grounds[at]];
    return inside;
}

bool GroundFields::step() {
    // About half a millisecond on a PC each
    constexpr int kPixels = 64000;
    for (;;) {
        switch (stage_) {
            case 0: use_ = std::make_unique<GroundUse>(ground_, GroundUse::InSteps()); break;
            case 1:
                if (use_->step(ground_)) return true;
                stage_++;
                continue;
            case kForm: form_ = find_form(ground_, *use_); break;
            case 3: blotch_ = find_blotch(ground_, *use_); break;
            case 4: {
                warp_ = find_warp(ground_, *use_);
                for (int kind = 0; kind < GroundStyle::kKinds; kind++) {
                    if (!ground_.kinds[static_cast<size_t>(kind)].is_there) continue;
                    const GroundStyle& style = style_of(kind);
                    if (style.tint.stained > 0 && stain_.empty()) stain_ = spots(17, 904);
                    if (!style.dust.any() || !dust_.empty() || ground_.is_swept) continue;
                    dust_.resize(blotch_.size());
                    for (size_t at = 0; at < dust_.size(); at++) dust_[at] = style.dust.at(use_->near()[at], blotch_[at] + 0.5f * warp_[at], use_->walked()[at]);
                }
                break;
            }
            case 5: {
                // Nobody would see it with two texels for each pixel.
                bool has_track = false;
                for (int kind = 0; kind < GroundStyle::kKinds && fine_ > 2; kind++) has_track = has_track || (ground_.kinds[static_cast<size_t>(kind)].is_there && style_of(kind).track > 0);
                if (has_track) track_ = find_track(*use_);
                break;
            }
            case 6: {
                bool has_pools = false;
                for (int kind = 0; kind < GroundStyle::kKinds; kind++) has_pools = has_pools || (ground_.kinds[static_cast<size_t>(kind)].is_there && style_of(kind).pools > 0);
                if (has_pools) find_hollows();
                break;
            }
            case 7: {
                if (edge_) {
                    if (edge_->step(kPixels)) return true;
#if defined(__3DS__)
                    edges_[part_++] = edge_->take_rows();
#else
                    edges_[part_++] = edge_->take();
#endif
                    edge_.reset();
                }
                while (part_ < kEdges && !edge_) {
                    std::vector<uint8_t> inside = all_of(static_cast<Edge>(part_));
                    if (inside.empty()) part_++;
                    else edge_ = std::make_unique<EdgeField>(std::move(inside), ground_.width(), ground_.height(), most_of(static_cast<Edge>(part_)));
                }
                if (edge_) return true;
                part_ = 0;
                break;
            }
            case 8: {
                // The edge of a path or of a pavement has teeth in the drawing. Four passes for each take them away.
#if defined(__3DS__)
                RowField& field = edges_[part_ < 4 ? kPath : kPaved];
                if (part_ < 8 && field.empty()) part_ += 4;
                else if (part_ < 8) return soften<3>(field, part_++), true;
#else
                std::vector<float>& field = edges_[part_ < 4 ? kPath : kPaved];
                if (part_ < 8 && field.empty()) part_ += 4;
                else if (part_ < 8) return soften<3>(field, ground_.width(), ground_.height(), part_++), true;
#endif
                if (part_ < 8) continue;
                break;
            }
            default: return false;
        }
        stage_++;
        return true;
    }
}

// Of what changes softly. `cell` is about how wide a spot is.
std::vector<float> GroundFields::find_spots(const GroundPlan& ground, const GroundUse& use, double cell, int which) {
    constexpr int kAgain = 32;       // cells until they repeat
    constexpr double kFar = 32 * kAgain;  // Outdoors rooms lie far down on their floor, and no place may be below 0.
    const NoiseField broad(kAgain, kAgain, which + ground.whole * 8), narrow(kAgain, kAgain, which + 1 + ground.whole * 8);
    // There is one number for every few pixels of a room, so beyond its border the next one begins with another. Nothing is left of either there, or a ripple of
    // sand would break and a puddle end in a straight line.
    const auto left_at = [&](int at, int all) {
        constexpr float kSoft = 28;  // pixels
        const int inside = std::min(at, all - 2 - at);  // The last one but one lies on the border.
        return ground.goes_on ? soft_step(GroundUse::kStep, kSoft, static_cast<float>(inside * GroundUse::kStep)) : 1.0f;
    };
    std::vector<float> field;
    field.reserve(use.near().size());
    for (int row = 0; row < use.down(); row++) {
        const float left = left_at(row, use.down());
        for (int column = 0; column < use.across(); column++) {
            // Turned, each by another angle: one would see the grid of the noise in the outline of a puddle.
            const double x = (ground.left + column * GroundUse::kStep) / cell, y = (ground.top + row * GroundUse::kStep) / cell;
            field.push_back(static_cast<float>((broad.at(0.80 * x - 0.60 * y + kFar, 0.60 * x + 0.80 * y) * 0.65 + narrow.at(2.1 * x + 0.9 * y + 7, 2.1 * y - 0.9 * x + kFar + 3) * 0.35 - 0.5) * 2.6) * left * left_at(column, use.across()));
        }
    }
    return field;
}

void GroundFields::find_hollows() {
    hollow_ = warp_;
    // Where one is most of the time it is dry.
    for (size_t i = 0; i < hollow_.size(); i++) hollow_[i] = 1.15f * (0.90f * warp_[i] + 0.30f * blotch_[i]) - 0.20f * soft_step(16, 44, use_->near()[i]);
    for (int pass = 0; pass < 4; pass++) soften<1>(hollow_, use_->across(), use_->down(), pass);
    drain();
}

// A puddle that is as small as a pot looks like something that lies there, or like a hole. Only the joints stay wet then.
void GroundFields::drain() {
    constexpr size_t kLeast = 28;     // so many numbers
    constexpr float kStands = 0.28f;  // from here on water stands over the stones (ground_looks.cpp)
    const int across = use_->across();
    const auto most_at = [&](size_t at) {
        const int x = std::min(static_cast<int>(at) % across * GroundUse::kStep, ground_.width() - 1), y = std::min(static_cast<int>(at) / across * GroundUse::kStep, ground_.height() - 1);
        return kStands + 0.6f * (1 - style_of(ground_.ground(x, y)).pools);
    };
    std::vector<uint8_t> seen(hollow_.size());
    std::vector<size_t> found;
    const auto take = [&](size_t at) {
        if (at < seen.size() && !seen[at] && hollow_[at] > most_at(at)) seen[at] = 1, found.push_back(at);
    };
    for (size_t first = 0; first < hollow_.size(); first++) {
        found.clear();
        take(first);
        for (size_t i = 0; i < found.size(); i++) {
            const size_t at = found[i], row = static_cast<size_t>(across);
            for (const size_t next : {at - 1, at + 1, at - row, at + row}) take(next);
        }
        if (found.size() >= kLeast) continue;
        for (const size_t at : found) hollow_[at] = most_at(at) - 0.06f;
    }
}

float GroundFields::dust_at(float x, float y) const { return dust_.empty() ? 0 : dust_[use_->node(x, y)]; }

void GroundFields::find_row(int y, int begin, int end) {
    const float at_y = middle_of(y);
    spread_coarse(use_->near(), at_y, begin, end, rows_[kNear]);
    spread_coarse(use_->walked(), at_y, begin, end, rows_[kWalked]);
    spread_coarse(blotch_, at_y, begin, end, rows_[kBlotch]);
    spread_coarse(warp_, at_y, begin, end, rows_[kWarp]);
    if (!stain_.empty() && y % fine_ == fine_ - 1) spread_coarse(stain_, at_y, begin, end, rows_[kStain]);
    if (!dust_.empty()) spread_coarse(dust_, at_y, begin, end, rows_[kDust]);
    if (!hollow_.empty()) spread_coarse(hollow_, at_y, begin, end, rows_[kHollow]);
    if (!track_.empty()) spread_coarse(track_, at_y, begin, end, rows_[kTrack]);
    if (!form_.heights.empty()) {
        spread_heights(at_y - kTile / 2, begin, end, rows_[kAbove]);
        spread_heights(at_y, begin, end, rows_[kRise]);
        spread_heights(at_y + kTile / 2, begin, end, rows_[kUnder]);
    }
    for (const Edge edge : {kCloth, kInner, kTeeth, kPath, kPaved, kFire}) {
        if (!edges_[edge].empty()) spread_fine(edge, at_y, begin, end);
    }
    if (!ground_.trodden.empty()) spread_coarse(ground_.trodden, ground_.width() / GroundUse::kStep + 1, at_y, begin, end, rows_[kPath]);
}

// Of a field with a number for every few pixels, so many `across` in a row
void GroundFields::spread_coarse(const std::vector<float>& field, int across, float at_y, int begin, int end, std::vector<float>& to) const {
    const int part = GroundUse::kStep * fine_;
    const float down = at_y / static_cast<float>(GroundUse::kStep), each = 1 / static_cast<float>(part);
    const int row = static_cast<int>(down);
    const float below = down - static_cast<float>(row);
    const float *const upper = &field[static_cast<size_t>(row * across)], *const lower = upper + across;
    for (int column = begin * kTile / GroundUse::kStep; column < end * kTile / GroundUse::kStep; column++) {
        const float left = upper[column] + (lower[column] - upper[column]) * below, right = upper[column + 1] + (lower[column + 1] - upper[column + 1]) * below;
        float* const at = &to[static_cast<size_t>(column * part)];
        for (int i = 0; i < part; i++) at[i] = left + (right - left) * ((static_cast<float>(i) + 0.5f) * each);
    }
}

// Of one with a number for every pixel, which counts for its middle. Far away from all of it there is nothing to find out.
void GroundFields::spread_fine(Edge edge, float at_y, int begin, int end) {
    const int width = ground_.width();
    std::vector<float>& to = rows_[edge];
    const float down = std::clamp(at_y - 0.5f, 0.0f, static_cast<float>(ground_.height()) - 1.001f), none = 0.5f - most_of(edge);
    const int row = static_cast<int>(down);
    const float below = down - static_cast<float>(row);
#if defined(__3DS__)
    const float* const upper = edges_[edge].row(row);
    const float* const lower = edges_[edge].row(std::min(row + 1, ground_.height() - 1));
#else
    const float *const upper = &edges_[edge][static_cast<size_t>(row * width)], *const lower = upper + width;
#endif
    const auto is_far = [&](int column) { return std::max(upper[column], lower[column]) < none + 0.01f; };
    int first = begin * kTile, last = end * kTile;
    while (first < last && is_far(first)) first++;
    while (last > first && is_far(last - 1)) last--;
    first = std::max(first - 1, 0) * fine_, last = std::min(last + 1, width) * fine_;
    std::fill(to.begin(), to.begin() + first, none);
    std::fill(to.begin() + last, to.end(), none);
    for (int x = first; x < last; x++) {
        const float across = std::clamp(middle_of(x) - 0.5f, 0.0f, static_cast<float>(width) - 1.001f);
        const int column = static_cast<int>(across);
        const float right = across - static_cast<float>(column);
        const float above = upper[column] + (upper[column + 1] - upper[column]) * right, under = lower[column] + (lower[column + 1] - lower[column]) * right;
        to[static_cast<size_t>(x)] = above + (under - above) * below;
    }
}

// Heaps are known at the corners of tiles. Of the nine around a place each has its part, or their light would change in lines along the tiles.
void GroundFields::spread_heights(float at_y, int begin, int end, std::vector<float>& to) const {
    const auto parts = [](float at, float (&much)[3]) { much[0] = square(0.5f - at) / 2, much[1] = 0.75f - square(at), much[2] = square(0.5f + at) / 2; };
    const float down = std::clamp(at_y, 0.0f, static_cast<float>(ground_.height())) / kTile;
    const int row = static_cast<int>(down + 0.5f);
    float below[3], right[3];
    parts(down - static_cast<float>(row), below);
    const auto high = [&](int column) { return form_.height(column, row - 1) * below[0] + form_.height(column, row) * below[1] + form_.height(column, row + 1) * below[2]; };
    // The slope of a heap is asked for half a tile to both sides.
    const int half = kTile * fine_ / 2, from = std::max(begin * kTile * fine_ - half, 0), last = std::min(end * kTile * fine_ + half, texels_);
    int column = static_cast<int>(middle_of(from) / kTile + 0.5f);
    float left = high(column - 1), own = high(column), next = high(column + 1);
    for (int x = from; x < last; x++) {
        const float across = middle_of(x) / kTile;
        if (const int there = static_cast<int>(across + 0.5f); there > column) column = there, left = own, own = next, next = high(column + 1);
        parts(across - static_cast<float>(column), right);
        to[static_cast<size_t>(x)] = left * right[0] + own * right[1] + next * right[2];
    }
}

}  // namespace beyond
