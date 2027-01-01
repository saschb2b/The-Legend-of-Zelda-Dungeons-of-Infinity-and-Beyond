#include "view/outlines.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <utility>

#include "view/skin_hands.h"

namespace beyond {

namespace {

constexpr int kDark = 74;            // no line is brighter than this,
constexpr int kLess = 166;           // or than so much of what is around it, of 256
constexpr int kRed = 80;             // and what has more red than this and hardly anything else is none either
constexpr uint8_t kNothing = 255;    // as bright counts what is not there,
constexpr int kMost = 254;           // and so bright can everything else be
constexpr int kSeam = 222, kRidge = 296;  // a seam is as bright as this or less, and an edge as this or more
constexpr size_t kFar = 2;           // pixels that a line is away from what it belongs to, at most
constexpr size_t kKnot = 16;         // pixels of a dark spot in which lines meet, at most,
constexpr int kEnds = 5;             // and pixels of lines that touch it, at least,
constexpr int kKnotShades = 12;      // and so much brighter are some of it
constexpr float kDarkest = 0.33f;    // what is left of the light in the middle of a black line,
constexpr float kLighter = 0.34f;    // and so much more where it is as bright as what it belongs to

// The places around a pixel, the closest ones first, and where each ring of them ends.
struct Way {
    int8_t across, down;
};
constexpr Way kAround[] = {{0, -1}, {-1, 0}, {1, 0}, {0, 1}, {-1, -1}, {1, -1}, {-1, 1}, {1, 1}, {0, -2}, {-2, 0}, {2, 0}, {0, 2},
                           {-1, -2}, {1, -2}, {-2, -1}, {2, -1}, {-2, 1}, {2, 1}, {-1, 2}, {1, 2}, {-2, -2}, {2, -2}, {-2, 2}, {2, 2}};
constexpr int kRings[] = {4, 8, 12, 20, 24};

int bright_of(uint32_t colour) {
    const int red = static_cast<int>(colour & 255), green = static_cast<int>(colour >> 8 & 255), blue = static_cast<int>(colour >> 16 & 255);
    // A red stone or blue glass is no line, although the eye sees little light in them.
    constexpr int kFull = 141;
    const int most = std::max(red, std::max(green, blue)), bright = std::max(red * 77 + green * 151 + blue * 28, most * kFull) >> 8;
    // Nor is blood. It is darker still, but nothing else than red, and lines have hardly any colour.
    const int least = red > kRed && red > 2 * (green + blue) ? kDark : 0, there = std::min(std::max(bright, least), kMost);
    // What is not there counts as bright, so a line along the end of a thing is one, too.
    return colour >> 24 == 0 ? kNothing : there;
}

constexpr auto more_of = [](uint8_t a, uint8_t b) { return a > b ? a : b; };
constexpr auto less_of = [](uint8_t a, uint8_t b) { return a < b ? a : b; };

// The most or the least of three pixels beside each other and below each other. All loops over whole pictures here go through plain pointers:
// a compiler only works on many pixels at once if it knows that the vectors themselves stay as they are.
template <typename Choose>
void spread(const std::vector<uint8_t>& from, std::vector<uint8_t>& rows, std::vector<uint8_t>& to, size_t width, Choose&& choose) {
    const size_t all = from.size();
    const uint8_t* const before = from.data();
    uint8_t *const across = rows.data(), *const after = to.data();
    across[0] = before[0];
    across[all - 1] = before[all - 1];
    for (size_t i = 1, end = all - 1; i < end; i++) across[i] = choose(before[i], choose(before[i - 1], before[i + 1]));
    std::copy(across, across + width, after);
    std::copy(across + all - width, across + all, after + all - width);
    for (size_t i = width, end = all - width; i < end; i++) after[i] = choose(across[i], choose(across[i - width], across[i + width]));
}

}  // namespace

// How bright it is, and how bright it would be without anything dark that has no room for three times three pixels
void Outlines::look_at(const std::vector<uint32_t>& picture, int width) {
    const size_t all = picture.size();
    for (std::vector<uint8_t>* const list : {&bright_, &closed_, &wide_, &rows_}) list->resize(all);
    if (all == 0) return;
    const uint32_t* const from = picture.data();
    uint8_t* const bright = bright_.data();
    for (size_t i = 0; i < all; i++) bright[i] = static_cast<uint8_t>(bright_of(from[i]));
    spread(bright_, rows_, wide_, static_cast<size_t>(width), more_of);
    spread(wide_, rows_, closed_, static_cast<size_t>(width), less_of);
}

// A line is what goes away with that.
void Outlines::find(const std::vector<uint8_t>& hands, int width) {
    // The same for what has no room for five times five
    spread(wide_, rows_, wide_, static_cast<size_t>(width), more_of);
    for (int i = 0; i < 2; i++) spread(wide_, rows_, wide_, static_cast<size_t>(width), less_of);
    // Along its edges nobody looks for lines. So all that is asked for around one is there.
    const size_t row = static_cast<size_t>(width), all = bright_.size();
    for (size_t i = 0; i < all; i++) {
        const size_t column = i % row;
        if (column == kFar && i >= kFar * row && i + kFar * row < all) i += row - 2 * kFar;
        bright_[i] = kNothing;
    }
    // Within bone the dark is an eye or a gap between teeth. Only the line around it is one.
    const auto is_eye = [&](size_t i) {
        if (hands[i] != Matter::kBone) return false;
        uint8_t most = 0;
        for (const size_t line : {i - row, i, i + row}) most = std::max({most, bright_[line - 1], bright_[line], bright_[line + 1]});
        return most != kNothing;
    };
    found_.clear();
    for (size_t i = 0; i < all; i++) {
        if (bright_[i] < kDark && bright_[i] * 256 < closed_[i] * kLess && hands[i] < Hand::kClear && !is_eye(i)) found_.push_back(static_cast<uint32_t>(i));
    }
}

void Outlines::find_seams(int width, std::vector<uint8_t>& seams) {
    const size_t row = static_cast<size_t>(width), all = bright_.size();
    seams.resize(all);
    if (all == 0) return;
    spread(bright_, rows_, seams, row, less_of);
    spread(seams, rows_, seams, row, more_of);
    const uint8_t *const bright = bright_.data(), *const closed = closed_.data();
    uint8_t* const seam = seams.data();
    for (size_t i = 0; i < all; i++) {
        const int here = bright[i] * 256;
        const uint8_t light = here > seam[i] * kRidge + 2048 ? kLightSeam : kNoSeam;
        seam[i] = here < closed[i] * kSeam ? uint8_t{kDarkSeam} : light;
    }
    // A dot is none: in the ring around those that are next to it there is no other one.
    rows_.assign(all, 0);
    wide_.assign(all, 0);
    uint8_t *const close = rows_.data(), *const more = wide_.data();
    for (size_t i = 0; i < all; i++) close[i] = seam[i] != kNoSeam;
    for (size_t i = kFar, end = all - kFar; i < end; i++) more[i] = static_cast<uint8_t>(close[i - 2] + close[i - 1] + close[i] + close[i + 1] + close[i + 2]);
    for (size_t i = kFar * row, end = all - std::min(all, kFar * row); i < end; i++) {
        const auto beside = [&](size_t place) { return close[place - 1] + close[place] + close[place + 1]; };
        const uint8_t inner = static_cast<uint8_t>(beside(i - row) + beside(i) + beside(i + row));
        const uint8_t outer = static_cast<uint8_t>(more[i - 2 * row] + more[i - row] + more[i] + more[i + row] + more[i + 2 * row]);
        seam[i] = inner == outer ? uint8_t{kNoSeam} : seam[i];
    }
}

// Where the lines of several things meet they leave a small dark spot, which has room enough, but is not dark by itself either.
void Outlines::find_knots(const std::vector<uint8_t>& hands, int width, std::vector<uint8_t>& lines) {
    enum : uint8_t { kLine = 1, kSeen = 2, kLarge = 4 };
    const size_t known = found_.size();
    const int ways[] = {1, width, -1, -width, 1 + width, 1 - width, width - 1, -1 - width};
    const auto is_dark = [&](size_t place) { return bright_[place] < kDark && !(lines[place] & kLine) && hands[place] < Hand::kClear; };
    for (size_t at = 0; at < known; at++) {
        for (const int begin : ways) {
            const size_t first = static_cast<size_t>(static_cast<int>(found_[at]) + begin);
            if (!is_dark(first) || lines[first] & (kSeen | kLarge) || bright_[first] * 256 >= wide_[first] * kLess) continue;
            knot_.assign(1, static_cast<uint32_t>(first));
            lines[first] |= kSeen;
            int ends = 0;
            bool is_large = false;
            for (size_t next = 0; next < knot_.size() && !is_large; next++) {
                for (const int way : ways) {
                    const size_t other = static_cast<size_t>(static_cast<int>(knot_[next]) + way);
                    ends += lines[other] & kLine;
                    // It must be as dark as where it began, or else the ground around it would count, too.
                    if (!is_dark(other) || lines[other] & kSeen || bright_[other] > bright_[first] + kKnotShades) continue;
                    is_large = is_large || lines[other] & kLarge || knot_.size() == kKnot;
                    lines[other] |= kSeen;
                    knot_.push_back(static_cast<uint32_t>(other));
                }
            }
            for (const uint32_t place : knot_) {
                lines[place] = is_large || ends < kEnds ? uint8_t{kLarge} : uint8_t{kSeen};
                if (lines[place] == kSeen) found_.push_back(place);
            }
        }
    }
    for (uint8_t& line : lines) line &= kLine;
    for (size_t at = known; at < found_.size(); at++) lines[found_[at]] = kLine;
}

void Outlines::take_found(std::vector<uint32_t>& picture, const std::vector<uint8_t>& hands, int width, std::vector<uint8_t>& lines) {
    lines.assign(picture.size(), 0);
    for (const uint32_t place : found_) lines[place] = 1;
    find_knots(hands, width, lines);
    before_ = picture;
    owners_ = found_;
    int around[std::size(kAround)];
    for (size_t way = 0; way < std::size(kAround); way++) around[way] = kAround[way].down * width + kAround[way].across;
    for (size_t i = 0; i < found_.size(); i++) {
        const int place = static_cast<int>(found_[i]), dark = bright_[found_[i]] * 4;
        // It belongs to what is closest, and of two things to the brighter one, or else that would lose a part of itself.
        int best = place, most = 0, way = 0;
        for (const int end : kRings) {
            for (; way < end; way++) {
                const size_t other = static_cast<size_t>(place + around[way]);
                const int bright = bright_[other];
                if (bright <= most || bright * 3 < dark || lines[other] || before_[other] >> 24 == 0) continue;
                best = static_cast<int>(other);
                most = bright;
            }
            if (most > 0) break;
        }
        owners_[i] = static_cast<uint32_t>(best);
        picture[found_[i]] = before_[owners_[i]];
    }
    for (const uint32_t place : found_) {
        const float now = static_cast<float>(bright_of(picture[place])), before = bright_[place];
        lines[place] = picture[place] == before_[place] ? uint8_t{0} : static_cast<uint8_t>(std::lround(255 * (1 - std::min(kDarkest + kLighter * before / now, 1.0f))));
    }
    std::vector<uint32_t>().swap(before_);
}

void Outlines::clear() {
    std::vector<uint8_t>().swap(bright_);
    std::vector<uint8_t>().swap(closed_);
    std::vector<uint8_t>().swap(wide_);
    std::vector<uint8_t>().swap(rows_);
    std::vector<uint32_t>().swap(before_);
    std::vector<uint32_t>().swap(found_);
    std::vector<uint32_t>().swap(owners_);
    std::vector<uint32_t>().swap(knot_);
}

}  // namespace beyond
