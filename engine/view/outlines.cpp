#include "view/outlines.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#if defined(__3DS__)
#include <type_traits>
#endif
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

#if defined(__3DS__)
// Streaming 3x3 morphological pass on ByteBands using a 3-row ring buffer (~1.5 KiB instead of a full plane).
// Works identically in-place (&from == &to) and out-of-place, matching desktop spread() bit-for-bit.
template <typename Choose>
void spread_banded(const ByteBands& from, ByteBands& to, Choose&& choose) {
    const size_t w = from.stride, h = from.rows;
    if (w == 0 || h == 0) return;
    to.resize_rows(w, h);
    std::vector<uint8_t> ring(3 * w);
    for (size_t y = 0; y < h; ++y) {
        uint8_t* const dst = ring.data() + (y % 3) * w;
        const uint8_t* const cur = from.row(y);
        if (w == 1) {
            dst[0] = (y == 0 || y + 1 == h) ? cur[0] : choose(cur[0], choose(from.row(y - 1)[0], from.row(y + 1)[0]));
        } else {
            dst[0] = y == 0 ? cur[0] : choose(cur[0], choose(from.row(y - 1)[w - 1], cur[1]));
            for (size_t x = 1; x + 1 < w; ++x) dst[x] = choose(cur[x], choose(cur[x - 1], cur[x + 1]));
            dst[w - 1] = y + 1 == h ? cur[w - 1] : choose(cur[w - 1], choose(cur[w - 2], from.row(y + 1)[0]));
        }
        if (y == 1) {
            std::copy_n(ring.data(), w, to.row(0));
        } else if (y >= 2) {
            const uint8_t* const r0 = ring.data() + ((y - 2) % 3) * w;
            const uint8_t* const r1 = ring.data() + ((y - 1) % 3) * w;
            uint8_t* const out = to.row(y - 1);
            for (size_t x = 0; x < w; ++x) out[x] = choose(r1[x], choose(r0[x], dst[x]));
        }
    }
    std::copy_n(ring.data() + ((h - 1) % 3) * w, w, to.row(h - 1));
}

template <typename Hands>
void find_impl(ByteBands& bright_, const ByteBands& closed_, ByteBands& wide_, std::vector<uint32_t>& found_,
               const Hands& hands, int width) {
    spread_banded(wide_, wide_, more_of);
    for (int i = 0; i < 2; i++) spread_banded(wide_, wide_, less_of);
    const size_t row = static_cast<size_t>(width), h = bright_.rows, all = bright_.size();
    for (size_t y = 0; y < h; ++y) {
        uint8_t* const br = bright_.row(y);
        if (y < kFar || y + kFar >= h) {
            std::fill_n(br, row, kNothing);
        } else {
            for (size_t x = 0; x < std::min(kFar, row); ++x) br[x] = kNothing;
            for (size_t x = row > kFar ? row - kFar : 0; x < row; ++x) br[x] = kNothing;
        }
    }
    const auto is_eye = [&](size_t y, size_t x, size_t i) {
        if (hands[i] != Matter::kBone) return false;
        uint8_t most = 0;
        for (const size_t ry : {y - 1, y, y + 1}) {
            const uint8_t* const r = bright_.row(ry);
            most = std::max({most, r[x - 1], r[x], r[x + 1]});
        }
        return most != kNothing;
    };
    found_.clear();
    for (size_t y = kFar; y + kFar < h; ++y) {
        const uint8_t* const br = bright_.row(y);
        const uint8_t* const cl = closed_.row(y);
        for (size_t x = kFar; x + kFar < row; ++x) {
            const size_t i = y * row + x;
            if (br[x] < kDark && br[x] * 256 < cl[x] * kLess && hands[i] < Hand::kClear && !is_eye(y, x, i)) {
                found_.push_back(static_cast<uint32_t>(i));
            }
        }
    }
    (void)all;
}

