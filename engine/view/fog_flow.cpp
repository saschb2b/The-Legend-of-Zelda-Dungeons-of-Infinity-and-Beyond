#include "view/fog_flow.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <type_traits>
#include <utility>

#include "view/wind.h"

namespace beyond {

namespace {

constexpr float kRound = 6.2831853f / 100000;  // one turn while the time counts to where it begins anew
constexpr float kRemembers = 170;              // steps in which it forgets from where it has come, and in which it is there again
constexpr float kTakes = 0.030f;               // so much of the wind it takes on in a step
constexpr float kCalm = 0.07f, kBlown = 0.60f; // how far the wind drives it in a step, always and in the strongest gusts
constexpr float kFastest = 4;                  // pixels in a step
constexpr float kFarthest = 72;                // that its structure comes from
constexpr int kRounds = 10;                    // until the pressure is known well enough
constexpr float kCurls = 0.06f;                // how much of its curls it gets back
constexpr float kMixes = 0.06f;                // so much of its structure each cell takes over from those around it in a step, or that would be drawn out into stripes
constexpr float kDries = 62, kForgets = 25;    // steps in which most of it is gone between walls, and in which it forgets there from where it has come

float smooth(float from, float to, float x) {
    const float part = std::clamp((x - from) / (to - from), 0.0f, 1.0f);
    return part * part * (3 - 2 * part);
}

// Where nobody stirs it, it creeps along slow eddies that come and go: waves of a height whose lines it follows. So many radians to a pixel across
// and down, how high they are, how often one passes while the time counts to where it begins anew, and where it begins.
struct Eddy {
    float across, down, high, turns, begins;
};
constexpr Eddy kEddies[] = {{0.0203f, 0.0331f, 1.70f, 71, 0.4f}, {-0.0370f, 0.0242f, 1.50f, -63, 2.1f}, {0.0449f, 0.0483f, 0.95f, 97, 4.4f},
                            {-0.0661f, 0.0419f, 0.72f, -118, 1.2f}, {0.0740f, -0.0790f, 0.38f, 139, 5.3f}};

int cell_of(float at, int size) { return static_cast<int>(std::floor(at / static_cast<float>(size))); }

// What lay so many columns further right and rows further down lies here now. The rest stays as it is until somebody fills it.
template <class Thing>
void shift(std::vector<Thing>& all, int columns, int rows, int right, int down) {
    static_assert(std::is_trivially_copyable_v<Thing>);
    const int wide = columns - std::abs(right), from = std::max(right, 0), to = std::max(-right, 0);
    const auto move_row = [&](int row) {
        std::memmove(&all[static_cast<size_t>(row * columns + to)], &all[static_cast<size_t>((row + down) * columns + from)], static_cast<size_t>(wide) * sizeof(Thing));
    };
    if (down >= 0) {
        for (int row = 0; row < rows - down; row++) move_row(row);
    } else {
        for (int row = rows - 1; row >= -down; row--) move_row(row);
    }
}

}  // namespace

void FogFlow::open(int cell, int every, int rows_at_once) {
    cell_ = cell;
    every_ = every;
    at_once_ = rows_at_once;
    clear();
}

float FogFlow::thickest() const {
    float most = 0;
    for (const Air& air : now_) most = std::max(most, air.much);
    return most;
}

FogFlow::Air FogFlow::at(float x, float y) const {
    const int column = cell_of(x, cell_) - left_, row = cell_of(y, cell_) - top_;
    if (column < 0 || row < 0 || column >= columns_ || row >= rows_) return {};
    return now_[static_cast<size_t>(row * columns_ + column)];
}

FogFlow::Way FogFlow::wind_at(float x, float y, float time) {
    const float blows = kCalm + kBlown * Wind::gust(x, y, time);
    Way way{Wind::kAcross * blows, Wind::kDown * blows};
    for (const Eddy& eddy : kEddies) {
        const float slope = eddy.high * std::cos(x * eddy.across + y * eddy.down + time * eddy.turns * kRound + eddy.begins);
        way.across += slope * eddy.down;
        way.down -= slope * eddy.across;
    }
    return way;
}

float FogFlow::part_of(int64_t step, float early) const {
    const float since = static_cast<float>(step - time_ + every_) - early;
    return std::clamp(since / static_cast<float>(every_), 0.0f, 1.0f);
}

void FogFlow::go_on(int64_t step, const Rectangle& part, const void* self, Ask ask, const std::vector<Stir>& stirs, const std::vector<Source>& sources) {
    constexpr int64_t kLongest = 16;  // steps that it catches up with
    self_ = self;
    ask_ = ask;
    const int left = cell_of(part.left, cell_), top = cell_of(part.top, cell_);
    const int columns = cell_of(part.right - part.left, cell_) + 2, rows = cell_of(part.bottom - part.top, cell_) + 2;
    const bool is_other = columns != columns_ || rows != rows_;
    const bool stays = !is_empty() && left < left_ + columns_ && left_ < left + columns && top < top_ + rows_ && top_ < top + rows;
    if (!stays || step < time_ - every_ || step > time_ + kLongest) {
        left_ = left;
        top_ = top;
        columns_ = columns;
        rows_ = rows;
        begin(step);
    } else if (is_other) {
        resize(left, top, columns, rows);
    } else if (left != left_ || top != top_) {
        move_to(left, top);
    }
    if (settled_ < rows_) {
        const int next = std::min(settled_ + at_once_, rows_);
        settle(0, settled_, columns_, next);
        settled_ = next;
    }
    if (asked_ < rows_) {
        const int next = std::min(asked_ + at_once_, rows_);
        settle(0, asked_, columns_, next, false);
        asked_ = next;
    }
    stirs_.insert(stirs_.end(), stirs.begin(), stirs.end());
    while (time_ < step) advance(sources);
}

void FogFlow::begin(int64_t step) {
    const size_t count = static_cast<size_t>(columns_ * rows_);
    time_ = step;
    spreads_ = 0;
    stirs_.clear();
    now_.assign(count, {});
    last_.assign(count, {});
    next_.assign(count, {});
    Ground nowhere;
    nowhere.open = nowhere.seen = 0;
    ground_.assign(count, nowhere);
    for (std::vector<float>* const all : {&across_, &down_, &press_, &pressed_, &out_, &turn_, &turns_}) all->assign(count, 0.0f);
    look_for_wind(true);
    settled_ = 0;
    asked_ = rows_;
}

void FogFlow::move_to(int left, int top) {
    const int right = left - left_, down = top - top_;
    left_ = left;
    top_ = top;
    shift(now_, columns_, rows_, right, down);
    shift(last_, columns_, rows_, right, down);
    shift(ground_, columns_, rows_, right, down);
    shift(press_, columns_, rows_, right, down);
    if (settled_ < rows_) settled_ = std::clamp(settled_ - down, 0, rows_);
    if (asked_ < rows_) asked_ = std::clamp(asked_ - down, 0, rows_);
    if (first_column_ != cell_of(x(0), kApart) || first_row_ != cell_of(y(0), kApart)) look_for_wind(true);
    if (down > 0) settle(0, rows_ - down, columns_, rows_);
    if (down < 0) settle(0, 0, columns_, -down);
    if (right > 0) settle(columns_ - right, 0, columns_, rows_);
    if (right < 0) settle(0, 0, -right, rows_);
}

// The window has got another shape, or one edge of the picture stays at that of the land while the other one goes on. What was seen before stays as it is.
void FogFlow::resize(int left, int top, int columns, int rows) {
    const int west = std::max(left, left_), east = std::min(left + columns, left_ + columns_), north = std::max(top, top_), south = std::min(top + rows, top_ + rows_);
    const size_t count = static_cast<size_t>(columns * rows);
    // What has not come yet has no ground either, so it comes when somebody asks for that: from the same row on, or from the first one if there is much more now.
    const int known = std::min(settled_, asked_);
    const bool is_much = columns * rows - (east - west) * (south - north) > at_once_ * columns;
    asked_ = is_much ? 0 : known < rows_ ? std::clamp(known - (top - top_), 0, rows) : rows;
    settled_ = rows;
    const auto keep = [&](auto& all, const auto& nothing) {
        const auto before = std::exchange(all, {});
        all.assign(count, nothing);
        for (int row = north; row < south; row++) {
            const auto from = before.begin() + ((row - top_) * columns_ + west - left_);
            std::copy(from, from + (east - west), all.begin() + ((row - top) * columns + west - left));
        }
    };
    Ground nowhere;
    nowhere.open = nowhere.seen = 0;
    keep(now_, Air{});
    keep(last_, Air{});
    keep(ground_, nowhere);
    keep(press_, 0.0f);
    left_ = left;
    top_ = top;
    columns_ = columns;
    rows_ = rows;
    next_.assign(count, {});
    for (std::vector<float>* const all : {&across_, &down_, &pressed_, &out_, &turn_, &turns_}) all->assign(count, 0.0f);
    look_for_wind(true);
    if (is_much) return;
    const auto fill = [&](int from, int first, int to, int last) {
        if (from < to && first < last) settle(from - left, first - top, to - left, last - top);
    };
    fill(left, top, left + columns, north);
    fill(left, south, left + columns, top + rows);
    fill(left, north, west, south);
    fill(east, north, left + columns, south);
}

// The fog in these cells lies as if it had always been there: it has flowed with the wind of the last seconds. Or only that in those which had no ground.
void FogFlow::settle(int left, int top, int right, int bottom, bool all) {
    struct Then {
        float ago, counts;  // steps, and for how many of them it stands
    };
    constexpr Then kThen[] = {{10, 23.3f}, {40, 27.2f}, {85, 30.4f}, {145, 30.1f}, {230, 26.2f}, {360, 32.8f}};
    const int first = cell_of(x(left), kApart), first_down = cell_of(y(top), kApart);
    const int wide = cell_of(x(right - 1), kApart) - first + 2, high = cell_of(y(bottom - 1), kApart) - first_down + 2;
    struct Place {
        Way now, came;
    };
    std::vector<Place> places;
    places.reserve(static_cast<size_t>(wide * high));
    const float time = seconds(time_);
    if (is_inside_) places.resize(static_cast<size_t>(wide * high));
    for (int row = 0; row < high && !is_inside_; row++) {
        for (int column = 0; column < wide; column++) {
            const float at_x = static_cast<float>((first + column) * kApart), at_y = static_cast<float>((first_down + row) * kApart);
            Place place{wind_at(at_x, at_y, time), {}};
            for (const Then& then : kThen) {
                const Way way = wind_at(at_x, at_y, time - then.ago);
                place.came.across -= way.across * then.counts;
                place.came.down -= way.down * then.counts;
            }
            places.push_back(place);
        }
    }
    for (int row = top; row < bottom; row++) {
        const float down = y(row) / kApart - static_cast<float>(first_down);
        const int upper = std::min(static_cast<int>(down), high - 2);
        const float below = down - static_cast<float>(upper);
        for (int column = left; column < right; column++) {
            const float across = x(column) / kApart - static_cast<float>(first);
            const int here = std::min(static_cast<int>(across), wide - 2);
            const float beside = across - static_cast<float>(here);
            const Place* const from = &places[static_cast<size_t>(upper * wide + here)];
            const auto between = [&](Way Place::*which, float Way::*way) {
                const float above = from[0].*which.*way + (from[1].*which.*way - from[0].*which.*way) * beside;
                const float under = from[wide].*which.*way + (from[wide + 1].*which.*way - from[wide].*which.*way) * beside;
                return above + (under - above) * below;
            };
            const size_t at = static_cast<size_t>(row * columns_ + column);
            const Ground ground = ask_(self_, x(column), y(row));
            const bool had_ground = ground_[at].open > 0 || ground_[at].seen > 0;
            ground_[at] = ground;
            if (!all && had_ground) continue;
            Air& air = now_[at];
            air.across = between(&Place::now, &Way::across) * ground.open;
            air.down = between(&Place::now, &Way::down) * ground.open;
            air.came_across = between(&Place::came, &Way::across) * ground.open;
            air.came_down = between(&Place::came, &Way::down) * ground.open;
            air.much = ground.rest;
            last_[at] = air;
            press_[at] = 0;
        }
    }
}

// The wind at some places around all cells. It changes slowly there, so only some of the rows are looked at in a step.
void FogFlow::look_for_wind(bool all) {
    first_column_ = cell_of(x(0), kApart);
    first_row_ = cell_of(y(0), kApart);
    places_across_ = (columns_ * cell_) / kApart + 3;
    places_down_ = (rows_ * cell_) / kApart + 3;
    wind_.resize(static_cast<size_t>(places_across_ * places_down_));
    if (is_inside_) {
        std::fill(wind_.begin(), wind_.end(), Way{});
        return;
    }
    const float time = seconds(time_ + every_);
    const int turn = static_cast<int>(time_ / every_ % kInTurns);
    for (int row = 0; row < places_down_; row++) {
        if (!all && row % kInTurns != turn) continue;
        for (int column = 0; column < places_across_; column++) {
            wind_[static_cast<size_t>(row * places_across_ + column)] =
                wind_at(static_cast<float>((first_column_ + column) * kApart), static_cast<float>((first_row_ + row) * kApart), time);
        }
    }
}

void FogFlow::advance(const std::vector<Source>& sources) {
    constexpr int kSpreads = 180;
    last_ = now_;
    look_for_wind(false);
    blow();
    for (const Source& source : sources) let_in(source);
    spreads_ = sources.empty() ? std::max(spreads_ - every_, 0) : kSpreads;
    for (Stir& one : stirs_) {
        stir(one);
        one.lasts -= every_;
    }
    stirs_.erase(std::remove_if(stirs_.begin(), stirs_.end(), [](const Stir& one) { return one.lasts <= 0; }), stirs_.end());
    press();
    curl();
    if (spreads_ > 0) spread();
    carry();
    time_ += every_;
}

// The wind takes hold of it.
void FogFlow::blow() {
    const float takes = 1 - std::pow(1 - kTakes, static_cast<float>(every_)), step = static_cast<float>(cell_) / kApart;
    std::vector<Way>& line = line_;
    line.resize(static_cast<size_t>(columns_));
    for (int row = 0; row < rows_; row++) {
        const float down = y(row) / kApart - static_cast<float>(first_row_);
        const int upper = std::clamp(static_cast<int>(down), 0, places_down_ - 2);
        const float below = down - static_cast<float>(upper);
        const Way* const from = &wind_[static_cast<size_t>(upper * places_across_)];
        const auto wind = [&](int place) -> Way {
            const Way &above = from[place], &under = from[place + places_across_];
            return {above.across + (under.across - above.across) * below, above.down + (under.down - above.down) * below};
        };
        // It is the same from one place to the next, so it goes on by equal steps.
        float across = x(0) / kApart - static_cast<float>(first_column_);
        int here = std::clamp(static_cast<int>(across), 0, places_across_ - 2);
        Way west = wind(here), east = wind(here + 1);
        for (int column = 0; column < columns_; column++, across += step) {
            if (across >= static_cast<float>(here + 1) && here < places_across_ - 2) {
                here++;
                west = east;
                east = wind(here + 1);
            }
            const float beside = across - static_cast<float>(here);
            line[static_cast<size_t>(column)] = {west.across + (east.across - west.across) * beside, west.down + (east.down - west.down) * beside};
        }
        const size_t begins = static_cast<size_t>(row * columns_);
        const Air* const airs = &now_[begins];
        const Ground* const grounds = &ground_[begins];
        const Way* const winds = line.data();
        float *const to_across = &across_[begins], *const to_down = &down_[begins];
        for (int column = 0; column < columns_; column++) {
            const Air& air = airs[column];
            const Ground& ground = grounds[column];
            const float cold = std::min(air.much, 1.0f);
            to_across[column] = (air.across + (winds[column].across + ground.across * cold - air.across) * takes) * ground.open;
            to_down[column] = (air.down + (winds[column].down + ground.down * cold - air.down) * takes) * ground.open;
        }
    }
}

// What a blade sweeps away, and what a blow pushes aside, lies around that in a raised rim, and falls back in from there.
void FogFlow::stir(const Stir& stir) {
    constexpr float kTurned = 1.12f;  // it lies on the ground, that one sees a little from the side
    constexpr float kRim = 11, kStays = 0.85f, kHighest = 1.25f;
    const float size = static_cast<float>(cell_), rim = stir.kind == Stir::kCuts ? kRim : stir.kind == Stir::kBlows ? stir.far * 0.35f : 0;
    const float reach = stir.kind == Stir::kWalks ? stir.far * 1.35f : stir.far + rim;
    const int from_column = std::max(cell_of(stir.x - reach, cell_) - left_, 1), to_column = std::min(cell_of(stir.x + reach, cell_) - left_, columns_ - 2);
    const int from_row = std::max(cell_of(stir.y - reach, cell_) - top_, 1), to_row = std::min(cell_of(stir.y + reach, cell_) - top_, rows_ - 2);
    const float fast = std::min(std::hypot(stir.across, stir.down), kFastest), middle = (stir.from + stir.to) / 2, half = std::fabs(stir.to - stir.from) / 2 + 0.22f;
    const float turns = stir.to < stir.from ? -1.0f : 1.0f;
    float taken = 0, room = 0;
    std::vector<float>& rims = out_;  // nobody needs that before the pressure is worked out
    for (int row = from_row; row <= to_row; row++) {
        for (int column = from_column; column <= to_column; column++) {
            const size_t at = static_cast<size_t>(row * columns_ + column);
            const float beside = x(column) - stir.x, below = (y(row) - stir.y) * kTurned, far = std::hypot(beside, below);
            const float out_x = beside / (far + 0.3f * size), out_y = below / (far + 0.3f * size);
            float &across = across_[at], &down = down_[at], &much = now_[at].much;
            float goes = 0, around = 0;
            if (stir.kind == Stir::kWalks) {
                constexpr float kAlong = 1.15f, kHeld = 0.8f, kParts = 0.22f;
                const float there = 1 - smooth(stir.far * 0.55f, stir.far * 1.35f, far);
                across += (stir.across * kAlong - across) * there * kHeld * std::min(fast * 2 + 0.1f, 1.0f);
                down += (stir.down * kAlong - down) * there * kHeld * std::min(fast * 2 + 0.1f, 1.0f);
                goes = kParts * there * std::min(fast * 0.9f + 0.02f, 1.0f);
            } else if (stir.kind == Stir::kCuts) {
                constexpr float kOutward = 0.5f, kHeld = 0.9f, kClears = 0.75f;
                float aside = std::atan2(below, beside) - middle;
                aside = std::fabs(aside - 6.2831853f * std::round(aside / 6.2831853f));
                const float within = 1 - smooth(half * 0.7f, half * 1.5f, aside), there = within * smooth(stir.near - 3, stir.near + 2, far) * (1 - smooth(stir.far - 3, stir.far + 3, far));
                across += ((-out_y * turns) * stir.strength + out_x * kOutward - across) * there * kHeld;
                down += (out_x * turns * stir.strength + out_y * kOutward - down) * there * kHeld;
                goes = kClears * there;
                around = within * smooth(stir.far - 1, stir.far + 4, far) * (1 - smooth(stir.far + 5, stir.far + rim, far));
            } else {
                constexpr float kClears = 0.5f, kStrong = 1.8f;
                const float there = 1 - smooth(stir.far * 0.5f, stir.far, far);
                across += out_x * stir.strength * there;
                down += out_y * stir.strength * there;
                goes = kClears * std::min(stir.strength / kStrong, 1.0f) * (1 - smooth(stir.far * 0.3f, stir.far * 0.7f, far));
                around = smooth(stir.far * 0.65f, stir.far * 0.95f, far) * (1 - smooth(stir.far * 1.05f, stir.far * 1.35f, far));
            }
            taken += much * goes;
            much *= 1 - goes;
            rims[at] = around * ground_[at].open;
            room += rims[at];
        }
    }
    if (room <= 0) return;
    const float more = kStays * taken / room;
    for (int row = from_row; row <= to_row; row++) {
        for (int column = from_column; column <= to_column; column++) {
            const size_t at = static_cast<size_t>(row * columns_ + column);
            float& much = now_[at].much;
            much += std::min(more * rims[at], std::max(kHighest - much, 0.0f));
        }
    }
}

// It lands a little before the edge, and runs on from there, to both sides as well.
void FogFlow::let_in(const Source& source) {
    constexpr float kLands = 3, kLong = 9, kSideways = 0.8f, kHeld = 0.5f, kThick = 1.35f, kComes = 0.24f, kLobes = 0.5f;
    const Pour& pour = source.pour;
    const float fast = std::max(std::hypot(pour.across, pour.down), 0.01f), to_x = pour.across / fast, to_y = pour.down / fast, reach = pour.wide + kLands + kLong;
    const int from_column = std::max(cell_of(pour.x - reach, cell_) - left_, 1), to_column = std::min(cell_of(pour.x + reach, cell_) - left_, columns_ - 2);
    const int from_row = std::max(cell_of(pour.y - reach, cell_) - top_, 1), to_row = std::min(cell_of(pour.y + reach, cell_) - top_, rows_ - 2);
    const float comes = 1 - std::pow(1 - kComes, static_cast<float>(every_));
    for (int row = from_row; row <= to_row; row++) {
        for (int column = from_column; column <= to_column; column++) {
            const size_t at = static_cast<size_t>(row * columns_ + column);
            const float beside = x(column) - pour.x, below = y(row) - pour.y, along = beside * to_x + below * to_y - kLands, aside = below * to_x - beside * to_y;
            const float there = smooth(-4, 1, along) * (1 - smooth(kLong * 0.4f, kLong, along)) * (1 - smooth(pour.wide - 3, pour.wide + 2, std::fabs(aside))) * ground_[at].open;
            if (there <= 0) continue;
            const float part = std::clamp(aside / pour.wide, -1.0f, 1.0f) * kSideways * fast;
            // It comes in tongues, which run ahead of what lies between them.
            const float tongue = 1 + kLobes * std::sin(0.55f * aside + 1.3f * std::sin(0.9f * source.gone + 0.21f * aside));
            across_[at] += (pour.across * tongue - to_y * part - across_[at]) * there * kHeld;
            down_[at] += (pour.down * tongue + to_x * part - down_[at]) * there * kHeld;
            Air& air = now_[at];
            air.much += std::max(kThick * pour.much * tongue - air.much, 0.0f) * there * comes;
            air.came_across += (-to_x * source.gone - air.came_across) * there * kHeld;
            air.came_down += (-to_y * source.gone - air.came_down) * there * kHeld;
        }
    }
}

// Cold air sinks: where more of it lies than would by itself it runs to where there is less.
void FogFlow::spread() {
    constexpr float kRuns = 0.55f;
    const int wide = columns_, high = rows_;
    const auto more = [&](int at) { return std::max(now_[static_cast<size_t>(at)].much - ground_[static_cast<size_t>(at)].rest, 0.0f); };
    for (int row = 1; row < high - 1; row++) {
        for (int at = row * wide + 1; at < (row + 1) * wide - 1; at++) {
            across_[static_cast<size_t>(at)] -= kRuns * (more(at + 1) - more(at - 1));
            down_[static_cast<size_t>(at)] -= kRuns * (more(at + wide) - more(at - wide));
        }
    }
}

// As much as flows into a cell has to flow out of it. That makes a pressure, which spreads, and turns the air aside before it gets anywhere. Around all
// cells there is none.
void FogFlow::press() {
    const int wide = columns_, high = rows_;
    float* const across = across_.data();
    float* const down = down_.data();
    float* const out = out_.data();
    for (int row = 1; row < high - 1; row++) {
        const int begins = row * wide;
        for (int at = begins + 1; at < begins + wide - 1; at++) out[at] = 0.5f * (across[at + 1] - across[at - 1] + down[at + wide] - down[at - wide]);
    }
    for (float& pressure : press_) pressure *= 0.8f;
    for (int round = 0; round < kRounds; round++) {
        const float* const from = press_.data();
        float* const to = pressed_.data();
        for (int row = 1; row < high - 1; row++) {
            const int begins = row * wide;
            for (int at = begins + 1; at < begins + wide - 1; at++) to[at] = 0.25f * (from[at - 1] + from[at + 1] + from[at - wide] + from[at + wide] - out[at]);
        }
        std::swap(press_, pressed_);
    }
    const float* const pressure = press_.data();
    for (int row = 1; row < high - 1; row++) {
        const int begins = row * wide;
        for (int at = begins + 1; at < begins + wide - 1; at++) {
            across[at] -= 0.5f * (pressure[at + 1] - pressure[at - 1]);
            down[at] -= 0.5f * (pressure[at + wide] - pressure[at - wide]);
        }
    }
}

void FogFlow::curl() {
    const int wide = columns_, high = rows_;
    float* const across = across_.data();
    float* const down = down_.data();
    float* const turn = turn_.data();
    float* const turns = turns_.data();
    for (int row = 1; row < high - 1; row++) {
        const int begins = row * wide;
        for (int at = begins + 1; at < begins + wide - 1; at++) {
            turn[at] = 0.5f * (down[at + 1] - down[at - 1] - across[at + wide] + across[at - wide]);
            turns[at] = std::fabs(turn[at]);
        }
    }
    for (int row = 2; row < high - 2; row++) {
        const int begins = row * wide;
        for (int at = begins + 2; at < begins + wide - 2; at++) {
            const float beside = turns[at + 1] - turns[at - 1], below = turns[at + wide] - turns[at - wide];
            const float strong = kCurls * turn[at] / (std::fabs(beside) + std::fabs(below) + 0.002f);
            across[at] += strong * below;
            down[at] -= strong * beside;
        }
    }
}

// Everything goes with it: its own way, the fog, and from where that has come. What a gust gets at is thin, and in the lee of a tree it stays.
void FogFlow::carry() {
    constexpr float kThinned = 0.5f, kFrom = 0.05f, kTo = 0.45f;  // squares of how fast it is
    const int wide = columns_;
    const size_t count = now_.size();
    for (size_t at = 0; at < count; at++) {
        const float open = ground_[at].open;
        now_[at].across = std::clamp(across_[at], -kFastest, kFastest) * open;
        now_[at].down = std::clamp(down_[at], -kFastest, kFastest) * open;
    }
    const float steps = static_cast<float>(every_), pace = steps / static_cast<float>(cell_), comes = steps / (is_inside_ ? kDries : kRemembers), forgets = is_inside_ ? steps / kForgets : comes, farthest = kFarthest;
    const float last_column = static_cast<float>(columns_) - 1.001f, last_row = static_cast<float>(rows_) - 1.001f;
    const float keeps = 1 - forgets, mixes = 1 - std::pow(1 - kMixes, steps);
    for (int row = 0; row < rows_; row++) {
        const size_t begins = static_cast<size_t>(row * wide), up = row > 0 ? static_cast<size_t>(wide) : 0, down = row + 1 < rows_ ? static_cast<size_t>(wide) : 0;
        for (int column = 0; column < wide; column++) {
            const size_t at = begins + static_cast<size_t>(column);
            const Air& here = now_[at];
            const float from_x = std::min(std::max(static_cast<float>(column) - here.across * pace, 0.0f), last_column);
            const float from_y = std::min(std::max(static_cast<float>(row) - here.down * pace, 0.0f), last_row);
            const int left = static_cast<int>(from_x), upper = static_cast<int>(from_y);
            const float beside = from_x - static_cast<float>(left), below = from_y - static_cast<float>(upper);
            const float fourth = beside * below, third = below - fourth, second = beside - fourth, first = 1 - beside - third;
            const Air* const from = &now_[static_cast<size_t>(upper * wide + left)];
            const Air &a = from[0], &b = from[1], &c = from[wide], &d = from[wide + 1];
            const auto mixed = [&](float Air::*what) { return a.*what * first + b.*what * second + c.*what * third + d.*what * fourth; };
            const float fast = here.across * here.across + here.down * here.down;
            const float rest = ground_[at].rest * (1 - kThinned * std::min(std::max((fast - kFrom) / (kTo - kFrom), 0.0f), 1.0f));
            const Air &west = now_[at - (column > 0)], &east = now_[at + (column + 1 < wide)], &north = now_[at - up], &south = now_[at + down];
            const auto around = [&](float Air::*what) { return (0.25f * (west.*what + east.*what + north.*what + south.*what) - here.*what) * mixes; };
            const float much = mixed(&Air::much), came_across = (mixed(&Air::came_across) + around(&Air::came_across) - here.across * steps) * keeps;
            const float came_down = (mixed(&Air::came_down) + around(&Air::came_down) - here.down * steps) * keeps;
            next_[at] = {mixed(&Air::across), mixed(&Air::down), std::min(much + (rest - much) * comes, kMost), std::min(std::max(came_across, -farthest), farthest),
                         std::min(std::max(came_down, -farthest), farthest)};
        }
    }
    std::swap(now_, next_);
}

}  // namespace beyond
