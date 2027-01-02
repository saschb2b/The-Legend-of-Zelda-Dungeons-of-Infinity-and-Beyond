#include "view/own_tones.h"

#include <algorithm>
#include <cmath>

#include "view/cells.h"
#include "view/chance.h"
#include "view/outlines.h"
#include "view/skin_hands.h"
#include "view/soft_noise.h"

namespace beyond {

namespace {

constexpr int kLeast = 5, kWhole = 20, kMost = 1000;  // pixels of a part: with less it has no tone, from here on all of it, and with more it is no part
constexpr double kStained = 0.55;                      // of the same for stains
constexpr double kLean = 0.40;                         // how much of its own tone it has more on one side than in the middle
constexpr double kOfThings = 0.5;                      // the tones of the parts of a thing are closer to each other

// How much brighter or darker one is than another one
double much_of(uint8_t hand) {
    switch (hand) {
        case Matter::kStone: case Matter::kRoof: return 0.30;
        case Matter::kRough: case Hand::kRocks: case Matter::kWet: case Matter::kWood: case Hand::kStaves: return 0.26;
        case Matter::kMarble: case Matter::kVarnish: case Matter::kClay: return 0.17;
        case Matter::kGlaze: return 0.15;
        case Matter::kPlaster: case Matter::kIron: return 0.12;
        default: return 0;
    }
}

}  // namespace

OwnTones::OwnTones() : stains_(static_cast<size_t>(kStains * kStains)) {
    const NoiseField wide(5, 5, 411), narrow(13, 13, 412);
    for (int i = 0; i < kStains * kStains; i++) {
        const double x = i % kStains + 0.5, y = i / kStains + 0.5;
        const double there = 0.62 * wide.at(x * 5 / kStains, y * 5 / kStains) + 0.38 * narrow.at(x * 13 / kStains, y * 13 / kStains) - 0.5;
        stains_[static_cast<size_t>(i)] = static_cast<int8_t>(std::lround(std::clamp(there * 200, -100.0, 100.0)));
    }
}

int OwnTones::first_of(int run) {
    while (runs_[static_cast<size_t>(run)].first != run) {
        int& first = runs_[static_cast<size_t>(run)].first;
        first = runs_[static_cast<size_t>(first)].first;
        run = first;
    }
    return run;
}

#if defined(__3DS__)
void OwnTones::find(const std::vector<uint8_t>& seams, const std::vector<uint8_t>& hands, int width, const Origin& origin, std::vector<uint8_t>& tones) {
    const size_t w = static_cast<size_t>(width), h = w ? seams.size() / w : 0;
    ByteBands s, ha, t;
    s.assign_rows(w, h, 0);
    ha.assign_rows(w, h, 0);
    for (size_t y = 0; y < h; ++y) {
        std::copy_n(seams.data() + y * w, w, s.row(y));
        std::copy_n(hands.data() + y * w, w, ha.row(y));
    }
    find(s, ha, width, origin, t);
    tones.resize(t.size());
    for (size_t y = 0; y < h; ++y) std::copy_n(t.row(y), w, tones.data() + y * w);
}

void OwnTones::find(const ByteBands& seams, const ByteBands& hands, int width, const Origin& origin, ByteBands& tones) {
    const ThingTiles* const things = origin.things;
    const int left = origin.left, top = origin.top;
    constexpr int kFree = -1;
    const size_t all = seams.size(), row = static_cast<size_t>(width);
    const int height = static_cast<int>(seams.rows);
    tones.assign_rows(row, static_cast<size_t>(height), kSame);
    constexpr uint16_t kFree16 = 0xffffu;
    constexpr size_t kMaxShortRuns = 65534;
    bool wide = false;
    std::vector<int>().swap(owners_);
    owners16_.assign(row, static_cast<size_t>(height), 0);
    const auto widen = [&]() {
        owners_.resize(all);
        for (size_t y = 0; y < static_cast<size_t>(height); ++y) {
            const uint16_t* const src = owners16_.row(y);
            int* const dst = &owners_[y * row];
            for (size_t x = 0; x < row; ++x) dst[x] = src[x] == kFree16 ? kFree : static_cast<int>(src[x]);
        }
        owners16_.clear();
        wide = true;
    };
    runs_.clear();
    left_.clear();
    size_t above = 0;
    for (int line = 1; line + 1 < height; line++) {
        const size_t begin = static_cast<size_t>(line) * row, first_run = runs_.size();
        const uint8_t *const here = seams.row(static_cast<size_t>(line)), *const below = seams.row(static_cast<size_t>(line + 1));
        const uint8_t *const hand = hands.row(static_cast<size_t>(line));
        for (int x = 1; x + 1 < width; x++) {
            if (here[x] == Outlines::kDarkSeam) continue;
            const auto is_room = [&](int at) { return (here[at] | here[at + 1] | below[at] | below[at + 1]) == Outlines::kNoSeam; };
            if (!is_room(x)) {
                if (wide) owners_[begin + static_cast<size_t>(x)] = kFree;
                else owners16_.row(static_cast<size_t>(line))[x] = kFree16;
                left_.push_back(static_cast<uint32_t>(begin) + static_cast<uint32_t>(x));
                continue;
            }
            const int run = static_cast<int>(runs_.size()), from = x;
            while (x + 1 < width - 1 && hand[x + 1] == hand[from] && is_room(x + 1)) x++;
            runs_.push_back({line, from, x + 1, run});
            if (!wide && runs_.size() > kMaxShortRuns) widen();
            if (wide) std::fill(&owners_[begin] + from, &owners_[begin] + x + 1, run + 1);
            else {
                uint16_t* const owner_row = owners16_.row(static_cast<size_t>(line));
                std::fill(owner_row + from, owner_row + x + 1, static_cast<uint16_t>(run + 1));
            }
            while (above < first_run && runs_[above].to <= from) above++;
            for (size_t other = above; other < first_run && runs_[other].from <= x; other++) {
                if (hands.row(static_cast<size_t>(runs_[other].line))[runs_[other].from] != hand[from]) continue;
                const int a = first_of(static_cast<int>(other)), b = first_of(run);
                runs_[static_cast<size_t>(std::max(a, b))].first = std::min(a, b);
            }
        }
        above = first_run;
    }
    struct Part {
        int count = 0, left = 0, top = 0, right = 0, bottom = 0;
        float middle = 0, across = 0, down = 0, stained = 0;
    };
    std::vector<Part> parts(runs_.size());
    for (size_t i = 0; i < runs_.size(); i++) {
        Run& run = runs_[i];
        run.first = first_of(static_cast<int>(i));
        Part& part = parts[static_cast<size_t>(run.first)];
        if (part.count == 0) part = {0, run.from, run.line, 0, 0};
        part.count += run.to - run.from;
        part.left = std::min(part.left, run.from);
        part.right = std::max(part.right, run.to);
        part.bottom = run.line + 1;
    }
    for (size_t i = 0; i < parts.size(); i++) {
        Part& part = parts[i];
        if (part.count < kLeast) continue;
        const Run& run = runs_[i];
        const double much = much_of(hands.row(static_cast<size_t>(run.line))[run.from]) * (things ? kOfThings : 1);
        if (much == 0) continue;
        part.middle = 1;
        part.stained = things ? 0 : static_cast<float>(much * kStained / 100);
        if (part.count > kMost) continue;
        int x = left + part.left + origin.number * 977, y = top + part.top;
        if (things) {
            const int first = things->first(run.from / kTile, run.line / kTile);
            if (first == ThingTiles::kNone) continue;
            x = run.from - first % things->columns() * kTile + static_cast<int>(things->tile(first) % 9973) * 977;
            y = run.line - first / things->columns() * kTile;
        }
        const auto roll = [&](int which) { return chance(x, y, 400 + which); };
        const double share = std::min(static_cast<double>(part.count - kLeast + 1) / (kWhole - kLeast), 1.0), tone = std::clamp((roll(1) + roll(2) - 1) * 1.1, -0.7, 0.7) * much * share;
        const double turn = roll(3) * 6.2832, lean = much * kLean * share / (std::max({part.right - part.left, part.bottom - part.top, 4}) * 0.5);
        part.across = static_cast<float>(std::cos(turn) * lean);
        part.down = static_cast<float>(std::sin(turn) * lean);
        part.middle += static_cast<float>(tone) - static_cast<float>(part.left + part.right) * 0.5f * part.across - static_cast<float>(part.top + part.bottom) * 0.5f * part.down;
    }
    const auto lay = [&](const Part& part, int line, int from, int to) {
        if (part.middle == 0) return;
        const float begin = part.middle + part.down * static_cast<float>(line);
        while (from < to) {
            const int column = (left + from) % kStains, count = std::min(to - from, kStains - column);
            const int8_t* const stains = &stains_[static_cast<size_t>((top + line) % kStains * kStains + column)];
            uint8_t* const tone = tones.row(static_cast<size_t>(line)) + from;
            for (int i = 0; i < count; i++) {
                const float there = (begin + part.across * static_cast<float>(from + i) + part.stained * static_cast<float>(stains[i])) * kSame + 0.5f;
                tone[i] = static_cast<uint8_t>(static_cast<int>(std::min(std::max(there, 0.0f), 255.0f)));
            }
            from += count;
        }
    };
    for (const Run& run : runs_) lay(parts[static_cast<size_t>(run.first)], run.line, run.from, run.to);
    constexpr int kClose = 3;
    for (int step = 0; step < kClose; step++) {
        late_.clear();
        size_t kept = 0;
        for (const uint32_t place : left_) {
            int owner = 0;
            const uint8_t my_hand = hands[place];
            for (const size_t other : {place - row, place - size_t{1}, place + size_t{1}, place + row}) {
                const int got = wide ? owners_[other] : (owners16_.at(other) == kFree16 ? kFree : static_cast<int>(owners16_.at(other)));
                if (owner <= 0 && got > 0 && hands[other] == my_hand) owner = got;
            }
            if (owner <= 0) {
                left_[kept++] = place;
                continue;
            }
            late_.push_back(place);
            late_.push_back(static_cast<uint32_t>(owner));
        }
        left_.resize(kept);
        for (size_t i = 0; i < late_.size(); i += 2) {
            const int place = static_cast<int>(late_[i]), owner = static_cast<int>(late_[i + 1]);
            if (wide) owners_[late_[i]] = owner;
            else owners16_.at(late_[i]) = static_cast<uint16_t>(owner);
            lay(parts[static_cast<size_t>(runs_[static_cast<size_t>(owner - 1)].first)], place / width, place % width, place % width + 1);
        }
    }
    std::vector<Run>().swap(runs_);
    std::vector<int>().swap(owners_);
    owners16_.clear();
    std::vector<uint32_t>().swap(left_);
    std::vector<uint32_t>().swap(late_);
}
#else
void OwnTones::find(const std::vector<uint8_t>& seams, const std::vector<uint8_t>& hands, int width, const Origin& origin, std::vector<uint8_t>& tones) {
    const ThingTiles* const things = origin.things;
    const int left = origin.left, top = origin.top;
    constexpr int kFree = -1;
    const size_t all = seams.size(), row = static_cast<size_t>(width);
    const int height = static_cast<int>(all / row);
    tones.assign(all, kSame);
    owners_.assign(all, 0);
    runs_.clear();
    left_.clear();
    // Seams have gaps. So a part is where there is room for two times two pixels, and only there it goes on from one pixel to the next.
    size_t above = 0;  // the first run in the line above that may touch the next one
    for (int line = 1; line + 1 < height; line++) {
        const size_t begin = static_cast<size_t>(line) * row, first_run = runs_.size();
        const uint8_t *const here = &seams[begin], *const below = here + row, *const hand = &hands[begin];
        int* const owner = &owners_[begin];
        for (int x = 1; x + 1 < width; x++) {
            if (here[x] == Outlines::kDarkSeam) continue;
            const auto is_room = [&](int at) { return (here[at] | here[at + 1] | below[at] | below[at + 1]) == Outlines::kNoSeam; };
            if (!is_room(x)) {
                owner[x] = kFree;
                left_.push_back(static_cast<uint32_t>(begin) + static_cast<uint32_t>(x));
                continue;
            }
            const int run = static_cast<int>(runs_.size()), from = x;
            while (x + 1 < width - 1 && hand[x + 1] == hand[from] && is_room(x + 1)) x++;
            runs_.push_back({line, from, x + 1, run});
            std::fill(owner + from, owner + x + 1, run + 1);
            while (above < first_run && runs_[above].to <= from) above++;
            for (size_t other = above; other < first_run && runs_[other].from <= x; other++) {
                if (hands[static_cast<size_t>(runs_[other].line) * row + static_cast<size_t>(runs_[other].from)] != hand[from]) continue;
                const int a = first_of(static_cast<int>(other)), b = first_of(run);
                runs_[static_cast<size_t>(std::max(a, b))].first = std::min(a, b);
            }
        }
        above = first_run;
    }
    struct Part {
        int count = 0, left = 0, top = 0, right = 0, bottom = 0;
        float middle = 0, across = 0, down = 0, stained = 0;
    };
    std::vector<Part> parts(runs_.size());
    for (size_t i = 0; i < runs_.size(); i++) {
        Run& run = runs_[i];
        run.first = first_of(static_cast<int>(i));
        Part& part = parts[static_cast<size_t>(run.first)];
        if (part.count == 0) part = {0, run.from, run.line, 0, 0};
        part.count += run.to - run.from;
        part.left = std::min(part.left, run.from);
        part.right = std::max(part.right, run.to);
        part.bottom = run.line + 1;
    }
    for (size_t i = 0; i < parts.size(); i++) {
        Part& part = parts[i];
        if (part.count < kLeast) continue;
        const Run& run = runs_[i];
        const double much = much_of(hands[static_cast<size_t>(run.line) * row + static_cast<size_t>(run.from)]) * (things ? kOfThings : 1);
        if (much == 0) continue;
        part.middle = 1;
        part.stained = things ? 0 : static_cast<float>(much * kStained / 100);
        if (part.count > kMost) continue;
        int x = left + part.left + origin.number * 977, y = top + part.top;
        if (things) {
            const int first = things->first(run.from / kTile, run.line / kTile);
            if (first == ThingTiles::kNone) continue;
            x = run.from - first % things->columns() * kTile + static_cast<int>(things->tile(first) % 9973) * 977;
            y = run.line - first / things->columns() * kTile;
        }
        const auto roll = [&](int which) { return chance(x, y, 400 + which); };
        const double share = std::min(static_cast<double>(part.count - kLeast + 1) / (kWhole - kLeast), 1.0), tone = std::clamp((roll(1) + roll(2) - 1) * 1.1, -0.7, 0.7) * much * share;
        const double turn = roll(3) * 6.2832, lean = much * kLean * share / (std::max({part.right - part.left, part.bottom - part.top, 4}) * 0.5);
        part.across = static_cast<float>(std::cos(turn) * lean);
        part.down = static_cast<float>(std::sin(turn) * lean);
        part.middle += static_cast<float>(tone) - static_cast<float>(part.left + part.right) * 0.5f * part.across - static_cast<float>(part.top + part.bottom) * 0.5f * part.down;
    }
    const auto lay = [&](const Part& part, int line, int from, int to) {
        if (part.middle == 0) return;
        const float begin = part.middle + part.down * static_cast<float>(line);
        while (from < to) {
            const int column = (left + from) % kStains, count = std::min(to - from, kStains - column);
            const int8_t* const stains = &stains_[static_cast<size_t>((top + line) % kStains * kStains + column)];
            uint8_t* const tone = &tones[static_cast<size_t>(line) * row + static_cast<size_t>(from)];
            for (int i = 0; i < count; i++) {
                const float there = (begin + part.across * static_cast<float>(from + i) + part.stained * static_cast<float>(stains[i])) * kSame + 0.5f;
                tone[i] = static_cast<uint8_t>(static_cast<int>(std::min(std::max(there, 0.0f), 255.0f)));
            }
            from += count;
        }
    };
    for (const Run& run : runs_) lay(parts[static_cast<size_t>(run.first)], run.line, run.from, run.to);
    // What is left lies along the edges and goes to a part that is close by.
    constexpr int kClose = 3;
    for (int step = 0; step < kClose; step++) {
        late_.clear();
        size_t kept = 0;
        for (const uint32_t place : left_) {
            int owner = 0;
            for (const size_t other : {place - row, place - size_t{1}, place + size_t{1}, place + row}) {
                if (owner <= 0 && owners_[other] > 0 && hands[other] == hands[place]) owner = owners_[other];
            }
            if (owner <= 0) {
                left_[kept++] = place;
                continue;
            }
            late_.push_back(place);
            late_.push_back(static_cast<uint32_t>(owner));
        }
        left_.resize(kept);
        for (size_t i = 0; i < late_.size(); i += 2) {
            const int place = static_cast<int>(late_[i]), owner = static_cast<int>(late_[i + 1]);
            owners_[late_[i]] = owner;
            lay(parts[static_cast<size_t>(runs_[static_cast<size_t>(owner - 1)].first)], place / width, place % width, place % width + 1);
        }
    }
}
#endif

}  // namespace beyond