template <typename Hands, typename Lines>
void find_knots_impl(const ByteBands& bright_, const ByteBands& wide_, std::vector<uint32_t>& found_,
                     std::vector<uint32_t>& knot_, const Hands& hands, int width, Lines& lines) {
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
    if constexpr (std::is_same_v<Lines, ByteBands>) {
        for (size_t y = 0; y < lines.rows; ++y) {
            uint8_t* const r = lines.row(y);
            for (size_t x = 0; x < lines.stride; ++x) r[x] &= kLine;
        }
    } else {
        for (uint8_t& line : lines) line &= kLine;
    }
    for (size_t at = known; at < found_.size(); at++) lines[found_[at]] = kLine;
}

template <typename Picture, typename Lines>
void take_found_pixels(Picture& picture, const ByteBands& bright_, const std::vector<uint32_t>& found_,
                       std::vector<uint32_t>& owners_, int width, Lines& lines) {
    owners_ = found_;
    int around[std::size(kAround)];
    for (size_t way = 0; way < std::size(kAround); way++) around[way] = kAround[way].down * width + kAround[way].across;
    for (size_t i = 0; i < found_.size(); i++) {
        const int place = static_cast<int>(found_[i]), dark = bright_[found_[i]] * 4;
        int best = place, most = 0, way = 0;
        for (const int end : kRings) {
            for (; way < end; way++) {
                const size_t other = static_cast<size_t>(place + around[way]);
                const int bright = bright_[other];
                if (bright <= most || bright * 3 < dark || lines[other] || picture[other] >> 24 == 0) continue;
                best = static_cast<int>(other);
                most = bright;
            }
            if (most > 0) break;
        }
        const uint32_t before = picture[found_[i]];
        const uint32_t after = picture[static_cast<size_t>(best)];
        owners_[i] = static_cast<uint32_t>(best);
        picture[found_[i]] = after;
        if (after != before) lines[found_[i]] = 2;
    }
    for (const uint32_t place : found_) {
        const float now = static_cast<float>(bright_of(picture[place])), before = bright_[place];
        lines[place] = lines[place] < 2 ? uint8_t{0} : static_cast<uint8_t>(std::lround(255 * (1 - std::min(kDarkest + kLighter * before / now, 1.0f))));
    }
}

