#include "view/skin_painter.h"

#include <algorithm>
#include <cmath>
#include <cstring>

#include "view/skin_hands.h"
#include "view/soft_noise.h"

namespace beyond {

namespace {

constexpr float kEven = 0.55f;                  // how far a pixel has a say where a drawing has no direction,
constexpr float kAlong = 1.40f, kBeside = 0.50f;  // and where it has one: along it and across
constexpr float kReachOut = 3;                  // how far around a place it counts where a drawing runs to
constexpr float kPush = 1.35f;                  // how far places are read from beyond the middle of what is like them
constexpr float kSame = 60, kAlike = 30;        // colours this close are one kind (squared), and these are shades of one thing
constexpr float kHigh = 26, kRange = 66;        // how far bright stands out, and what fits into the map
constexpr float kGroove = 26;                   // how deep a line is, however dark that is
constexpr float kThin = 0.52f;                  // what is not seen of a line, so that it is thinner than its pixels

constexpr float kGrain = 0.75f, kGrainFrom = 17, kGrainTo = 26;  // how much lower the grain of wood is than it is drawn, and how high that is
constexpr int kIronDark = 150;                  // how much darker iron bands are than the wood below, of 255,
constexpr float kBandHigh = 18;                 // and how much higher
constexpr float kChipped = 0.50f;               // how much further a line reaches where a piece of stone has broken off beside it,
constexpr float kWorn = 0.16f, kWornHigh = 3;   // and how much lighter and higher the edges of stones are
constexpr float kCrackDeep = 13, kCrackDark = 0.28f, kCrackWide = 0.27f;  // how deep and how dark cracks are, and half their width in pixels

constexpr float kSay = 4096, kShare = 128;      // one, in the numbers of voters

// The sum of all products, which processors work out eight at a time.
template <int kCount>
float sum_of(const int16_t* one, const int16_t* other) {
    int32_t sum = 0;
    for (int i = 0; i < kCount; i++) sum += one[i] * other[i];
    return static_cast<float>(sum);
}

bool is_wood(uint8_t hand) { return hand == Matter::kWood || hand == Matter::kVarnish || hand == Hand::kStaves; }
bool breaks(uint8_t hand) {
    return hand == Matter::kStone || hand == Matter::kRough || hand == Hand::kRocks || hand == Matter::kWet || hand == Matter::kPlaster || hand == Matter::kMarble ||
        hand == Matter::kRoof;
}

float smooth(float from, float to, float at) {
    const float part = std::clamp((at - from) / (to - from), 0.0f, 1.0f);
    return part * part * (3 - 2 * part);
}

}  // namespace

SkinPainter::SkinPainter(int fine, bool is_lit) : fine_(fine), across_(fine * kTile + 2 * kMargin), is_lit_(is_lit), structures_(kPeriod * fine * kTile, kMargin) {
    for (int texel = 0; texel < across_; texel++) {
        const float at = kAround + (static_cast<float>(texel - kMargin) + 0.5f) / static_cast<float>(fine);  // in pixels
        // The corner number 0 lies between the first two pixels.
        nodes_[texel].first = static_cast<int>(at - 1) - kTaps / 2 + 1;
        for (int i = 0; i < kTaps; i++) {
            const float far = (at - static_cast<float>(nodes_[texel].first + i + 1)) / kReachOut, less = std::max(1 - far * far, 0.0f);
            nodes_[texel].say[i] = less * less;
        }
        wide_taps_[texel].first = static_cast<int>(at - 0.5f);
        wide_taps_[texel].say[1] = at - 0.5f - static_cast<float>(wide_taps_[texel].first);
        wide_taps_[texel].say[0] = 1 - wide_taps_[texel].say[1];
    }
    // It has to come to nothing softly, or its end is seen as a line beside every outline.
    for (int pixel = 0; pixel <= kAround; pixel++) {
        const float far = static_cast<float>(pixel) / (kAround + 1), less = 1 - far * far;
        far_[pixel] = less * less * less;
    }

    // Ways are counted without angles: how much of two sides belongs to one of them, from -1 to 1 and back. This is half the angle for that.
    const auto turn_of = [](int way) {
        const float at = static_cast<float>(way) * 4 / kWays, down = at < 1 ? at : at < 3 ? 2 - at : at - 4, over = (1 - std::fabs(down)) * (at > 1 && at < 3 ? -1.0f : 1.0f);
        return std::atan2(down, over) / 2;
    };
    // The say of a pixel falls quickly across a drawing and slowly along it. So the steps of a slanted line become straight, and a line that is
    // one pixel wide does not get lost.
    says_.resize(static_cast<size_t>(fine * fine * kSure * kWays * kVoters));
    int16_t* say = says_.data();
    for (int place = 0; place < fine * fine; place++) {
        const float x = (static_cast<float>(place / fine) + 0.5f) / static_cast<float>(fine), y = (static_cast<float>(place % fine) + 0.5f) / static_cast<float>(fine);
        for (int sure = 0; sure < kSure; sure++) {
            const float much = static_cast<float>(sure) / (kSure - 1), even = 1 / (kEven * kEven);
            const float along = even + much * (1 / (kAlong * kAlong) - even), beside = even + much * (1 / (kBeside * kBeside) - even);
            for (int way = 0; way < kWays; way++) {
                const float turn = turn_of(way), over = std::cos(turn), down = std::sin(turn);  // across the drawing
                float whole = 0;
                for (int voter = 0; voter < kVoters; voter++, say++) {
                    const int column = voter % kRow, row = voter / kRow;
                    const float dx = static_cast<float>(column - kFar) + 0.5f - x, dy = static_cast<float>(row - kFar) + 0.5f - y;
                    const float off = dx * over + dy * down, on = dy * over - dx * down;
                    *say = column > 2 * kFar ? int16_t{0} : static_cast<int16_t>(std::lround(kSay * std::exp(-0.5f * (beside * off * off + along * on * on))));
                    whole += static_cast<float>(*say);
                }
                // In the middle of a line of single pixels it is 1. The steeper that is, the thinner are its steps.
                const float thick = 1 + much * (std::max(std::fabs(over), std::fabs(down)) - 1), wide = std::sqrt(2 / beside);
                whole_.push_back(1 / (whole * std::erf(thick / (2 * wide))));
            }
        }
    }

    // Hand-made edges are never quite straight. The pattern goes on past its edges, and a margin of it lies around it.
    const int side = kPeriod * this->side();
    const auto field = [](int cells, int which) { return NoiseField(cells, cells, which); };
    const NoiseField wide = field(35, 301), narrow = field(97, 303);
    const NoiseField chip = field(14, 316), chip_edge = field(47, 317), worn = field(11, 318);
    const auto at = [&](const NoiseField& noise, int cells, int x, int y) {
        const double step = static_cast<double>(cells) / side;
        return static_cast<float>(noise.at((x + 0.5) * step, (y + 0.5) * step) - 0.5);
    };
    for (int column = -kMargin; column < side + kMargin; column++) {
        for (int row = -kMargin; row < side + kMargin; row++) {
            const int x = (column + side) % side, y = (row + side) % side;
            wobble_.push_back(0.52f * at(wide, 35, x, y) + 0.24f * at(narrow, 97, x, y));
            chips_.push_back(smooth(0.16f, 0.34f, at(chip, 14, x, y) + 0.25f * at(chip_edge, 47, x, y)));
            worn_.push_back(smooth(-0.30f, 0.30f, at(worn, 11, x, y)));
        }
    }
}

float SkinPainter::like(int one, int other) const {
    const Kind &a = kinds_[one], &b = kinds_[other];
    const float red = a.red - b.red, green = a.green - b.green, blue = a.blue - b.blue, alpha = a.alpha - b.alpha;
    return red * red + green * green + blue * blue + alpha * alpha;
}

void SkinPainter::sort_colours(const Patch& patch) {
    count_ = 0;
    kind_[kPixels] = 0;
    uint32_t known[kMost], last = 0;
    int found = -1;
    for (int i = 0; i < kPixels; i++) {
        const uint32_t colour = patch.colours[i];
        if (found < 0 || colour != last) {
            last = colour;
            found = -1;
            for (int k = 0; k < count_ && found < 0; k++) {
                if (known[k] == colour) found = k;
            }
        }
        if (found < 0) {
            Kind kind;
            kind.alpha = static_cast<float>(colour >> 24);
            const float there = kind.alpha / 255;
            kind.red = static_cast<float>(colour & 255) * there;
            kind.green = static_cast<float>(colour >> 8 & 255) * there;
            kind.blue = static_cast<float>(colour >> 16 & 255) * there;
            kind.bright = 0.30f * kind.red + 0.59f * kind.green + 0.11f * kind.blue;
            const bool is_full = count_ == kMost;
            const int here = is_full ? kMost - 1 : count_;
            const Kind before = kinds_[here];
            kinds_[here] = kind;
            float least = kSame;
            for (int k = 0; k < count_ - (is_full ? 1 : 0); k++) {
                const float far = like(k, here);
                if (far > least && !(is_full && found < 0)) continue;
                found = k;
                least = far;
            }
            if (is_full) {
                kinds_[here] = before;
            } else if (found < 0) {
                known[count_] = colour;
                found = count_++;
            }
        }
        kind_[i] = static_cast<uint8_t>(found);
    }
}

// Where the outlines around every texel run to. At each corner between four pixels the colours change into some direction. Seen from a little
// further away these agree along a line, even if that is a flight of steps, and they do not at the corner of a stone.
void SkinPainter::find_ways(const Patch& patch) {
    float colours[5][kPixels];
    for (int i = 0; i < kPixels; i++) {
        const Kind& kind = kinds_[kind_[i]];
        colours[0][i] = kind.red;
        colours[1][i] = kind.green;
        colours[2][i] = kind.blue;
        colours[3][i] = kind.alpha;
        colours[4][i] = lines_[i];
    }
    // How much more they change across than down, the same at half a right angle, and in all. The last column and row only fill up the numbers.
    float changes[3][kPixels] = {};
    for (const float* const colour : colours) {
        for (int i = 0; i < kPixels - kSide - 1; i++) {
            const float falling = colour[i + kSide + 1] - colour[i], rising = colour[i + 1] - colour[i + kSide], right = falling + rising, below = falling - rising;
            changes[0][i] += right * right;
            changes[1][i] += right * below;
            changes[2][i] += below * below;
        }
    }
    for (int i = 0; i < kPixels; i++) {
        const float over = changes[0][i], both = changes[1][i], down = changes[2][i], much = 1 / std::sqrt(over + down + 0.01f);
        changes[0][i] = (over - down) * much;
        changes[1][i] = 2 * both * much;
        changes[2][i] = (over + down) * much;
    }
    float sums[3][kTexels];
    for (int part = 0; part < 3; part++) {
        float down[kAcross][kSide], turned[kSide][kAcross];
        for (int y = 0; y < across_; y++) {
            const float* const say = nodes_[y].say;
            const float* const from = &changes[part][nodes_[y].first * kSide];
            for (int x = 0; x < kSide; x++) {
                down[y][x] = say[0] * from[x] + say[1] * from[x + kSide] + say[2] * from[x + 2 * kSide] + say[3] * from[x + 3 * kSide] + say[4] * from[x + 4 * kSide] +
                    say[5] * from[x + 5 * kSide];
            }
        }
        for (int x = 0; x < kSide; x++) {
            for (int y = 0; y < across_; y++) turned[x][y] = down[y][x];
        }
        for (int x = 0; x < across_; x++) {
            const float* const say = nodes_[x].say;
            const float* const from = turned[nodes_[x].first];
            float* const to = &sums[part][x * across_];
            for (int y = 0; y < across_; y++) {
                to[y] = say[0] * from[y] + say[1] * from[y + kAcross] + say[2] * from[y + 2 * kAcross] + say[3] * from[y + 3 * kAcross] + say[4] * from[y + 4 * kAcross] +
                    say[5] * from[y + 5 * kAcross];
            }
        }
    }
    constexpr float kLittle = 0.39f * 0.39f, kMuch = 0.56f * 0.56f, kQuarter = kWays / 4;
    for (int i = 0; i < across_ * across_; i++) {
        const float over = sums[0][i], both = sums[1][i], all = sums[2][i] + 0.01f, much = over * over + both * both, unsure = all * all;
        const float share = both / (std::fabs(over) + std::fabs(both) + 0.0001f), at = over >= 0 ? share : 2 - share;
        const int sure = (much > kLittle * unsure ? 1 : 0) + (much > kMuch * unsure ? 1 : 0), way = static_cast<int>(at * kQuarter + (kWays + 0.5f)) & (kWays - 1);
        way_[i] = sure * kWays + way;
    }
    // Where the drawing of wood has none, and there are only a few shades of it, it runs like its fibres.
    if (!is_wood_) return;
    constexpr float kFaint = 400;
    for (int i = 0; i < across_ * across_; i++) {
        if (way_[i] >= kWays || sums[2][i] > kFaint) continue;
        const int column = (i / across_ + fine_ * kAround - kMargin) / fine_, row = (i % across_ + fine_ * kAround - kMargin) / fine_;
        const uint8_t hand = patch.hands[row * kSide + column];
        if (is_wood(hand)) way_[i] = (kSure - 1) * kWays + (hand == Hand::kStaves ? 0 : kWays / 2);
    }
}

// Every pixel around a texel votes for its own kind. That with the most votes says how it looks there, and the picture is read in the middle of
// what is like it nearby, so nothing of its neighbour comes in.
void SkinPainter::cast_votes(const float* wobble) {
    float mean = 0;
    for (int k = 0; k < count_; k++) mean += kinds_[k].bright / static_cast<float>(count_);
    for (int k = 0; k < count_; k++) {
        say_[k] = 1.18f - 0.30f * kinds_[k].bright / 255;  // of a dark line and what it encloses, the line is the one that counts
        lean_[k] = std::clamp((kinds_[k].bright - mean) / 60, -1.0f, 1.0f);
        for (int other = 0; other < count_; other++) {
            const float far = like(k, other) / (2 * kAlike * kAlike);
            shades_[k][other] = far > 3 ? 0 : std::exp(-far);
        }
    }
    const int first = (fine_ * kAround - kMargin) / fine_, last = (fine_ * (kAround + kTile) + kMargin - 1) / fine_;
    for (int column = first; column <= last; column++) {
        for (int row = first; row <= last; row++) cast_votes_in(column, row, wobble);
    }
}

// Reading between four pixels mixes their colours. Of those that are not wanted there nothing must come in, so the place moves to the middle of
// the others. A line that runs aslant has only its corners in common, there it is the middle of one of its pixels.
void SkinPainter::clean(const uint8_t* here, const float* shades, float& x, float& y) const {
    x = std::clamp(x, -2.4f, 2.4f);
    y = std::clamp(y, -2.4f, 2.4f);
    const int column = static_cast<int>(x + 8) - 8, row = static_cast<int>(y + 8) - 8;
    const float u = x - static_cast<float>(column), v = y - static_cast<float>(row);
    const uint8_t* const corner = here + row * kSide + column;
    const float a = (1 - u) * (1 - v) * shades[corner[0]], b = u * (1 - v) * shades[corner[1]], c = (1 - u) * v * shades[corner[kSide]], d = u * v * shades[corner[kSide + 1]];
    const float all = a + b + c + d;
    if (all > 0.98f || all < 0.001f) return;
    const float a2 = a * a, b2 = b * b, c2 = c * c, d2 = d * d, all2 = a2 + b2 + c2 + d2, much = std::min((1 - all) * 4, 1.0f);
    const float across = (b + d) / all, down = (c + d) / all;
    x = static_cast<float>(column) + across + ((b2 + d2) / all2 - across) * much;
    y = static_cast<float>(row) + down + ((c2 + d2) / all2 - down) * much;
}

// At all texels in a pixel, which have the same voters.
void SkinPainter::cast_votes_in(int column, int row, const float* wobble) {
    const int inside = fine_ * kAround - kMargin;         // texels from the edge of the patch to the first one
    const int from_x = std::max(column * fine_ - inside, 0), to_x = std::min((column + 1) * fine_ - inside, across_);
    const int from_y = std::max(row * fine_ - inside, 0), to_y = std::min((row + 1) * fine_ - inside, across_);
    const uint8_t* const here = &kind_[row * kSide + column];
    // Lines are seen a little further than from beside them.
    bool has_lines = false;
    for (int line = -2; line <= 2; line++) {
        const int16_t* const beside = &lines_[(row + line) * kSide + column];
        has_lines = has_lines || (beside[-2] | beside[-1] | beside[0] | beside[1] | beside[2]) != 0;
    }
    int16_t lines[kVoters], masks_of_lines[kVoters];
    for (int line = 0; line < kVoters / kRow && has_lines; line++) std::memcpy(&lines[line * kRow], &lines_[(row + line - kFar) * kSide + column - kFar], kRow * sizeof(int16_t));
    for (int voter = 0; voter < kVoters && has_lines; voter++) masks_of_lines[voter] = lines[voter] != 0;
    // An outline comes to a texel only if there is another kind on that side. And only what lies beside the pixel can win there.
    int list[9] = {here[0]}, count = 1;
    bool differs[3][3];
    for (int down = 0; down < 3; down++) {
        for (int over = 0; over < 3; over++) {
            const int kind = here[(down - 1) * kSide + over - 1];
            differs[over][down] = kind != here[0];
            if (std::find(list, list + count, kind) == list + count) list[count++] = kind;
        }
    }
    int16_t masks[9][kVoters], likes[9][3][kVoters];
    bool has_likes[9] = {};
    uint8_t voters[kVoters];
    if (count > 1) {
        for (int line = 0; line < kVoters / kRow; line++) std::memcpy(&voters[line * kRow], here + (line - kFar) * kSide - kFar, kRow);
        for (int slot = 0; slot < count; slot++) {
            const uint8_t kind = static_cast<uint8_t>(list[slot]);
            for (int voter = 0; voter < kVoters; voter++) masks[slot][voter] = voters[voter] == kind;
        }
    }
    const float step = 1 / static_cast<float>(fine_);
    for (int x = from_x; x < to_x; x++) {
        const int left = x + inside - column * fine_, west = 2 * left + 1 > fine_ ? 1 : 0, east = 2 * left + 1 < fine_ ? 1 : 2;
        for (int y = from_y; y < to_y; y++) {
            const int i = x * across_ + y, top = y + inside - row * fine_, north = 2 * top + 1 > fine_ ? 1 : 0, south = 2 * top + 1 < fine_ ? 1 : 2;
            const size_t voices = static_cast<size_t>((left * fine_ + top) * kSure * kWays + way_[i]);
            const int16_t* const says = &says_[voices * kVoters];
            bright_[i] = kinds_[here[0]].bright;
            aside_[0][i] = aside_[1][i] = 0;
            line_[i] = deep_[i] = 0;
            if (has_lines) {
                const float there = sum_of<kVoters>(says, masks_of_lines);
                line_[i] = there * whole_[voices];
                deep_[i] = sum_of<kVoters>(says, lines) / (there * 255 + 1);
            }
            bool is_near = false;
            for (int over = west; over <= east; over++) {
                for (int down = north; down <= south; down++) is_near = is_near || differs[over][down];
            }
            if (!is_near) continue;
            float most = 0, second = 0, sum = 0, all = 0;
            int best = 0;
            for (int slot = 0; slot < count; slot++) {
                const int kind = list[slot];
                const float vote = sum_of<kVoters>(says, masks[slot]) * (1 / kSay) * say_[kind] * (1 + wobble[i] * lean_[kind]), clear = vote * vote * vote * vote;
                sum += clear * kinds_[kind].bright;
                all += clear;
                best = vote > most ? slot : best;
                second = std::max(second, std::min(most, vote));
                most = std::max(most, vote);
            }
            bright_[i] = sum / all;
            if (second < 0.01f * most) continue;
            if (!has_likes[best]) {
                has_likes[best] = true;
                int16_t shares[kMost];
                for (int kind = 0; kind < count_; kind++) shares[kind] = static_cast<int16_t>(shades_[list[best]][kind] * kShare + 0.5f);
                for (int voter = 0; voter < kVoters; voter++) likes[best][0][voter] = shares[voters[voter]];
                for (int voter = 0; voter < kVoters; voter++) {
                    likes[best][1][voter] = static_cast<int16_t>(likes[best][0][voter] * (voter % kRow - kFar));
                    likes[best][2][voter] = static_cast<int16_t>(likes[best][0][voter] * (voter / kRow - kFar));
                }
            }
            const float own_x = (static_cast<float>(left) + 0.5f) * step - 0.5f, own_y = (static_cast<float>(top) + 0.5f) * step - 0.5f;  // from the middle of the pixel
            const float each = 1 / sum_of<kVoters>(says, likes[best][0]);
            float to_x_ = own_x + (sum_of<kVoters>(says, likes[best][1]) * each - own_x) * kPush, to_y_ = own_y + (sum_of<kVoters>(says, likes[best][2]) * each - own_y) * kPush;
            clean(here, shades_[list[best]], to_x_, to_y_);
            // A contour between two kinds runs where both have the same, and not from texel to texel, so nothing moves there.
            const float sure = std::min((1 - second / most) * 2.8f, 1.0f);
            aside_[0][i] = (to_x_ - own_x) * sure;
            aside_[1][i] = (to_y_ - own_y) * sure;
        }
    }
}

// How bright it is around every texel. What is not there does not count.
void SkinPainter::find_wide() {
    float bright[kPixels], there[kPixels];
    for (int i = 0; i < kPixels; i++) {
        bright[i] = kinds_[kind_[i]].bright;
        there[i] = kinds_[kind_[i]].alpha / 255 + 0.001f;
    }
    // Down, and laid on its side for the next time
    const auto soften = [&](float* numbers) {
        float rows[kSide + 2 * kAround][kSide] = {}, sum[kSide];
        std::copy_n(numbers, kPixels, rows[kAround]);
        for (int y = 0; y < kSide; y++) {
            const float* const from = rows[y];
            for (int x = 0; x < kSide; x++) {
                sum[x] = far_[4] * (from[x] + from[x + 8 * kSide]) + far_[3] * (from[x + kSide] + from[x + 7 * kSide]) + far_[2] * (from[x + 2 * kSide] + from[x + 6 * kSide]) +
                    far_[1] * (from[x + 3 * kSide] + from[x + 5 * kSide]) + from[x + 4 * kSide];
            }
            for (int x = 0; x < kSide; x++) numbers[x * kSide + y] = sum[x];
        }
    };
    for (float* const numbers : {bright, there}) {
        soften(numbers);
        soften(numbers);
    }
    for (int i = 0; i < kPixels; i++) bright[i] /= there[i];
    // It is laid on its side here, too.
    float right[kAcross][kSide];
    for (int x = 0; x < kSide; x++) {
        for (int y = 0; y < across_; y++) right[y][x] = bright[wide_taps_[y].first * kSide + x] * wide_taps_[y].say[0] + bright[(wide_taps_[y].first + 1) * kSide + x] * wide_taps_[y].say[1];
    }
    for (int x = 0; x < across_; x++) {
        const Taps& taps = wide_taps_[x];
        for (int y = 0; y < across_; y++) wide_[x * across_ + y] = right[y][taps.first] * taps.say[0] + right[y][taps.first + 1] * taps.say[1];
    }
}

// Shades of wood that are close to each other are its grain. One sees them and cannot feel them.
void SkinPainter::smooth_wood(const Patch& patch, float* high) const {
    const int inside = fine_ * kAround - kMargin;
    for (int i = 0; i < across_ * across_; i++) {
        if (is_wood(patch.hands[(i % across_ + inside) / fine_ * kSide + (i / across_ + inside) / fine_])) high[i] *= 1 - kGrain * (1 - smooth(kGrainFrom, kGrainTo, std::fabs(high[i])));
    }
}

// What the drawing is too coarse to show
void SkinPainter::lay_structure(const Patch& patch, int column, int row, float* high, float* tones) const {
    const int inside = fine_ * kAround - kMargin, left = column % kPeriod * side() - kMargin, top = row % kPeriod * side() - kMargin;
    const uint8_t hand = patch.hands[0];
    const bool is_one = std::all_of(std::begin(patch.hands), std::end(patch.hands), [&](uint8_t other) { return other == hand; });
    for (int x = 0; x < across_; x++) {
        for (int y = 0; y < across_;) {
            // A whole column, or the part of it in this pixel
            const int pixel = (y + inside) / fine_, end = is_one ? across_ : std::min((pixel + 1) * fine_ - inside, across_);
            const FineStructures::Texel* const from = structures_.at(FineStructures::of(is_one ? hand : patch.hands[pixel * kSide + (x + inside) / fine_]), left + x, top);
            for (; y < end; y++) {
                high[x * across_ + y] += from[y].high;
                tones[x * across_ + y] *= from[y].tone;
            }
        }
    }
}

// Along its edges stone is a little lighter where hands and years have worn it, and here and there a piece has broken off.
void SkinPainter::wear_edges(const Patch& patch, int column, int row, float* high, float* tones) const {
    const int side = this->side(), pattern = kPeriod * side + 2 * kMargin, inside = fine_ * kAround - kMargin;
    for (int x = 0; x < across_; x++) {
        const size_t from = static_cast<size_t>((column % kPeriod * side + x) * pattern + row % kPeriod * side);
        for (int y = 0; y < across_; y++) {
            const int i = x * across_ + y;
            if (line_[i] < 0.05f) continue;
            const uint8_t hand = patch.hands[(y + inside) / fine_ * kSide + (x + inside) / fine_];
            float line = smooth(kThin, 1, line_[i]);
            if (breaks(hand)) {
                line = std::max(line, 0.8f * smooth(kThin, 1, line_[i] + kChipped * chips_[from + static_cast<size_t>(y)]));
                const float edge = smooth(0.05f, 0.40f, line_[i]) * (1 - line) * worn_[from + static_cast<size_t>(y)];
                tones[i] *= 1 + kWorn * edge;
                high[i] += kWornHigh * edge;
            }
            tones[i] *= 1 - line * deep_[i];
            high[i] += hand == Hand::kBand ? kBandHigh * line : -kGroove * line;
        }
    }
}

// A thin one that comes in from an edge of the cell and ends somewhere in it.
void SkinPainter::crack(int number, float* high, float* tones) const {
    const auto roll = [&](int which) { return static_cast<float>(chance(number, which, 320)); };
    constexpr int kParts = 5;
    const float turn = roll(0) * 6.2832f, wide = kCrackWide * static_cast<float>(fine_), length = (1.0f + 0.9f * roll(1)) * static_cast<float>(fine_);
    const float middle = static_cast<float>(across_) / 2, half = static_cast<float>(side()) / 2;
    // It begins at the edge that lies on this side of the middle, and goes past that, now more to the left and now more to the right.
    const float out = half / std::max(std::fabs(std::cos(turn)), std::fabs(std::sin(turn)));
    float x = middle + out * std::cos(turn), y = middle + out * std::sin(turn), way = turn + 3.1416f + (roll(2) - 0.5f) * 0.9f;
    float left_over = 1;
    for (int part = 0; part < kParts; part++) {
        way += (roll(10 + part) - 0.5f) * 1.7f;
        const float over = std::cos(way), down = std::sin(way), end = left_over - 1.0f / kParts;
        const int first_x = std::max(static_cast<int>(std::min(x, x + over * length) - wide) - 1, 0), last_x = std::min(static_cast<int>(std::max(x, x + over * length) + wide) + 2, across_);
        const int first_y = std::max(static_cast<int>(std::min(y, y + down * length) - wide) - 1, 0), last_y = std::min(static_cast<int>(std::max(y, y + down * length) + wide) + 2, across_);
        for (int column = first_x; column < last_x; column++) {
            for (int row = first_y; row < last_y; row++) {
                const float dx = static_cast<float>(column) + 0.5f - x, dy = static_cast<float>(row) + 0.5f - y, along = std::clamp((dx * over + dy * down) / length, 0.0f, 1.0f);
                const float far = std::hypot(dx - over * length * along, dy - down * length * along), here = wide * (0.45f + 0.55f * (left_over + (end - left_over) * along));
                const float much = smooth(here + 0.75f, here - 0.35f, far);
                if (much <= 0) continue;
                const int i = column * across_ + row;
                high[i] -= kCrackDeep * much * 0.6f;
                tones[i] *= 1 - kCrackDark * much;
            }
        }
        x += over * length;
        y += down * length;
        left_over = end;
    }
}

// What faces up or to the left is lighter, and it is darker where it lies deep.
void SkinPainter::light(const float* high, float* tones) const {
    constexpr float kFacing = 0.011f, kMostFacing = 0.30f, kDeepest = 0.16f;
    for (int x = kMargin; x < across_ - kMargin; x++) {
        for (int y = kMargin; y < across_ - kMargin; y++) {
            const float* const here = &high[x * across_ + y];
            const float falls = here[across_ + 1] - here[-across_ - 1] + 0.7f * (here[across_] - here[-across_]) + 0.7f * (here[1] - here[-1]);
            tones[x * across_ + y] *= (1 + std::clamp(kFacing * falls, -kMostFacing, kMostFacing)) * (1 - kDeepest * smooth(-4, -30, here[0]));
        }
    }
}

void SkinPainter::paint(const Patch& patch, int column, int row, uint32_t* to, int stride) {
    const auto has = [&](int hand) { return std::memchr(patch.hands, hand, sizeof patch.hands) != nullptr; };
    const bool is_clear = has(Hand::kClear);
    sort_colours(patch);
    for (int i = 0; i < kPixels; i++) lines_[i] = patch.hands[i] == Hand::kBand ? kIronDark : patch.lines[i];
    const int side = this->side(), pattern = kPeriod * side + 2 * kMargin, texels = across_ * across_;
    float wobble[kTexels] = {};
    for (int x = 0; x < across_ && !is_clear; x++) {
        const size_t from = static_cast<size_t>((column % kPeriod * side + x) * pattern + row % kPeriod * side);
        std::copy_n(&wobble_[from], across_, &wobble[x * across_]);
    }
    is_wood_ = has(Hand::kStaves) || has(Matter::kWood) || has(Matter::kVarnish);
    find_ways(patch);
    cast_votes(wobble);
    find_wide();

    // Bright stands out and dark lies deep, compared with what is around it.
    float high[kTexels], soft[kTexels];
    for (int i = 0; i < texels; i++) {
        const float up = (bright_[i] - wide_[i]) / kHigh;
        high[i] = up / (1 + std::fabs(up) * 0.8f) * (kHigh * 1.25f);
    }
    if (is_wood_) smooth_wood(patch, high);
    float tones[kTexels];
    std::fill_n(tones, texels, 1.0f);
    if (!is_clear) lay_structure(patch, column, row, high, tones);
    wear_edges(patch, column, row, high, tones);
    if (patch.crack) crack(patch.crack, high, tones);
    if (is_lit_) light(high, tones);
    // They are a little softer than the outlines.
    for (int x = kMargin; x < across_ - kMargin; x++) {
        const float* const from = &high[x * across_];
        for (int y = 0; y < across_; y++) {
            soft[x * across_ + y] = (from[y - 2 * across_] + from[y + 2 * across_]) * (1 / 16.0f) + (from[y - across_] + from[y + across_]) * (4 / 16.0f) + from[y] * (6 / 16.0f);
        }
    }
    constexpr float kFurthest = static_cast<float>(kReach);
    const auto byte_of = [](float part) { return static_cast<uint32_t>(std::clamp(part, 0.0f, 1.0f) * 255 + 0.5f); };
    const auto tone_of = [](float tone) { return static_cast<uint32_t>(std::clamp(tone * 128, 0.0f, 255.0f) + 0.5f); };
    const auto way_of = [&](float aside) { return static_cast<uint32_t>(std::clamp(aside / (2 * kFurthest), -0.5f, 0.5f) * 254 + 128.5f); };
    for (int x = 0; x < side; x++) {
        for (int y = 0; y < side; y++) {
            const int place = (x + kMargin) * across_ + y + kMargin;
            const float* const from = &soft[place];
            const float height = (from[-2] + from[2]) * (1 / 16.0f) + (from[-1] + from[1]) * (4 / 16.0f) + from[0] * (6 / 16.0f);
            to[y * stride + x] = way_of(aside_[0][place]) | way_of(aside_[1][place]) << 8 | byte_of(height / kRange + 0.5f) << 16 | tone_of(tones[place]) << 24;
        }
    }
    if (!has(Hand::kSquares)) return;
    for (int i = 0; i < side * side; i++) {
        const int x = i % side, y = i / side;
        if (patch.hands[(y / fine_ + kAround) * kSide + x / fine_ + kAround] == Hand::kSquares) to[y * stride + x] = square(x, y, fine_);
    }
}

void SkinPainter::paint_squares(uint32_t* to, int stride) const {
    for (int y = 0; y < side(); y++) {
        for (int x = 0; x < side(); x++) to[y * stride + x] = square(x, y, fine_);
    }
}

uint32_t SkinPainter::square(int x, int y, int fine) {
    const auto way = [&](int at) {
        const double aside = 0.5 - (at % fine + 0.5) / fine;
        return static_cast<uint32_t>(std::lround((aside / (2 * kReach) + 0.5) * 255));
    };
    return way(x) | way(y) << 8 | (kLevel & 0xffff0000);
}

}  // namespace beyond
