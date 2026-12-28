#include "view/ground_leaves.h"

#include <algorithm>
#include <cmath>

#include "view/cells.h"
#include "view/chance.h"
#include "view/leaf_fall.h"

namespace beyond {

namespace {

constexpr int kCell = 3;                // pixels, in which so many of them lie together
constexpr float kReach = 3.6f;          // As far as one of them reaches from its middle, with its shadow
constexpr float kShadow = 0.42f;        // so many pixels to the right and down from what it falls from
constexpr Paint kOld = 0x5a4128;        // what has lain there for some weeks

}  // namespace

GroundLeaves::GroundLeaves(const GroundPlan& ground, int fine)
    : ground_(ground), fall_(*ground.fall), fine_(fine), across_(ground.width() / kCell), down_(ground.height() / kCell), first_{0}, row_(static_cast<size_t>(ground.width() * fine)) {}

bool GroundLeaves::step() {
    constexpr int kRows = 12;
    const int row = static_cast<int>(first_.size()) - 1;
    if (row >= down_) return false;
    for (int next = row; next < std::min(row + kRows, down_); next++) {
        for (int column = 0; column < across_; column++) drop(column, next);
        first_.push_back(leaves_.size());
    }
    return true;
}

void GroundLeaves::drop(int column, int row) {
    const float much = fall_.at((static_cast<float>(column) + 0.5f) * kCell, (static_cast<float>(row) + 0.5f) * kCell);
    if (much <= 0.01f) return;
    const bool autumn = fall_.season.is(Season::kAutumn);
    const int which = 760 + ground_.number * 31;
    const float many = autumn ? 3.6f * std::pow(much, 1.7f) : 3.4f * std::pow(much, 1.5f);
    const int all = static_cast<int>(many + static_cast<float>(chance(column * 40, row, which)));
    for (int i = 0; i < all; i++) {
        const auto roll = [&](int number) { return static_cast<float>(chance(column * 40 + 1 + i * 7 + number, row, which)); };
        Leaf leaf;
        leaf.x = (static_cast<float>(column) + roll(0)) * kCell, leaf.y = (static_cast<float>(row) + roll(1)) * kCell;
        const float way = 6.2832f * roll(2);
        leaf.across = std::cos(way), leaf.down = std::sin(way), leaf.own = roll(3);
        if (autumn) {
            leaf.shape = leaf.own < 0.42f ? kPointed : leaf.own < 0.72f ? kLobed : kRound;
            leaf.half = (leaf.shape == kLobed ? 1.55f : 1.45f) + 0.55f * roll(4), leaf.wide = leaf.half * (leaf.shape == kPointed ? 0.52f : leaf.shape == kLobed ? 1.0f : 0.72f);
        } else {
            leaf.shape = kPetal;
            leaf.half = 0.62f + 0.26f * roll(4), leaf.wide = leaf.half * 0.74f;
        }
        const float end_x = 0.9f * leaf.half * leaf.across, end_y = 0.9f * leaf.half * leaf.down;
        const auto can = [&](float x, float y) { return LeafFall::can_lie_on(ground_.ground(static_cast<int>(std::floor(x)), static_cast<int>(std::floor(y)))); };
        if (!can(leaf.x, leaf.y) || !can(leaf.x - end_x, leaf.y - end_y) || !can(leaf.x + end_x, leaf.y + end_y)) continue;
        const float first = roll(5), second = roll(6);
        const Colour tone = fallen_tone(fall_.colours_at(leaf.x, leaf.y, static_cast<double>(first), static_cast<double>(second)), fall_.season, static_cast<double>(std::fmod(first * 5.3f + second, 1.0f)));
        leaf.colour = {tone.red, tone.green, tone.blue};
        leaves_.push_back(leaf);
    }
}

// From 1 on its rib to 0 at its edge, and below that outside of it. `along` goes from -1 at its stem to 1 at its tip, and `aside` counts in halves of its width.
float GroundLeaves::inside(const Leaf& leaf, float along, float aside) {
    const float beyond = std::fabs(along) - 1;
    switch (leaf.shape) {
        case kLobed: {
            // Five points around its middle, and none where its stem is
            const float far = std::hypot(along, aside), turn = std::atan2(aside, along);
            return 1 - far / ((0.46f + 0.54f * std::fabs(std::cos(2.5f * turn))) * (0.86f + 0.14f * std::cos(turn)));
        }
        case kPointed: {
            const float wide = beyond > 0 ? 0 : (1 - along * along) * (1.06f - 0.30f * along), stem = along < -0.8f && along > -1.4f ? 0.16f / leaf.wide : 0;
            return wide + stem <= 0 ? -beyond * leaf.half / leaf.wide - std::fabs(aside) : 1 - std::fabs(aside) / std::max(wide, stem);
        }
        default: {
            const float far = std::hypot(along * (along > 0 && leaf.shape == kRound ? 0.92f : 1.0f), aside);
            return leaf.shape == kPetal ? 1 - far - 0.35f * bell(aside / 0.4f) * std::max(along - 0.5f, 0.0f) * 2 : 1 - far;
        }
    }
}

void GroundLeaves::find_row(int y, int begin, int end) {
    const float at_y = (static_cast<float>(y) + 0.5f) / static_cast<float>(fine_);
    const int from = begin * kTile * fine_, to = end * kTile * fine_;
    for (int x = from; x < to; x++) {
        Cover& cover = row_[static_cast<size_t>(x)];
        cover = {};
        // It changes softly over many texels.
        cover.heap = x % 4 && x > from ? row_[static_cast<size_t>(x - 1)].heap : fall_.at((static_cast<float>(x) + 2) / static_cast<float>(fine_), at_y);
    }
    const int first = std::clamp(static_cast<int>((at_y - kReach) / kCell), 0, down_ - 1), last = std::clamp(static_cast<int>((at_y + kReach) / kCell), 0, down_ - 1);
    for (size_t i = first_[static_cast<size_t>(first)]; i < first_[static_cast<size_t>(last) + 1]; i++) {
        const Leaf& leaf = leaves_[i];
        const float reach = leaf.half * (leaf.shape == kPointed ? 1.4f : 1.0f) + 0.9f;
        if (std::fabs(leaf.y - at_y) > reach) continue;
        paint(leaf, at_y, std::max(static_cast<int>((leaf.x - reach) * static_cast<float>(fine_)), from), std::min(static_cast<int>((leaf.x + reach) * static_cast<float>(fine_)) + 1, to));
    }
}

void GroundLeaves::paint(const Leaf& leaf, float at_y, int from, int to) {
    const bool is_petal = leaf.shape == kPetal;
    const float texel = 1 / static_cast<float>(fine_), soft = texel / leaf.wide;
    // Its sides are bent up a little, so that one of them looks to the light, which comes from the left and from behind.
    const float turned = 0.6f * leaf.down - 0.8f * leaf.across, below = at_y - leaf.y;
    for (int x = from; x < to; x++) {
        const float right = (static_cast<float>(x) + 0.5f) * texel - leaf.x;
        const auto in_at = [&](float by) {
            const float there_x = right - by, there_y = below - by;
            return inside(leaf, (there_x * leaf.across + there_y * leaf.down) / leaf.half, (there_y * leaf.across - there_x * leaf.down) / leaf.wide);
        };
        const float in = in_at(0), much = soft_step(-0.35f * soft, 0.65f * soft, in);
        Cover& cover = row_[static_cast<size_t>(x)];
        if (much < 1) {
            const float shade = (is_petal ? 0.16f : 0.34f) * soft_step(-1.6f * soft - 0.1f, 0.9f * soft, in_at(is_petal ? 0.6f * kShadow : kShadow)) * (1 - much);
            cover.light *= 1 - shade, cover.red *= 1 - shade, cover.green *= 1 - shade, cover.blue *= 1 - shade;
        }
        if (much <= 0) continue;
        const float aside = (below * leaf.across - right * leaf.down) / leaf.wide;
        float bright = 1 - (is_petal ? 0.06f : 0.15f) * turned * std::clamp(aside * 4, -1.0f, 1.0f), brown = 0;
        if (!is_petal) bright *= 1 - 0.20f * bell(aside * leaf.wide / 0.26f), brown = 0.45f * leaf.own * (1 - soft_step(0, 0.5f, in));
        const Paint colour = mixed(leaf.colour, kOld, brown);
        const float left = 1 - much;
        cover.red = cover.red * left + colour.red * bright * much, cover.green = cover.green * left + colour.green * bright * much, cover.blue = cover.blue * left + colour.blue * bright * much;
        cover.much = cover.much * left + much;
        cover.high = cover.high * left + (is_petal ? 0.05f : 0.10f + 0.20f * std::min(std::fabs(aside), 1.0f)) * much;
    }
}

void GroundLeaves::lay(const GroundPlace& here, GroundTexel& texel) const {
    const Cover& cover = row_[static_cast<size_t>(here.x)];
    if (cover.heap <= 0.01f && cover.much <= 0) return;
    const bool autumn = fall_.season.is(Season::kAutumn);
    // Below many of them are others that one no longer tells apart.
    const float old = autumn ? 0.80f * soft_step(0.45f, 0.85f, cover.heap + 0.05f * here.rough) : 0, heap = autumn ? 0.42f * soft_step(0.35f, 1, cover.heap) : 0;
    if (old > 0) texel.cover({kOld.red * (1 + 0.16f * here.fine), kOld.green * (1 + 0.16f * here.fine), kOld.blue * (1 + 0.16f * here.fine)}, old);
    texel.high += (0.05f + heap - texel.high) * std::max(old, cover.much) + cover.high * cover.much;
    const float left = 1 - cover.much, bright = 1 + 0.04f * here.rough + 0.03f * here.fine;
    texel.red = texel.red * cover.light * left + cover.red * bright, texel.green = texel.green * cover.light * left + cover.green * bright, texel.blue = texel.blue * cover.light * left + cover.blue * bright;
    texel.gloss += ((autumn ? 0.16f : 0.10f) - texel.gloss) * std::max(cover.much, old);
    texel.metal *= left;
}

}  // namespace beyond
