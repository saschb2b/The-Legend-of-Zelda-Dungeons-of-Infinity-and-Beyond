#include "view/ground_painter.h"

#include <algorithm>
#include <cmath>
#include <cstring>

#include "view/arcade_carpet.h"
#include "view/cells.h"
#include "view/skin_texture.h"
#include "view/soft_noise.h"

namespace beyond {

// So many pixels away one wants to know the edge of a carpet, and that of a path or of lava.
constexpr float kNearby = 5, kAway = 40;

// Every number becomes the mean of those around it, twice along the rows and twice down.
template <int kReach>
static void soften(std::vector<float>& field, int width, int height) {
    constexpr int kAround = 2 * kReach + 1;
    std::vector<float> last, sums(static_cast<size_t>(width));
    for (int pass = 0; pass < 4; pass++) {
        last = field;
        const auto row_of = [&](int y) { return &last[static_cast<size_t>(std::clamp(y, 0, height - 1) * width)]; };
        const bool down = pass % 2;
        if (down) {
            std::fill(sums.begin(), sums.end(), 0.0f);
            for (int i = -kReach; i <= kReach; i++) std::transform(sums.begin(), sums.end(), row_of(i), sums.begin(), [](float sum, float more) { return sum + more; });
        }
        for (int y = 0; y < height; y++) {
            float* const to = &field[static_cast<size_t>(y * width)];
            if (down) {
                const float *const comes = row_of(y + kReach + 1), *const goes = row_of(y - kReach);
                float* const sum = sums.data();
                for (int x = 0; x < width; x++) to[x] = sum[x] / kAround, sum[x] += comes[x] - goes[x];
                continue;
            }
            const float* const from = row_of(y);
            const auto value = [&](int x) { return from[std::clamp(x, 0, width - 1)]; };
            float sum = 0;
            for (int i = -kReach; i <= kReach; i++) sum += value(i);
            for (int x = 0; x < width; x++) to[x] = sum / kAround, sum += value(x + kReach + 1) - value(x - kReach);
        }
    }
}

// How far it is from each pixel to the edge of some kinds of ground. Nothing if there is none of them.
template <typename Test>
static std::vector<float> distance_to(const GroundPlan& ground, float most, const Test& is_part) {
    std::vector<uint8_t> inside(ground.grounds.size());
    bool any = false;
    for (size_t at = 0; at < inside.size(); at++) any = (inside[at] = is_part(at)) || any;
    return any ? distance_to_edge(inside, ground.width(), ground.height(), most) : std::vector<float>();
}

// Of what changes softly, a number for every few pixels, as in GroundUse. `cell` is about how wide a spot is.
static std::vector<float> spots(const GroundPlan& ground, const GroundUse& use, double cell, int which) {
    const NoiseField broad(32, 32, which + ground.number * 8), narrow(32, 32, which + 1 + ground.number * 8);
    std::vector<float> field;
    field.reserve(use.near().size());
    for (int row = 0; row < use.down(); row++) {
        for (int column = 0; column < use.across(); column++) {
            // Turned, each by another angle: one would see the grid of the noise in the outline of a puddle.
            const double x = column * GroundUse::kStep / cell, y = row * GroundUse::kStep / cell;
            field.push_back(static_cast<float>((broad.at(0.80 * x - 0.60 * y + 32, 0.60 * x + 0.80 * y) * 0.65 + narrow.at(2.1 * x + 0.9 * y + 7, 2.1 * y - 0.9 * x + 35) * 0.35 - 0.5) * 2.6));
        }
    }
    return field;
}

GroundPainter::GroundPainter(GroundPlan ground, const Grit& grit, int fine, bool is_lit)
    : ground_(std::move(ground)), grit_(grit), fine_(fine), is_lit_(is_lit) {
    if (std::find(ground_.grounds.begin(), ground_.grounds.end(), GroundStyle::kArcade) != ground_.grounds.end()) carpet_ = std::make_unique<ArcadeCarpet>(fine);
}
GroundPainter::~GroundPainter() = default;

// All that has to be known before the first row is painted, one thing after the other. False if nothing was left to do.
bool GroundPainter::prepare() {
    const int width = ground_.width(), height = ground_.height();
    const auto measure = [&](std::vector<float>& to, float most, const auto& is_part) {
        bool kinds[GroundStyle::kKinds];
        for (int kind = 0; kind < GroundStyle::kKinds; kind++) kinds[kind] = is_part(style_of(kind));
        to = distance_to(ground_, most, [&](size_t at) { return kinds[ground_.grounds[at]]; });
        return !to.empty();
    };
    for (;;) {
        switch (prepared_++) {
            case 0:
                use_ = std::make_unique<GroundUse>(ground_);
                form_ = find_form(ground_, *use_);
                return true;
            case 1: begin(); return true;
            case 2:
                if (layer_->step(is_lit_ ? 500 : 1500)) prepared_--;
                else slabs_ = layer_->take(), layer_.reset(), mend_cracks();
                return true;
            case 3: blotch_ = spots(ground_, *use_, 38, 900); return true;
            case 4: warp_ = spots(ground_, *use_, 24, 902); return true;
            case 5: {
                bool kinds[GroundStyle::kKinds] = {};
                for (const uint8_t ground : ground_.grounds) kinds[ground] = true;
                bool pools = false;
                for (int kind = 0; kind < GroundStyle::kKinds; kind++) pools |= kinds[kind] && style_of(kind).pools > 0;
                if (!pools) break;
                hollow_ = warp_;
                // Where one is most of the time it is dry.
                for (size_t i = 0; i < hollow_.size(); i++) hollow_[i] = 1.15f * (0.90f * warp_[i] + 0.30f * blotch_[i]) - 0.20f * soft_step(16, 44, use_->near()[i]);
                soften<1>(hollow_, use_->across(), use_->down());
                drain();
                return true;
            }
            case 6:
                if (measure(cloth_, kNearby, [](const GroundStyle& style) { return style.sort == GroundStyle::kCloth || style.sort == GroundStyle::kHem; })) return true;
                break;
            case 7:
                if (measure(inner_, kNearby, [](const GroundStyle& style) { return style.sort == GroundStyle::kCloth; })) return true;
                break;
            case 8:
                if (measure(teeth_, kNearby, [](const GroundStyle& style) { return style.sort == GroundStyle::kTeeth; })) return true;
                break;
            case 9:
                if (measure(path_, kAway, [](const GroundStyle& style) { return style.sort == GroundStyle::kPath && style.outdoors; })) return true;
                break;
            case 10:
                if (measure(paved_, kAway, [](const GroundStyle& style) { return style.sort == GroundStyle::kStones && style.outdoors; })) return true;
                break;
            case 11: case 12: {
                // The drawing's edge has teeth. This takes them away.
                std::vector<float>& field = prepared_ == 12 ? path_ : paved_;
                if (field.empty()) break;
                soften<3>(field, width, height);
                return true;
            }
            case 13:
                if (ground_.fire.empty()) break;
                fire_ = distance_to(ground_, kAway, [&](size_t at) { return ground_.fire[at / static_cast<size_t>(width * kTile) * static_cast<size_t>(ground_.columns) + at % static_cast<size_t>(width) / kTile]; });
                return true;
            default: prepared_--; return false;
        }
    }
}

void GroundPainter::begin() {
    looks_ = std::make_unique<GroundLooks>(ground_, grit_, fine_);
    remains_ = std::make_unique<GroundRemains>(ground_, fine_);
    layer_ = std::make_unique<SlabLayer>(ground_);
    pieces_ = scatter(ground_, *use_);
    const int width = ground_.width() * fine_, height = ground_.height() * fine_;
    for (std::vector<float>& row : row_) row.assign(static_cast<size_t>(width), -40.0f);
    // They grow with the rows that are painted: to fill all of it at once would take its time, too.
    const size_t all = static_cast<size_t>(width) * static_cast<size_t>(height);
    bright_.reserve(all);
    if (is_lit_) highs_.reserve(all);
    sums_.reserve(ground_.grounds.size() * 3);
    picture_.width = ground_.width(), picture_.height = ground_.height();
    picture_.rgba.reserve(ground_.grounds.size() * 4);
    skin_.width = width, skin_.height = height;
    if (is_lit_) skin_.small.reserve(all);
    else skin_.rgba.reserve(all * 4);
}

// Stones break where a wall presses on them. A crack where one walks would look like a floor that gives way.
void GroundPainter::mend_cracks() {
    constexpr float kReach = 18;
    for (Slab& slab : slabs_) {
        const size_t node = use_->node(slab.x, slab.y);
        if (use_->near()[node] > kReach || use_->walked()[node] > 0.25f) slab.crack = Slab().crack, slab.is_broken = false;
    }
}

// A puddle that is as small as a pot looks like something that lies there, or like a hole. Only the joints stay wet then.
void GroundPainter::drain() {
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

bool GroundPainter::step() {
    if (prepare()) return true;
    // About a millisecond and a half on a PC, and half of one in the lighter qualities, whose devices are ten times as slow (skins.cpp)
    const int all = ground_.height() * fine_, texels = is_lit_ ? 4000 : 13000;
    if (next_ >= 2 * all) return false;
    if (next_ < all) {
        paint_rows(next_ + rows_from(next_, texels));
    } else {
        const int last = next_ + rows_from(next_ - all, 5 * texels);
        if (next_ == all && !is_lit_) even_out();
        for (int y = next_; y < last; y++) finish_row(y - all);
        next_ = last;
    }
    return true;
}

// So many rows of texels have about `most` of them. Where there is no ground is nothing to do.
int GroundPainter::rows_from(int y, int most) const {
    const int width = ground_.width(), left = ground_.height() * fine_ - y;
    int rows = 0;
    for (int sum = 0; sum < most && rows < left; rows++) {
        const auto row = ground_.grounds.begin() + (y + rows) / fine_ * width;
        sum += (width - static_cast<int>(std::count(row, row + width, uint8_t{GroundStyle::kNothing}))) * fine_ + width / 4;
    }
    return rows;
}

void GroundPainter::paint_rows(int last) {
    const size_t count = static_cast<size_t>(ground_.width() * fine_) * static_cast<size_t>(last);
    bright_.resize(count);
    if (is_lit_) highs_.resize(count);
    sums_.resize(static_cast<size_t>((last + fine_ - 1) / fine_ * ground_.width() * 3));
    if (!is_lit_) skin_.rgba.resize(count * 4, 128);
    find_slabs(next_, last);
    for (int y = next_; y < last; y++) paint_row(y);
    next_ = last;
}

// Which stone every texel of some rows belongs to, or is nearest to, and how far inside of its edge it lies.
void GroundPainter::find_slabs(int top, int bottom) {
    constexpr float kNowhere = -9;
    constexpr int kAround = 2;  // pixels outside of a stone in which one wants to know how far it is
    const int width = ground_.width() * fine_;
    const auto texel_of = [&](float pixels) { return static_cast<int>(pixels * static_cast<float>(fine_)); };
    first_ = top;
    edges_.assign(static_cast<size_t>(width * (bottom - top)), kNowhere);
    seconds_.assign(edges_.size(), kNowhere);
    owners_.assign(edges_.size(), -1);
    bool is_whole[GroundStyle::kKinds];
    for (int kind = 0; kind < GroundStyle::kKinds; kind++) is_whole[kind] = style_of(kind).laying.whole;
    float least[Grit::kSide], outside[Grit::kSide];
    for (size_t number = 0; number < slabs_.size(); number++) {
        const Slab& slab = slabs_[number];
        if (slab.count == 0) continue;
        const int from_y = std::max(texel_of(slab.top - kAround), top), to_y = std::min(texel_of(slab.bottom + kAround) + 1, bottom);
        const int from_x = std::max(texel_of(slab.left - kAround), 0), to_x = std::min({texel_of(slab.right + kAround) + 1, width, from_x + Grit::kSide});
        if (from_y >= to_y || from_x >= to_x) continue;
        const GroundStyle& style = style_of(slab.ground);
        const float wobble = style.shape.wobble;
        const bool is_course = style.laying.way == GroundStyle::kCourses || style.laying.whole;
        const int count = to_x - from_x;
        for (int y = from_y; y < to_y; y++) {
            const float at_x = middle_of(from_x), at_y = middle_of(y);
            std::fill_n(least, count, 100.0f);
            std::fill_n(outside, count, 0.0f);
            for (int i = 0; i < slab.count; i++) {
                const Slab::Side& side = slab.sides[i];
                const float start = side.across * at_x + side.down * at_y + side.from, more = side.across / static_cast<float>(fine_);
                for (int x = 0; x < count; x++) {
                    const float far = start + more * static_cast<float>(x), over = std::max(slab.round - far, 0.0f);
                    least[x] = std::min(least[x], far);
                    outside[x] += over * over;
                }
            }
            const float* const wide = grit_.row(Grit::kWide, from_x + slab.grit_x, y + slab.grit_y);
            const float* const rough = grit_.row(Grit::kRough, from_x + slab.grit_y, y + slab.grit_x);
            const uint8_t* const grounds = &ground_.grounds[static_cast<size_t>(y / fine_ * ground_.width())];
            const size_t start = static_cast<size_t>((y - top) * width + from_x);
            float *const edges = &edges_[start], *const seconds = &seconds_[start];
            int* const owners = &owners_[start];
            for (int x = 0; x < count; x++) {
                const float own = (outside[x] > 0 ? std::min(slab.round - std::sqrt(outside[x]), least[x]) : least[x]) + (wide[x] + 0.45f * rough[x]) * wobble;
                if (own <= seconds[x]) continue;
                // A row of stones goes on below whatever else lies there, and ends at its edge.
                const uint8_t ground = grounds[(from_x + x) / fine_];
                if (ground != slab.ground && (is_course || is_whole[ground])) continue;
                const bool is_same = owners[x] >= 0 && slabs_[static_cast<size_t>(owners[x])].piece == slab.piece;
                if (own > edges[x]) {
                    if (!is_same) seconds[x] = edges[x];
                    edges[x] = own;
                    owners[x] = static_cast<int>(number);
                } else if (!is_same) {
                    seconds[x] = own;
                }
            }
        }
    }
    // Two that would lie over each other share the place, with a joint between them.
    for (size_t i = 0; i < edges_.size(); i++) {
        if (owners_[i] >= 0) edges_[i] = std::min(edges_[i], (edges_[i] - seconds_[i]) / 2 - style_of(slabs_[static_cast<size_t>(owners_[i])].ground).joint.gap);
    }
}

void GroundPainter::fill_row(int y) {
    const int width = ground_.width(), texels = width * fine_;
    const float at_y = middle_of(y);
    // Of one with a number for every `step` pixels, and so many in a row
    const auto coarse = [&](const std::vector<float>& field, int step, int across, std::vector<float>& to) {
        const int part = step * fine_;
        const float down = at_y / static_cast<float>(step);
        const int row = static_cast<int>(down);
        const float below = down - static_cast<float>(row);
        const float *const upper = &field[static_cast<size_t>(row * across)], *const lower = upper + across;
        for (int column = 0; column * part < texels; column++) {
            const float left = upper[column] + (lower[column] - upper[column]) * below, right = upper[column + 1] + (lower[column + 1] - upper[column + 1]) * below;
            float* const at = &to[static_cast<size_t>(column * part)];
            for (int i = 0; i < part; i++) at[i] = left + (right - left) * ((static_cast<float>(i) + 0.5f) / static_cast<float>(part));
        }
    };
    // Heaps are known at the corners of tiles. Of the nine around a place each has its part, or their light would change in lines along the tiles.
    const auto parts = [](float at, float (&much)[3]) { much[0] = square(0.5f - at) / 2, much[1] = 0.75f - square(at), much[2] = square(0.5f + at) / 2; };
    const auto rounded = [&](float aside, std::vector<float>& to) {
        const float down = std::clamp(at_y + aside, 0.0f, static_cast<float>(ground_.height())) / kTile;
        const int row = static_cast<int>(down + 0.5f);
        float below[3], right[3];
        parts(down - static_cast<float>(row), below);
        const auto high = [&](int column) { return form_.height(column, row - 1) * below[0] + form_.height(column, row) * below[1] + form_.height(column, row + 1) * below[2]; };
        float left = 0, own = high(0), next = high(1);
        for (int x = 0, column = 0; x < texels; x++) {
            const float across = middle_of(x) / kTile;
            if (const int there = static_cast<int>(across + 0.5f); there > column) column = there, left = own, own = next, next = high(column + 1);
            parts(across - static_cast<float>(column), right);
            to[static_cast<size_t>(x)] = left * right[0] + own * right[1] + next * right[2];
        }
    };
    coarse(use_->near(), GroundUse::kStep, use_->across(), row_[kNear]);
    coarse(use_->walked(), GroundUse::kStep, use_->across(), row_[kWalked]);
    coarse(blotch_, GroundUse::kStep, use_->across(), row_[kBlotch]);
    coarse(warp_, GroundUse::kStep, use_->across(), row_[kWarp]);
    if (!hollow_.empty()) coarse(hollow_, GroundUse::kStep, use_->across(), row_[kHollow]);
    if (!form_.heights.empty()) {
        rounded(-kTile / 2, row_[kAbove]);
        rounded(0, row_[kRise]);
        rounded(kTile / 2, row_[kUnder]);
    }
    // And of one with a number for every pixel, which counts for its middle. Far away from all of it there is nothing to find out.
    const auto fine = [&](const std::vector<float>& field, float most, std::vector<float>& to) {
        if (field.empty()) return;
        const float down = std::clamp(at_y - 0.5f, 0.0f, static_cast<float>(ground_.height()) - 1.001f);
        const int row = static_cast<int>(down);
        const float below = down - static_cast<float>(row);
        const float *const upper = &field[static_cast<size_t>(row * width)], *const lower = upper + width, none = 0.5f - most;
        const auto is_far = [&](int column) { return std::max(upper[column], lower[column]) < none + 0.01f; };
        int first = 0, last = width;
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
    };
    fine(cloth_, kNearby, row_[kCloth]);
    fine(inner_, kNearby, row_[kInner]);
    fine(teeth_, kNearby, row_[kTeeth]);
    fine(path_, kAway, row_[kPath]);
    fine(paved_, kAway, row_[kPaved]);
    fine(fire_, kAway, row_[kFire]);
}

// What lies there, the last one over the others, and the shadow of one only beside all of them.
void GroundPainter::find_pieces(int y) {
    const float at_y = middle_of(y);
    touched_.clear();
    for (size_t number = 0; number < pieces_.size(); number++) {
        const GroundPiece& piece = pieces_[number];
        if (at_y < piece.top || at_y > piece.bottom) continue;
        const int width = ground_.width() * fine_, from = std::max(static_cast<int>(piece.left * static_cast<float>(fine_)), 0), to = std::min(static_cast<int>(piece.right * static_cast<float>(fine_)) + 1, width);
        if (touched_.empty()) touched_.resize(static_cast<size_t>(width));
        for (int x = from; x < to; x++) {
            const GroundTouch at = touch(piece, middle_of(x), at_y);
            Touched& there = touched_[static_cast<size_t>(x)];
            if (at.in > 0 || at.in > there.at.in) there = {static_cast<int>(number), at};
        }
    }
}

void GroundPainter::paint_row(int y) {
    const int width = ground_.width() * fine_, line = y / fine_;
    fill_row(y);
    find_pieces(y);
    const float *const wide = grit_.row(Grit::kWide, 0, y), *const rough = grit_.row(Grit::kRough, 0, y), *const fine = grit_.row(Grit::kFine, 0, y);
    GroundPlace here;
    here.y = y;
    here.at_y = middle_of(y);
    here.carpet = carpet_.get();
    if (carpet_) carpet_->begin_row(y);
    for (int x = 0; x < width; x++) {
        const uint8_t ground = ground_.grounds[static_cast<size_t>(line * ground_.width() + x / fine_)];
        if (ground == GroundStyle::kNothing) continue;
        const size_t at = static_cast<size_t>(x);
        here.x = x;
        here.at_x = middle_of(x);
        here.near = row_[kNear][at], here.walked = row_[kWalked][at], here.blotch = row_[kBlotch][at], here.warp = row_[kWarp][at], here.hollow = row_[kHollow][at];
        if (!form_.heights.empty()) {
            const size_t left = static_cast<size_t>(std::max(x - kTile * fine_ / 2, 0)), right = static_cast<size_t>(std::min(x + kTile * fine_ / 2, width - 1));
            here.rise = row_[kRise][at];
            here.lean = (0.93f * (row_[kRise][right] - row_[kRise][left]) - 0.37f * (row_[kUnder][at] - row_[kAbove][at])) / kTile;
        }
        here.cloth = row_[kCloth][at], here.inner = row_[kInner][at], here.path = row_[kPath][at], here.paved = row_[kPaved][at], here.teeth = row_[kTeeth][at], here.fire = row_[kFire][at];
        here.wide = wide[x & (Grit::kSide - 1)], here.rough = rough[x & (Grit::kSide - 1)], here.fine = fine[x & (Grit::kSide - 1)];
        const size_t place = static_cast<size_t>((y - first_) * width + x);
        const int slab = owners_[place];
        GroundTexel texel = looks_->shade(here, edges_[place], slab < 0 ? nullptr : &slabs_[static_cast<size_t>(slab)], ground);
        if (carpet_) lay_mats(here, texel);
        remains_->lay(here, texel);
        if (!touched_.empty() && touched_[at].piece >= 0) lay_piece(pieces_[static_cast<size_t>(touched_[at].piece)], touched_[at].at, here, texel);
        const float red = std::clamp(texel.red, 0.0f, 1.0f), green = std::clamp(texel.green, 0.0f, 1.0f), blue = std::clamp(texel.blue, 0.0f, 1.0f);
        float* const sum = &sums_[static_cast<size_t>((line * ground_.width() + x / fine_) * 3)];
        const float part = 255.0f / static_cast<float>(fine_ * fine_);
        sum[0] += red * part, sum[1] += green * part, sum[2] += blue * part;
        const size_t texel_at = static_cast<size_t>(y * width + x);
        bright_[texel_at] = static_cast<uint16_t>((0.30f * red + 0.59f * green + 0.11f * blue) * 65535);
        if (is_lit_) {
            highs_[texel_at] = texel.high;
            continue;
        }
        const auto byte = [](float number) { return static_cast<uint8_t>(std::clamp(number, 0.0f, 1.0f) * 255 + 0.5f); };
        uint8_t* const to = &skin_.rgba[texel_at * 4];
        // relief_shaders.h reads them. The middle means nothing: it is where other skins say from where the picture is read.
        const GroundStyle& style = style_of(ground);
        // What is loose or soft is dull.
        const float loose = style.keeps * (1 - soft_step(0.10f, 0.25f, texel.gloss));
        to[0] = byte(style.moves ? 0.1f * style.moves - 0.04f : loose > style.keeps / 2 ? 0.6f - 0.14f * loose : 0.6f + 0.4f * std::clamp(texel.gloss, 0.0f, 1.0f));
        to[1] = byte(texel.glow > 0 ? 0.48f - 0.44f * std::min(texel.glow, 1.0f) : 0.6f + 0.4f * std::clamp(texel.metal, 0.0f, 1.0f));
        // skin_shaders.h turns the difference between two texels into a slope.
        to[2] = byte(0.5f + texel.high * (static_cast<float>(fine_) / 2.2f / kBump));
    }
}

// The skin of a floor that moves goes over a picture that stays, so that has no pattern: each line of a tile along the way has one colour.
void GroundPainter::even_out() {
    for (int at = 0; at < ground_.columns * ground_.rows; at++) {
        const int left = at % ground_.columns * kTile, top = at / ground_.columns * kTile, moves = style_of(ground_.ground(left, top)).moves;
        if (!moves) continue;
        const int across = moves > 2 ? 1 : ground_.width(), aside = moves > 2 ? ground_.width() : 1;
        for (int line = 0; line < kTile * 3; line++) {
            float* const first = &sums_[static_cast<size_t>((top * ground_.width() + left + line / 3 * aside) * 3 + line % 3)];
            float sum = 0;
            for (int i = 0; i < kTile; i++) sum += first[i * across * 3];
            for (int i = 0; i < kTile; i++) first[i * across * 3] = sum / kTile;
        }
    }
}

// How much brighter each texel is than the picture there. The first of the rows that lie on a line of the picture writes that down, too.
void GroundPainter::finish_row(int y) {
    const int width = ground_.width(), line = y / fine_;
    if (y % fine_ == 0) finish_line(line);
    if (is_lit_) skin_.small.resize(static_cast<size_t>((y + 1) * width * fine_), small_texel(SkinPainter::kLevel));
    uint8_t here = GroundStyle::kNothing;
    const auto bright_at = [&](int column, int row, float other) {
        // Pieces lie beside each other here and nowhere else (ground_pieces.h).
        const uint8_t ground = ground_.ground(column, row);
        if (ground == GroundStyle::kNothing || (ground != here && style_of(ground).sort == GroundStyle::kPiece)) return other;
        const float* const sum = &sums_[static_cast<size_t>((row * width + column) * 3)];
        return 0.30f * sum[0] + 0.59f * sum[1] + 0.11f * sum[2];
    };
    // From the middle of its pixel to that of a texel, in pixels
    const auto way = [&](int texel) { return middle_of(texel) - 0.5f; };
    const auto side = [](float far) { return far > 0.01f ? 1 : far < -0.01f ? -1 : 0; };
    const float down = way(y % fine_);
    const int below = side(down);
    for (int column = 0; column < width; column++) {
        if ((here = ground_.ground(column, line)) == GroundStyle::kNothing) continue;
        const float own = bright_at(column, line, 0), under = bright_at(column, line + below, own);
        for (int i = 0; i < fine_; i++) {
            const float right = way(i);
            const int next = side(right);
            const float beside = next ? bright_at(column + next, line, own) : own, slanted = next && below ? bright_at(column + next, line + below, beside + under - own) : next ? beside : under;
            const float upper = own + (beside - own) * std::fabs(right), lower = under + (slanted - under) * std::fabs(right), there = upper + (lower - upper) * std::fabs(down);
            const int x = column * fine_ + i;
            const size_t place = static_cast<size_t>(y * width * fine_ + x);
            const float bright = static_cast<float>(bright_[place]) / 257 * (is_lit_ ? light_at(x, y) : 1.0f);
            const uint8_t brighter = static_cast<uint8_t>(std::clamp(bright / std::max(there, 1.0f) * 128, 0.0f, 255.0f) + 0.5f);
            if (is_lit_) skin_.small[place] = small_texel((SkinPainter::kLevel & 0xffffff) | static_cast<uint32_t>(brighter) << 24);
            else skin_.rgba[place * 4 + 3] = brighter;
        }
    }
}

// What faces up or to the left is lighter.
float GroundPainter::light_at(int x, int y) const {
    const int width = ground_.width() * fine_, height = ground_.height() * fine_;
    const auto high = [&](int column, int row) { return highs_[static_cast<size_t>(std::clamp(row, 0, height - 1) * width + std::clamp(column, 0, width - 1))]; };
    const float falls = (high(x + 1, y) - high(x - 1, y) + high(x, y + 1) - high(x, y - 1)) * static_cast<float>(fine_) / 2;
    return 1 + std::clamp(0.30f * falls, -0.26f, 0.20f);
}

void GroundPainter::finish_line(int line) {
    const size_t width = static_cast<size_t>(ground_.width()), first = static_cast<size_t>(line) * width;
    picture_.rgba.resize((first + width) * 4);
    for (size_t i = first; i < first + width; i++) {
        const bool is_ground = ground_.grounds[i] != GroundStyle::kNothing;
        for (size_t part = 0; part < 3; part++) picture_.rgba[i * 4 + part] = is_ground ? static_cast<uint8_t>(sums_[i * 3 + part] + 0.5f) : uint8_t{0};
        // The game's shader leaves out what has no alpha at all.
        picture_.rgba[i * 4 + 3] = is_ground ? 1 : 255;
    }
}

uint32_t GroundSkin::texel(int x, int y) const {
    const size_t at = static_cast<size_t>(y) * static_cast<size_t>(width) + static_cast<size_t>(x);
    if (!small.empty()) return wide_texel(small[at]);
    uint32_t texel;
    std::memcpy(&texel, &rgba[at * 4], sizeof texel);
    return texel;
}

}  // namespace beyond
