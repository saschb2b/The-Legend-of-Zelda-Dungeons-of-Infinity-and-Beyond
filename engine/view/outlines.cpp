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
constexpr uint32_t kRed = 80;        // and what has more red than this and hardly anything else is none either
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
    // What is not there counts as bright, so a line along the end of a thing is one, too.
    if (colour >> 24 == 0) return 255;
    const uint32_t red = colour & 255, green = colour >> 8 & 255, blue = colour >> 16 & 255;
    // A red stone or blue glass is no line, although the eye sees little light in them.
    constexpr uint32_t kFull = 141;
    const int bright = static_cast<int>(std::max(red * 77 + green * 151 + blue * 28, std::max({red, green, blue}) * kFull) >> 8);
    // Nor is blood. It is darker still, but nothing else than red, and lines have hardly any colour.
    return red > kRed && red > 2 * (green + blue) ? std::max(bright, kDark) : bright;
}

constexpr auto more_of = [](uint8_t a, uint8_t b) { return a > b ? a : b; };
constexpr auto less_of = [](uint8_t a, uint8_t b) { return a < b ? a : b; };

// The most or the least of three pixels beside each other and below each other
template <typename Choose>
void spread(const std::vector<uint8_t>& from, std::vector<uint8_t>& rows, std::vector<uint8_t>& to, size_t width, Choose&& choose) {
    const size_t all = from.size();
    for (size_t i = 0; i < all; i++) rows[i] = from[i];
    for (size_t i = 1; i + 1 < all; i++) rows[i] = choose(from[i], choose(from[i - 1], from[i + 1]));
    for (size_t i = 0; i < all; i++) to[i] = rows[i];
    for (size_t i = width; i + width < all; i++) to[i] = choose(rows[i], choose(rows[i - width], rows[i + width]));
}

}  // namespace

// How bright it is, and how bright it would be without anything dark that has no room for three times three pixels
void Outlines::look_at(const std::vector<uint32_t>& picture, int width) {
    const size_t all = picture.size();
    for (std::vector<uint8_t>* const list : {&bright_, &closed_, &wide_, &rows_}) list->resize(all);
    for (size_t i = 0; i < all; i++) bright_[i] = static_cast<uint8_t>(bright_of(picture[i]));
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
        bright_[i] = 255;
    }
    found_.clear();
    for (size_t i = 0; i < all; i++) {
        if (bright_[i] < kDark && bright_[i] * 256 < closed_[i] * kLess && hands[i] < Hand::kClear) found_.push_back(static_cast<uint32_t>(i));
    }
}

void Outlines::find_seams(int width, std::vector<uint8_t>& seams) {
    seams.resize(bright_.size());
    spread(bright_, rows_, seams, static_cast<size_t>(width), less_of);
    spread(seams, rows_, seams, static_cast<size_t>(width), more_of);
    for (size_t i = 0; i < seams.size(); i++) {
        const int bright = bright_[i] * 256;
        seams[i] = bright < closed_[i] * kSeam ? kDarkSeam : bright > seams[i] * kRidge + 2048 ? kLightSeam : kNoSeam;
    }
    // A dot is none: in the ring around those that are next to it there is no other one.
    const size_t row = static_cast<size_t>(width), all = seams.size();
    rows_.assign(all, 0);
    wide_.assign(all, 0);
    for (size_t i = kFar; i + kFar < all; i++) {
        const auto is_seam = [&](size_t place) { return static_cast<uint8_t>(seams[place] != kNoSeam); };
        const int close = is_seam(i - 1) + is_seam(i) + is_seam(i + 1), more = close + is_seam(i - 2) + is_seam(i + 2);
        rows_[i] = static_cast<uint8_t>(close);
        wide_[i] = static_cast<uint8_t>(more);
    }
    for (size_t i = kFar * row; i + kFar * row < all; i++) {
        const int close = rows_[i - row] + rows_[i] + rows_[i + row], more = wide_[i - 2 * row] + wide_[i - row] + wide_[i] + wide_[i + row] + wide_[i + 2 * row];
        if (close == more) seams[i] = kNoSeam;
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
}

}  // namespace beyond