void find_seams_banded(const ByteBands& bright_, const ByteBands& closed_, int width, ByteBands& seams) {
    const size_t w = static_cast<size_t>(width), h = bright_.rows, all = bright_.size();
    seams.resize_rows(w, h);
    if (all == 0) return;
    spread_banded(bright_, seams, less_of);
    spread_banded(seams, seams, more_of);
    for (size_t y = 0; y < h; ++y) {
        const uint8_t* const br = bright_.row(y);
        const uint8_t* const cl = closed_.row(y);
        uint8_t* const sm = seams.row(y);
        for (size_t x = 0; x < w; ++x) {
            const int here = br[x] * 256;
            const uint8_t light = here > sm[x] * kRidge + 2048 ? Outlines::kLightSeam : Outlines::kNoSeam;
            sm[x] = here < cl[x] * kSeam ? uint8_t{Outlines::kDarkSeam} : light;
        }
    }
    if (h <= 2 * kFar) return;
    // Streaming dot filter: 6-row close ring + 5-row horizontal-5-sum ring (~5.7 KiB vs 557 KiB).
    std::vector<uint8_t> close_ring(6 * w, 0);
    std::vector<uint8_t> more_ring(5 * w, 0);
    const auto close_1d = [&](size_t idx) -> uint8_t { return close_ring[(idx / w % 6) * w + idx % w]; };
    for (size_t load_r = 0; load_r <= h; ++load_r) {
        if (load_r < h) {
            const uint8_t* const sm = seams.row(load_r);
            uint8_t* const cr = close_ring.data() + (load_r % 6) * w;
            for (size_t x = 0; x < w; ++x) cr[x] = sm[x] != Outlines::kNoSeam;
        }
        if (load_r >= 1) {
            const size_t mr = load_r - 1;
            const uint8_t* const c_cur = close_ring.data() + (mr % 6) * w;
            uint8_t* const m_row = more_ring.data() + (mr % 5) * w;
            for (size_t x = 0; x < w; ++x) {
                const size_t g = mr * w + x;
                if (g < kFar || g + kFar >= all) {
                    m_row[x] = 0;
                } else if (x >= kFar && x + kFar < w) {
                    m_row[x] = static_cast<uint8_t>(c_cur[x - 2] + c_cur[x - 1] + c_cur[x] + c_cur[x + 1] + c_cur[x + 2]);
                } else {
                    m_row[x] = static_cast<uint8_t>(close_1d(g - 2) + close_1d(g - 1) + close_1d(g) + close_1d(g + 1) + close_1d(g + 2));
                }
            }
            if (mr >= 4) {
                const size_t cy = mr - 2;
                const uint8_t* const c0 = close_ring.data() + ((cy - 1) % 6) * w;
                const uint8_t* const c1 = close_ring.data() + (cy % 6) * w;
                const uint8_t* const c2 = close_ring.data() + ((cy + 1) % 6) * w;
                const uint8_t* const m0 = more_ring.data() + ((cy - 2) % 5) * w;
                const uint8_t* const m1 = more_ring.data() + ((cy - 1) % 5) * w;
                const uint8_t* const m2 = more_ring.data() + (cy % 5) * w;
                const uint8_t* const m3 = more_ring.data() + ((cy + 1) % 5) * w;
                const uint8_t* const m4 = more_ring.data() + ((cy + 2) % 5) * w;
                uint8_t* const sm = seams.row(cy);
                for (size_t x = 0; x < w; ++x) {
                    uint8_t inner = 0;
                    if (x >= 1 && x + 1 < w) {
                        inner = static_cast<uint8_t>((c0[x - 1] + c0[x] + c0[x + 1]) + (c1[x - 1] + c1[x] + c1[x + 1]) + (c2[x - 1] + c2[x] + c2[x + 1]));
                    } else {
                        const size_t g = cy * w + x;
                        const auto beside = [&](size_t place) { return close_1d(place - 1) + close_1d(place) + close_1d(place + 1); };
                        inner = static_cast<uint8_t>(beside(g - w) + beside(g) + beside(g + w));
                    }
                    const uint8_t outer = static_cast<uint8_t>(m0[x] + m1[x] + m2[x] + m3[x] + m4[x]);
                    if (inner == outer) sm[x] = Outlines::kNoSeam;
                }
            }
        }
    }
}
#else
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
#endif

}  // namespace

#if defined(__3DS__)
void Outlines::look_at(const std::vector<uint32_t>& picture, int width) {
    const size_t w = static_cast<size_t>(width), h = w ? picture.size() / w : 0;
    bright_.resize_rows(w, h);
    closed_.resize_rows(w, h);
    wide_.resize_rows(w, h);
    if (picture.empty()) return;
    for (size_t y = 0; y < h; ++y) {
        const uint32_t* const from = picture.data() + y * w;
        uint8_t* const dst = bright_.row(y);
        for (size_t x = 0; x < w; ++x) dst[x] = static_cast<uint8_t>(bright_of(from[x]));
    }
    spread_banded(bright_, wide_, more_of);
    spread_banded(wide_, closed_, less_of);
}

void Outlines::look_at(const ColourBands& picture, int width) {
    const size_t w = static_cast<size_t>(width), h = picture.rows;
    bright_.resize_rows(w, h);
    closed_.resize_rows(w, h);
    wide_.resize_rows(w, h);
    if (picture.empty()) return;
    for (size_t y = 0; y < h; ++y) {
        const uint32_t* const from = picture.row(y);
        uint8_t* const dst = bright_.row(y);
        for (size_t x = 0; x < w; ++x) dst[x] = static_cast<uint8_t>(bright_of(from[x]));
    }
    spread_banded(bright_, wide_, more_of);
    spread_banded(wide_, closed_, less_of);
}

void Outlines::find(const std::vector<uint8_t>& hands, int width) {
    find_impl(bright_, closed_, wide_, found_, hands, width);
}

void Outlines::find(const ByteBands& hands, int width) {
    find_impl(bright_, closed_, wide_, found_, hands, width);
}

void Outlines::find_knots(const std::vector<uint8_t>& hands, int width, std::vector<uint8_t>& lines) {
    find_knots_impl(bright_, wide_, found_, knot_, hands, width, lines);
}

void Outlines::find_knots(const ByteBands& hands, int width, ByteBands& lines) {
    find_knots_impl(bright_, wide_, found_, knot_, hands, width, lines);
}

void Outlines::take_found(std::vector<uint32_t>& picture, const std::vector<uint8_t>& hands, int width, std::vector<uint8_t>& lines) {
    lines.assign(picture.size(), 0);
    for (const uint32_t place : found_) lines[place] = 1;
    find_knots(hands, width, lines);
    wide_.clear();
    take_found_pixels(picture, bright_, found_, owners_, width, lines);
}

void Outlines::take_found(ColourBands& picture, const ByteBands& hands, int width, ByteBands& lines) {
    lines.assign_rows(picture.stride, picture.rows, 0);
    for (const uint32_t place : found_) lines[place] = 1;
    find_knots(hands, width, lines);
    wide_.clear();
    take_found_pixels(picture, bright_, found_, owners_, width, lines);
}

void Outlines::find_seams(int width, ByteBands& seams) {
    find_seams_banded(bright_, closed_, width, seams);
}

void Outlines::find_seams(int width, std::vector<uint8_t>& seams) {
    ByteBands banded;
    find_seams_banded(bright_, closed_, width, banded);
    seams.resize(banded.size());
    for (size_t y = 0; y < banded.rows; ++y) std::copy_n(banded.row(y), banded.stride, seams.data() + y * banded.stride);
}

void Outlines::clear() {
    bright_.clear();
    closed_.clear();
    wide_.clear();
    std::vector<uint32_t>().swap(found_);
    std::vector<uint32_t>().swap(owners_);
    std::vector<uint32_t>().swap(knot_);
}
#else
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
    owners_ = found_;
    int around[std::size(kAround)];
    for (size_t way = 0; way < std::size(kAround); way++) around[way] = kAround[way].down * width + kAround[way].across;
    // Every pixel in `found_` is unique and carries lines[p] != 0; candidates require lines[other] == 0,
    // so picture[other] is never overwritten before being sampled. Mark replaced pixels with 2 so lines[p]
    // stays non-zero during neighbor search while preserving whether picture[p] changed.
    for (size_t i = 0; i < found_.size(); i++) {
        const int place = static_cast<int>(found_[i]), dark = bright_[found_[i]] * 4;
        // It belongs to what is closest, and of two things to the brighter one, or else that would lose a part of itself.
        int best = place, most = 0, way = 0;
        for (const int end : kRings) {
            for (; way < end; way++) {
                const size_t other = static_cast<size_t>(place + around[way]);
                const int bright = bright_[other];
                if (bright <= most || bright * 3 < dark || lines[other] || picture[other] >> 24 == 0) continue;
                best = static_cast<int>(other);
                most = bright;
            }
            if (most > 0) break;
        }
        const uint32_t before = picture[found_[i]];
        const uint32_t after = picture[static_cast<size_t>(best)];
        owners_[i] = static_cast<uint32_t>(best);
        picture[found_[i]] = after;
        if (after != before) lines[found_[i]] = 2;
    }
    for (const uint32_t place : found_) {
        const float now = static_cast<float>(bright_of(picture[place])), before = bright_[place];
        lines[place] = lines[place] < 2 ? uint8_t{0} : static_cast<uint8_t>(std::lround(255 * (1 - std::min(kDarkest + kLighter * before / now, 1.0f))));
    }
}

void Outlines::clear() {
    std::vector<uint8_t>().swap(bright_);
    std::vector<uint8_t>().swap(closed_);
    std::vector<uint8_t>().swap(wide_);
    std::vector<uint8_t>().swap(rows_);
    std::vector<uint32_t>().swap(found_);
    std::vector<uint32_t>().swap(owners_);
    std::vector<uint32_t>().swap(knot_);
}
#endif

}  // namespace beyond
