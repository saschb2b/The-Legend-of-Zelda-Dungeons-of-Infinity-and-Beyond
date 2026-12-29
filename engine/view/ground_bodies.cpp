#include "view/ground_bodies.h"

#include <algorithm>
#include <cmath>
#include <utility>

#include "view/chance.h"
#include "view/ground_edges.h"
#include "view/ground_fields.h"
#include "view/ground_soft.h"

namespace beyond {

namespace {

constexpr float kBelow = -0.08f;    // So deep below the floor the earth ends, and there one does not see it any more.
constexpr float kAbove = 0.03f;     // Everywhere else it is at least so high: where it is not one sees the painted floor below it, which has neither grains nor a side.
constexpr float kFurthest = 9;      // pixels from a stone or from whatever stands there: beyond that nothing of it is left
constexpr float kHidden = 0.8f;     // so far inside of a stone nobody sees the earth below it
constexpr float kWhole = 0.96f;     // Light from above up to which the picture of one ground stays where it is. Above that it frays into the next one (close_shaders.h).
constexpr float kUnder = 0.10f;     // so high the earth is at most below something flat that lies on it
constexpr float kLeastSnow = 0.4f;  // Earth is about so high below it.
constexpr int kSeed = 2700, kField = 64;

float soft(float from, float to, float value) {
    const float part = std::clamp((value - from) / (to - from), 0.0f, 1.0f);
    return part * part * (3 - 2 * part);
}

}  // namespace

bool GroundBodies::is_body(const GroundPlan& ground, uint8_t kind) {
    const GroundStyle& style = style_of(kind);
    return style.has_body() && (ground.is_outdoors || !style.near.outdoors);
}

bool GroundBodies::has(const GroundPlan& ground) {
    for (size_t kind = 0; kind < ground.kinds.size(); kind++) {
        if (ground.kinds[kind].is_there && is_body(ground, static_cast<uint8_t>(kind))) return true;
    }
    return false;
}

GroundBodies::GroundBodies(const GroundPlan& ground, const Grit& grit, const HeightMap& stands, const Footing& footing, bool full, const GroundForm* form, std::vector<GroundForm::Pebble> pebbles)
    : ground_(ground), form_(form && !form->heights.empty() ? form : nullptr), pebbles_(std::move(pebbles)), stands_(stands), footing_(footing), full_(full), cell_(full ? 2 : 4), columns_(ground.width() / cell_ + 1), rows_(ground.height() / cell_ + 1),
      noise_(kField, kField, kSeed + ground.whole), outline_(grit, stands, footing, full), layer_(ground), nodes_(static_cast<size_t>(columns_ * rows_)), is_earth_(nodes_.size()), is_foot_(nodes_.size()), is_covered_(nodes_.size()), is_hidden_(nodes_.size()),
      high_(nodes_.size()), looks_(nodes_.size()), open_(nodes_.size(), 1.0f) {
    for (const Rectangle& place : footing.lying) keep_low(place);
    for (const Rectangle& place : footing.timbers) made_.near.timbers.push_back({place.left - stands.x, place.top - stands.y, place.right - stands.x, place.bottom - stands.y});
    GroundCast& cast = made_.cast;
    cast.x = stands.x, cast.y = stands.y, cast.floor = stands.floor, cast.snows = !ground.snow.empty();
    cast.width = ground.width(), cast.height = ground.height(), cast.left = ground.left, cast.top = ground.top, cast.whole = ground.whole;
    cast.cell = cell_, cast.columns = columns_, cast.rows = rows_;
    cast.wide_columns = ground.width() / GroundCast::kSquare + 1, cast.wide_rows = ground.height() / GroundCast::kSquare + 1;
}

// How high the wind has blown the sand below all of it
void GroundBodies::lie_on_form(int row) {
    constexpr float kOver = 0.05f;  // Its own quads are cut in another way than those of the floor.
    GroundCast& cast = made_.cast;
    if (!form_) return;
    if (row == 0) cast.under.resize(static_cast<size_t>(cast.wide_columns * cast.wide_rows));
    for (int column = 0; column < cast.wide_columns; column++) {
        const float x = static_cast<float>(column * GroundCast::kSquare), y = static_cast<float>(row * GroundCast::kSquare), high = std::max(form_->height_at(static_cast<double>(x), static_cast<double>(y)), form_->round_at(x, y));
        const uint8_t number = static_cast<uint8_t>(std::min(high > 0 ? std::ceil((high + kOver) * GroundCast::kUnderParts) : 0.0f, 255.0f));
        cast.under[static_cast<size_t>(row * cast.wide_columns + column)] = number, cast.highest = std::max(cast.highest, static_cast<float>(number) / GroundCast::kUnderParts);
    }
}

float GroundBodies::noise(float x, float y, float size, int which) const {
    // Each of them somewhere else in the same field, and no place below 0
    const float more = static_cast<float>(kField * 64 + which * 17) + 0.37f;
    return static_cast<float>(noise_.at(static_cast<double>(whole_x(x) / size + more), static_cast<double>(whole_y(y) / size + more)));
}

void GroundBodies::keep_low(const Rectangle& place) {
    constexpr float kMore = 2;  // pixels: what lies between two of them, too
    const float cell = static_cast<float>(cell_);
    const auto node_at = [&](float at, float from, int count) { return std::clamp(static_cast<int>(std::ceil((at - from) / cell)), 0, count); };
    const int left = node_at(place.left - kMore, stands_.x, columns_), right = node_at(place.right + kMore, stands_.x, columns_);
    const int top = node_at(place.top - kMore, stands_.y, rows_), bottom = node_at(place.bottom + kMore, stands_.y, rows_);
    for (int row = top; row < bottom; row++) std::fill(is_covered_.begin() + static_cast<ptrdiff_t>(node(left, row)), is_covered_.begin() + static_cast<ptrdiff_t>(node(left, row)) + std::max(right - left, 0), uint8_t{1});
}

bool GroundBodies::step() {
    // Each of them takes less than half a millisecond on a PC.
    constexpr int kSlabs = 24, kMeasured = 60, kLeaning = 60, kNodes = 12000, kLaid = 12;
    const auto rows_of = [&](int places, int wide) { return std::max(places / std::max(wide, 1), 1); };
    const auto over = [&](int rows, int most, auto&& visit) {
        for (int i = 0; i < most && done_ < rows; i++) visit(done_++);
        if (done_ >= rows) stage_++, done_ = 0;
        return true;
    };
    const auto measure_from = [&](std::vector<uint8_t> inside, std::vector<float>& to) {
        if (!field_) field_ = std::make_unique<EdgeField>(std::move(inside), columns_, rows_, kFurthest / static_cast<float>(cell_));
        if (field_->step(kNodes)) return true;
        to = field_->take();
        for (float& far : to) far *= static_cast<float>(cell_);
        field_.reset();
        stage_++;
        return true;
    };
    switch (stage_) {
        case kLay:
            if (layer_.step(kSlabs)) return true;
            slabs_ = layer_.take();
            for (const Slab& slab : slabs_) lies_.push_back(slab.count && is_body(ground_, slab.ground) ? lie_of(slab) : Lie());
            sort_stones();
            stage_++;
            return true;
        case kTread:
            if (!use_) use_ = std::make_unique<GroundUse>(ground_, GroundUse::InSteps());
            else if (!use_->step(ground_)) stage_++;
            return true;
        case kSnow:
            if (!cover_ && !ground_.snow.empty()) cover_ = std::make_unique<SnowCover>(ground_, *use_, cell_, columns_, rows_);
            if (cover_ && cover_->step()) return true;
            if (cover_) snow_ = cover_->take();
            cover_.reset();
            is_buried_.resize(slabs_.size());
            stage_++;
            return true;
        case kStand: return over(rows_, rows_of(3000, columns_), [&](int row) { stand_at(row); });
        case kMeasure: return over(static_cast<int>(slabs_.size()), kMeasured, [&](int number) { measure(static_cast<size_t>(number)); });
        case kBorder: {
            // Earth lies against a wall. It only ends where something else begins on the floor.
            std::vector<uint8_t> inside;
            if (!field_) {
                inside = is_earth_;
                for (size_t at = 0; at < inside.size(); at++) inside[at] = inside[at] | is_foot_[at];
            }
            return measure_from(std::move(inside), to_border_);
        }
        case kFeet: return measure_from(field_ ? std::vector<uint8_t>() : is_foot_, to_foot_);
        case kSides: return over(static_cast<int>(footing_.standing.size()), kLeaning, [&](int number) { lean_on(footing_.standing[static_cast<size_t>(number)]); });
        case kRims: return over(rows_, rows_of(1000, columns_), [&](int row) { raise(row); });
        case kStones: return over(static_cast<int>(slabs_.size()), kLaid, [&](int number) { add_stone(static_cast<size_t>(number)); });
        case kPainted: return over(static_cast<int>(static_cast<float>(ground_.height()) / EarthPebble::kSquare), 20, [&](int row) { find_pebbles(row); });
        case kPebbles: return over(static_cast<int>(pebbles_.size()), kLaid, [&](int number) { add_pebble(pebbles_[static_cast<size_t>(number)]); });
        case kForm: return over(made_.cast.wide_rows, rows_of(2000, made_.cast.wide_columns), [&](int row) { lie_on_form(row); });
        case kCrumbs: return over(ground_.height() / Crumb::kStep, rows_of(300, ground_.width() / Crumb::kStep), [&](int row) {
            for (int column = 0; full_ && column < ground_.width() / Crumb::kStep; column++) add_crumb(column, row);
        });
        case kSprouts: return over(ground_.height() / kSprout, rows_of(2000, ground_.width() / kSprout), [&](int row) {
            for (int column = 0; column < ground_.width() / kSprout; column++) grow(column, row);
        });
        case kEarth: return over(rows_, rows_of(6000, columns_), [&](int row) { take_row(row); });
        case kSort:
            sort_parts();
            stage_++;
            return true;
        default: return false;
    }
}

// --- What there is ---------------------------------------------------------------------------------------------------

GroundBodies::Lie GroundBodies::lie_of(const Slab& slab) const {
    const GroundStyle::Near& near = style_of(slab.ground).near;
    const int column = static_cast<int>(std::floor(whole_x(slab.x) * 3)), row = static_cast<int>(std::floor(whole_y(slab.y) * 3));
    // Snow lies as it is painted, and the picture does not know which stone is a little lower than its neighbour.
    constexpr float kInSnow = 0.3f;
    const float own = (static_cast<float>(chance(column, row, kSeed + 1 + ground_.whole * 64)) * 2 - 1) * (ground_.snow.empty() ? 1 : kInSnow);
    Lie lie{std::max(near.high * (1 + near.varies * own) + slab.lift, GroundCast::kLeast + 0.1f), slab.tilt_across * near.leans, slab.tilt_down * near.leans};
    // One corner of it may be as low as the earth, but none below it.
    const float falls = std::fabs(lie.across) * slab.wide + std::fabs(lie.down) * slab.tall, most = lie.high - GroundCast::kLeast;
    if (falls > most) lie.across *= most / falls, lie.down *= most / falls;
    return lie;
}

float GroundBodies::top_of(int stone, float x, float y) const {
    const Slab& slab = slabs_[static_cast<size_t>(stone)];
    const Lie& lie = lies_[static_cast<size_t>(stone)];
    return lie.high + lie.across * (x - slab.x) + lie.down * (y - slab.y);
}

// How high the snow lies there
float GroundBodies::snow_at(float x, float y) const {
    if (snow_.empty()) return -kFurthest;
    const float cell = static_cast<float>(cell_), right = std::clamp(x / cell, 0.0f, static_cast<float>(columns_ - 1) - 0.001f), down = std::clamp(y / cell, 0.0f, static_cast<float>(rows_ - 1) - 0.001f);
    const int column = static_cast<int>(right), row = static_cast<int>(down);
    const float part = right - static_cast<float>(column), below = down - static_cast<float>(row);
    return (snow_[node(column, row)] * (1 - part) + snow_[node(column + 1, row)] * part) * (1 - below) + (snow_[node(column, row + 1)] * (1 - part) + snow_[node(column + 1, row + 1)] * part) * below;
}

// Whether something flat lies there. The end of a rib or the lower lip of a boulder is as low as a slab, but only a line, and earth lies against it as against the rest.
bool GroundBodies::is_slab_at(int x, int y) const {
    const auto is_low = [&](int at_x, int at_y) {
        const int rise = outline_.rise_at(at_x, at_y);
        return rise > 0 && rise <= StoneOutline::kHigh && !(rise & HeightMap::kHasFloor);
    };
    if (!is_low(x, y)) return false;
    int low = 0;
    for (int i = 0; i < 9; i++) low += is_low(x + i % 3 - 1, y + i / 3 - 1);
    return low >= 4;
}

// Which nodes of this row are ground, and at which of them something stands
void GroundBodies::stand_at(int row) {
    if (row == 0) {
        // Below the crown of a tree is its foot, and that lies in a list of its own.
        for (const HeightMap::Foot& foot : stands_.feet) {
            const float x = foot.x - stands_.x, y = foot.y - stands_.y, cell = static_cast<float>(cell_);
            for (int down = std::max(static_cast<int>((y - foot.deep) / cell), 0); down <= std::min(static_cast<int>((y + foot.deep) / cell) + 1, rows_ - 1); down++) {
                for (int across = std::max(static_cast<int>((x - foot.wide) / cell), 0); across <= std::min(static_cast<int>((x + foot.wide) / cell) + 1, columns_ - 1); across++) {
                    const float off_x = (static_cast<float>(across) * cell - x) / std::max(foot.wide, 1.0f), off_y = (static_cast<float>(down) * cell - y) / std::max(foot.deep, 1.0f);
                    if (foot.is_round ? off_x * off_x + off_y * off_y <= 1 : std::max(std::fabs(off_x), std::fabs(off_y)) <= 1) is_foot_[node(across, down)] = 1;
                }
            }
        }
    }
    for (int column = 0; column < columns_; column++) {
        const int x = column * cell_, y = row * cell_;
        const bool is_deep = !snow_.empty() && snow_[node(column, row)] > SnowCover::kHides;  // The snow is one body, whatever lies below it.
        bool is_earth = true;
        int standing = 0, hidden = 0;
        for (int i = 0; i < 4; i++) {
            const int at_x = x - i % 2, at_y = y - i / 2;
            const uint8_t kind = ground_.ground(std::clamp(at_x, 0, ground_.width() - 1), std::clamp(at_y, 0, ground_.height() - 1));
            is_earth = is_earth && (is_body(ground_, kind) || (is_deep && kind != GroundStyle::kNothing) || is_timber(kind));
            const int rise = outline_.rise_at(at_x, at_y);
            standing += rise > StoneOutline::kHigh && !(rise & HeightMap::kHasFloor), hidden += rise > StoneOutline::kHigh && !(rise & HeightMap::kIsCrown);
            // Somebody has laid something on the earth, slabs for example. What lies between two of them is as low as they are.
            for (const int off : {0, 2}) {
                if (is_slab_at(i % 2 ? at_x - off : at_x + off, i / 2 ? at_y - off : at_y + off)) is_covered_[node(column, row)] = 1;
            }
        }
        const size_t at = node(column, row);
        is_earth_[at] = is_earth, is_hidden_[at] = hidden == 4;
        if (standing >= 2) is_foot_[at] = 1;
    }
}

// How far every node around the foot of a body lies from that
void GroundBodies::lean_on(const Footing::Side& side) {
    const float cell = static_cast<float>(cell_), left_x = side.left_x - stands_.x, left_y = side.left_y - stands_.y, along_x = side.right_x - side.left_x, along_y = side.right_y - side.left_y;
    const float length = std::max(along_x * along_x + along_y * along_y, 0.01f);
    const auto [left, right] = std::minmax({left_x, left_x + along_x});
    const auto [top, bottom] = std::minmax({left_y, left_y + along_y});
    const int first = std::max(static_cast<int>((left - kFurthest) / cell), 0), last = std::min(static_cast<int>((right + kFurthest) / cell) + 1, columns_ - 1);
    for (int row = std::max(static_cast<int>((top - kFurthest) / cell), 0); row <= std::min(static_cast<int>((bottom + kFurthest) / cell) + 1, rows_ - 1); row++) {
        for (int column = first; column <= last; column++) {
            const float x = static_cast<float>(column) * cell - left_x, y = static_cast<float>(row) * cell - left_y, part = std::clamp((x * along_x + y * along_y) / length, 0.0f, 1.0f);
            float& far = to_foot_[node(column, row)];
            far = std::max(far, -std::hypot(x - part * along_x, y - part * along_y));
        }
    }
}

// How far every node around a stone lies from its edge
void GroundBodies::measure(size_t number) {
    const Slab& slab = slabs_[number];
    if (slab.count == 0 || !is_body(ground_, slab.ground)) return;
    const float cell = static_cast<float>(cell_);
    const int left = std::max(static_cast<int>((slab.left - kFurthest) / cell), 0), right = std::min(static_cast<int>((slab.right + kFurthest) / cell) + 1, columns_ - 1);
    const int top = std::max(static_cast<int>((slab.top - kFurthest) / cell), 0), bottom = std::min(static_cast<int>((slab.bottom + kFurthest) / cell) + 1, rows_ - 1);
    for (int row = top; row <= bottom; row++) {
        for (int column = left; column <= right; column++) {
            const float inside = GroundEdges::inside_of(slab, static_cast<float>(column) * cell, static_cast<float>(row) * cell);
            Node& here = nodes_[node(column, row)];
            if (inside > here.inside) here = {inside, static_cast<int>(number)};
        }
    }
}

// --- The earth -------------------------------------------------------------------------------------------------------

// How high it may be at a node. Its quads are as wide as half a stone, so one that reaches over a rim would cut through the stone. It hardly can if the earth is low enough
// on both sides of every rim around, and press() does the rest. `outside` is the same for what one sees of it: how it falls below a stone nobody asks.
float GroundBodies::lowest_at(size_t at) const { return kBelow * soft(2, 0, to_border_[at]) + kAbove * soft(0, 2, to_border_[at]); }

float GroundBodies::highest_at(float x, float y, float& outside) const {
    constexpr float kBeside = 0.34f, kDown = 0.7f, kUp = 0.18f;  // the part of a stone's height that every net stays below, and how far below and above that a pixel away from it
    float highest = kFurthest;
    outside = kFurthest;
    for (const int number : around_) {
        const Slab& slab = slabs_[static_cast<size_t>(number)];
        const float inside = GroundEdges::inside_of(slab, x, y), off = std::max(-inside, 0.0f);
        const float part = std::min(off / std::max(std::hypot(slab.x - x, slab.y - y), 0.1f), 1.0f);
        const float rim = kBeside * std::max(top_of(number, x + (slab.x - x) * part, y + (slab.y - y) * part), GroundCast::kLeast) + kUp * off;
        highest = std::min(highest, rim - kDown * std::max(inside, 0.0f)), outside = std::min(outside, rim);
    }
    return highest;
}

// The wind has blown sand or snow against whatever stands there, and what is too steep runs down again. So it lies in one soft drift, also around the ribs of a skeleton.
float GroundBodies::drift_at(int column, int row, float wide) const {
    static constexpr float kOf[] = {0.0625f, 0.25f, 0.375f, 0.25f, 0.0625f};
    float all = 0;
    for (int i = 0; i < 25; i++) {
        const size_t at = node(std::clamp(column + i % 5 - 2, 0, columns_ - 1), std::clamp(row + i / 5 - 2, 0, rows_ - 1));
        all += kOf[i % 5] * kOf[i / 5] * soft(wide, 0, std::max(-to_foot_[at], 0.0f));
    }
    return all;
}

// How high it is at a node, how high it looks there, and how much light from above gets there
float GroundBodies::earth_at(int column, int row, float& looks, float& open) {
    const float x = static_cast<float>(column * cell_), y = static_cast<float>(row * cell_);
    const size_t at = node(column, row);
    const Node& here = nodes_[at];
    float highest = kFurthest, outside = kFurthest;
    if (here.stone >= 0) {
        constexpr float kAround = 6;
        look_around(x - kAround, y - kAround, x + kAround, y + kAround);
        highest = highest_at(x, y, outside);
    }
    open = kWhole, looks = kBelow;
    if (to_border_[at] <= 0) return kBelow;
    const float walked = use_->walked()[use_->node(x, y)];
    const uint8_t kind = ground_.ground(std::min(column * cell_, ground_.width() - 1), std::min(row * cell_, ground_.height() - 1));
    const bool is_sand = style_of(kind).sort == GroundStyle::kSand;
    const bool drifts = is_sand || !snow_.empty();
    const float heaps = style_of(kind).near.heaps, lumps = is_sand ? 0.25f : 1.0f;  // Sand has none.
    // Rain and feet have made it uneven, and feet have trodden it flat again where everybody walks.
    const float broad = noise(x, y, 21, 0) * 2 - 1, close = lumps * (noise(x, y, 8.5f, 1) * 2 - 1), small = lumps * (noise(x, y, 4.3f, 2) * 2 - 1);
    // Where another one begins they grow into each other. Beside a stone they must not, or bits of that would lie about, and what is painted elsewhere stays whole.
    if (here.inside < -5) {
        constexpr int kNext = 5, kWays[][2] = {{-kNext, 0}, {kNext, 0}, {0, -kNext}, {0, kNext}};
        for (const auto& [across, down] : kWays) {
            const uint8_t other = ground_.ground(column * cell_ + across, row * cell_ + down);
            if (other != kind && other != GroundStyle::kNothing && is_body(ground_, other)) open = 1;
        }
    }
    float high = heaps * std::max(0.62f + (0.46f * broad + 0.34f * close) * (1 - 0.5f * walked) + 0.18f * small - 0.30f * walked, 0.05f);
    if (here.stone >= 0) {
        // Beside a stone it lies where it was when that was laid, or has been washed out.
        const float top = top_of(here.stone, x, y), off = std::max(-here.inside, 0.0f);
        const float beside = top * (0.08f + 0.52f * soft(0.30f, 0.70f, noise(x, y, 6.5f, 3)));
        high += (beside - high) * std::exp(-off * off / 5.0f);
        high = std::min(high, outside);
        open *= 1 - 0.40f * std::exp(-off / 1.4f) * std::clamp(top - high, 0.0f, 1.0f);
    }
    // Rain has washed it against whatever stands there. Whoever goes in and out keeps it low.
    if (const float far = std::max(-to_foot_[at], 0.0f); far < kFurthest - 1) {
        const float more = noise(x, y, 7, 4), further = noise(x, y, 11, 5);
        const float beside = drifts ? (0.45f + 0.65f * more) * drift_at(column, row, 5 + 2 * further) : (0.85f + 1.25f * more) * soft(2.6f + 3.4f * further, 0, far);
        // The room beside this one does not know of it, so on the line between them there is none.
        const float inland = soft(0, 10, std::min({x, y, static_cast<float>(ground_.width()) - x, static_cast<float>(ground_.height()) - y}));
        high += inland * beside * (1 - 0.85f * walked) * std::max(1 - std::max(here.inside, 0.0f), 0.0f);
        high = std::min(high, outside);
        open *= 1 - 0.45f * std::exp(-far / 2.0f);
    }
    if (is_covered_[at]) high = std::min(high, kUnder);
    // Below the timbers of a kerb it goes on. It lies against their sides, and never over their edge.
    if (!footing_.timbers.empty()) {
        constexpr float kBelowThem = 0.85f, kBesideThem = 1.1f;
        const auto is_at = [&](int across, int down) { return is_timber(ground_.ground(column * cell_ + across, row * cell_ + down)); };
        if (is_at(0, 0)) high = std::min(high, kBelowThem);
        else if (is_at(-cell_, 0) || is_at(cell_, 0) || is_at(0, -cell_) || is_at(0, cell_)) high = std::min(high, kBesideThem);
    }
    looks = high * soft(0, 4, to_border_[at]) + kBelow * soft(2, 0, to_border_[at]);
    const float earth = std::max(std::min(looks, highest), lowest_at(at));
    if (snow_.empty()) return earth;
    // It lies over all of that, and over low stones. From below nothing shows through, so there it has one picture. Slabs and the boards of a bridge have their own.
    const float snow = std::min(snow_[at] * soft(0, 5, to_border_[at]), is_covered_[at] ? kUnder : kFurthest);
    open += (kWhole - open) * soft(0, 0.12f, snow - earth);
    looks = std::max(looks, snow);
    return std::max(earth, snow);
}

void GroundBodies::raise(int row) {
    for (int column = 0; column < columns_; column++) high_[node(column, row)] = earth_at(column, row, looks_[node(column, row)], open_[node(column, row)]);
}

// A quad of the net that comes out of a stone's rim there goes down until it does not. A band of earth across a stone would be a crack, and those tell of something.
void GroundBodies::press(const Point& rim) {
    constexpr float kLess = 0.04f;
    const int by = full_ ? 2 : 1;  // nodes, as lay_earth() does it
    const float wide = static_cast<float>(by * cell_);
    const int column = static_cast<int>(rim.x / wide) * by, row = static_cast<int>(rim.y / wide) * by;
    if (rim.x < 0 || rim.y < 0 || column + by >= columns_ || row + by >= rows_) return;
    const float right = rim.x / wide - static_cast<float>(column / by), down = rim.y / wide - static_cast<float>(row / by);
    const float before = high_[node(column, row)], beside = high_[node(column + by, row)], below = high_[node(column, row + by)], last = high_[node(column + by, row + by)];
    // Whichever way its two triangles are cut
    const float falling = right > down ? before + (beside - before) * right + (last - beside) * down : before + (below - before) * down + (last - below) * right;
    const float rising = right + down < 1 ? before + (beside - before) * right + (below - before) * down : last + (below - last) * (1 - right) + (beside - last) * (1 - down);
    const float much = std::max(falling, rising) - (rim.z - kLess);
    if (much <= 0) return;
    for (int i = 0; i < (by + 1) * (by + 1); i++) {
        const size_t at = node(column + i % (by + 1), row + i / (by + 1));
        high_[at] = std::max(high_[at] - much, lowest_at(at));
    }
}

// Which stones reach into every part of the floor
void GroundBodies::sort_stones() {
    parts_across_ = ground_.width() / kPart + 1, parts_down_ = ground_.height() / kPart + 1;
    first_.assign(static_cast<size_t>(parts_across_ * parts_down_) + 1, 0);
    const auto part = [](float at, int parts) { return std::clamp(static_cast<int>(at) / kPart, 0, parts - 1); };
    for (const bool counts : {true, false}) {
        for (size_t number = 0; number < slabs_.size(); number++) {
            const Slab& slab = slabs_[number];
            if (slab.count == 0 || !is_body(ground_, slab.ground)) continue;
            for (int row = part(slab.top, parts_down_); row <= part(slab.bottom, parts_down_); row++) {
                for (int column = part(slab.left, parts_across_); column <= part(slab.right, parts_across_); column++) {
                    int& at = first_[static_cast<size_t>(row * parts_across_ + column)];
                    if (counts) at++;
                    else there_[static_cast<size_t>(--at)] = static_cast<int>(number);
                }
            }
        }
        if (!counts) break;
        for (size_t at = 1; at < first_.size(); at++) first_[at] += first_[at - 1];
        there_.resize(static_cast<size_t>(first_.back()));
    }
}

// The stones that reach into a part of the floor, for highest_at()
void GroundBodies::look_around(float left, float top, float right, float bottom) {
    around_.clear();
    const auto part = [](float at, int parts) { return std::clamp(static_cast<int>(at) / kPart, 0, parts - 1); };
    for (int row = part(top, parts_down_); row <= part(bottom, parts_down_); row++) {
        for (int column = part(left, parts_across_); column <= part(right, parts_across_); column++) {
            const size_t here = static_cast<size_t>(row * parts_across_ + column);
            for (int at = first_[here]; at < first_[here + 1]; at++) {
                const int stone = there_[static_cast<size_t>(at)];
                const Slab& slab = slabs_[static_cast<size_t>(stone)];
                if (slab.left > right || slab.right < left || slab.top > bottom || slab.bottom < top) continue;
                if (std::find(around_.begin(), around_.end(), stone) == around_.end()) around_.push_back(stone);
            }
        }
    }
}

// What there is of the earth in this row of nodes, as the numbers of a cast. Its quads are four pixels wide. Only at the foot of what stands there they are smaller in
// the better qualities.
void GroundBodies::take_row(int row) {
    GroundCast& cast = made_.cast;
    GroundForm::Near& near = made_.near;
    const int by = GroundCast::kSquare / cell_;  // nodes
    if (row == 0) {
        cast.high.resize(nodes_.size()), near.high.resize(nodes_.size());
        cast.looks.resize(static_cast<size_t>(cast.wide_columns * cast.wide_rows)), cast.open.resize(cast.looks.size());
        cast.squares.resize(static_cast<size_t>((cast.wide_columns - 1) * (cast.wide_rows - 1)));
        near.step = cell_, near.columns = columns_, near.rows = rows_;
    }
    for (int column = 0; column < columns_; column++) {
        const size_t at = node(column, row);
        const Node& here = nodes_[at];
        const float stone = here.inside > 0.3f ? top_of(here.stone, static_cast<float>(column * cell_), static_cast<float>(row * cell_)) : 0;
        cast.high[at] = GroundCast::number_of(high_[at]);
        // A foot sinks into snow, but not into what lies below it.
        constexpr float kSinks = 0.45f;
        float stands = std::max(high_[at], stone) + (stepped_.empty() ? 0 : stepped_[at]);
        if (!snow_.empty()) stands -= kSinks * std::max(stands - std::max(stone, kLeastSnow), 0.0f);
        near.high[at] = static_cast<uint8_t>(std::clamp(stands * GroundForm::Near::kParts, 0.0f, 255.0f));
    }
    if (row % by || row / by >= cast.wide_rows) return;
    const int line = row / by;
    for (int column = 0; column < cast.wide_columns; column++) {
        const size_t at = node(column * by, row), wide = static_cast<size_t>(line * cast.wide_columns + column);
        cast.looks[wide] = GroundCast::number_of(looks_[at]), cast.open[wide] = static_cast<uint8_t>(open_[at] * 255 + 0.5f);
        if (column + 1 == cast.wide_columns || line + 1 == cast.wide_rows) continue;
        bool is_seen = false, is_bare = false, is_at_foot = false;
        for (int i = 0; i < (by + 1) * (by + 1); i++) {
            const size_t one = at + static_cast<size_t>(i / (by + 1) * columns_ + i % (by + 1));
            is_seen = is_seen || high_[one] > kBelow + 0.01f;
            is_bare = is_bare || nodes_[one].inside < kHidden || (!is_buried_.empty() && nodes_[one].stone >= 0 && is_buried_[static_cast<size_t>(nodes_[one].stone)]);
            is_at_foot = is_at_foot || std::fabs(to_foot_[one] + 2.5f) < 3;
        }
        if (!is_seen || !is_bare) continue;
        const uint8_t kind = ground_.ground(column * GroundCast::kSquare + GroundCast::kSquare / 2, row * cell_ + GroundCast::kSquare / 2);
        const bool is_sand = snow_.empty() && is_body(ground_, kind) && style_of(kind).sort == GroundStyle::kSand;
        cast.has_sand = cast.has_sand || is_sand;
        cast.squares[static_cast<size_t>(line * (cast.wide_columns - 1) + column)] = static_cast<uint8_t>((by > 1 && is_at_foot ? GroundCast::kFour : GroundCast::kOne) | (is_sand ? GroundCast::kSand : 0));
    }
}

// --- The stones ------------------------------------------------------------------------------------------------------

// Its outline and how it lies. All else follows from that (GroundCast::find_rings).
void GroundBodies::add_stone(size_t number) {
    const Slab& slab = slabs_[number];
    if (slab.count == 0 || !is_body(ground_, slab.ground) || lies_[number].high <= 0) return;
    if (slab.right < 0 || slab.bottom < 0 || slab.left > static_cast<float>(ground_.width()) || slab.top > static_cast<float>(ground_.height())) return;
    float x = 0, y = 0;
    if (!outline_.begin(slab, x, y)) return;
    GroundCast& cast = made_.cast;
    const Lie& lie = lies_[number];
    const float around = 6.2832f * std::sqrt((slab.wide * slab.wide + slab.tall * slab.tall) / 2);
    GroundCast::Stone stone{x, y, slab.wide, slab.tall, top_of(static_cast<int>(number), x, y), lie.across, lie.down, static_cast<uint32_t>(cast.rays.size()), 0, slab.ground};
    stone.count = static_cast<uint8_t>(std::clamp(static_cast<int>(around / (full_ ? 1.7f : 2.8f)) / 2 * 2, full_ ? 12 : 8, GroundCast::kMostRays));
    const int rays = stone.count;
    GroundCast::Rings rings;
    cast.find_ways(stone, rings);
    float far[GroundCast::kMostRays];
    outline_.find(stone, rings, far);
    for (int i = 0; i < rays; i++) cast.rays.push_back(static_cast<uint16_t>(far[i] * GroundCast::kFar));
    cast.find_rings(stone, cast.rays.data() + stone.rays, rings);
    if (is_buried(stone, rings) || is_snowed(slab, x, y)) {
        stone.is_buried = true, is_buried_[number] = 1;
        return cast.stones.push_back(stone);
    }
    cast.stones.push_back(stone);
    for (int ring = 1; ring < rings.count; ring++) {
        for (int i = 0; i < rays; i++) {
            if (const Point& point = rings.points[ring][i]; snow_at(point.x, point.y) <= point.z) press(point);
        }
    }
}

// Whether so much snow lies on it that one sees nothing of it
bool GroundBodies::is_buried(const GroundCast::Stone& stone, const GroundCast::Rings& rings) const {
    const auto is_below = [&](const Point& point) { return snow_at(point.x, point.y) > point.z - GroundCast::kThin; };
    const Point* const top = rings.points[rings.count - 1];
    return !snow_.empty() && is_below(rings.middle) && std::all_of(top, top + stone.count, is_below);
}

// On a single stone in the earth the painter lays as much snow as beside it (GroundSnow::lay). So all of it is white, however far it stands out of that.
bool GroundBodies::is_snowed(const Slab& slab, float x, float y) const {
    constexpr float kWhite = 0.09f;
    if (snow_.empty()) return false;
    const uint8_t kind = ground_.ground(std::clamp(static_cast<int>(x), 0, ground_.width() - 1), std::clamp(static_cast<int>(y), 0, ground_.height() - 1));
    const GroundStyle& around = style_of(kind);
    return kind != GroundStyle::kNothing && kind != slab.ground && !GroundFields::is_paved(around) && snow_at(x, y) - SnowCover::walked_at(around) > kWhite;
}

// How often the painter lays a pebble into the earth there (often_outdoors), as far as one needs to know it
float GroundBodies::often_there(float x, float y) const {
    constexpr int kWays = 8;
    const auto is_path = [&](float at_x, float at_y) {
        const GroundStyle& style = style_of(ground_.ground(std::clamp(static_cast<int>(at_x), 0, ground_.width() - 1), std::clamp(static_cast<int>(at_y), 0, ground_.height() - 1)));
        return style.outdoors && style.sort == GroundStyle::kPath;
    };
    float path = is_path(x, y) ? 5.0f : -kFurthest * 2;
    for (float far = 2; path < 0 && far < -path; far += 3) {
        for (int way = 0; way < kWays && path < -far; way++) path = is_path(x + far * std::cos(0.785f * static_cast<float>(way)), y + far * std::sin(0.785f * static_cast<float>(way))) ? -far : path;
    }
    return often_outdoors(path, blotch_[use_->node(x, y)]);
}

// The larger pebbles that are painted there (pebble_in). From close by they would only be grey spots.
void GroundBodies::find_pebbles(int row) {
    constexpr float kSnowed = 0.10f;
    if (row == 0) blotch_ = GroundFields::find_blotch(ground_, *use_);
    for (int column = 0; column < static_cast<int>(static_cast<float>(ground_.width()) / EarthPebble::kSquare); column++) {
        const EarthPebble pebble = pebble_in(column, row, EarthPebble::kMost);
        if (pebble.wide < GroundForm::Pebble::kLeast || !style_of(ground_.ground(static_cast<int>(pebble.x), static_cast<int>(pebble.y))).outdoors) continue;
        const size_t at = node(static_cast<int>(pebble.x / static_cast<float>(cell_) + 0.5f), static_cast<int>(pebble.y / static_cast<float>(cell_) + 0.5f));
        if (nodes_[at].inside > -pebble.wide || to_border_[at] < pebble.wide || to_foot_[at] > -pebble.wide || is_covered_[at] || (!snow_.empty() && snow_[at] > kSnowed)) continue;
        if (pebble_in(column, row, often_there(pebble.x, pebble.y)).wide > 0) pebbles_.push_back({pebble.x, pebble.y, pebble.wide});
    }
}

// One that lies loose on a path, round all over. Its picture lies flat there (Planter::add_pebble), and for an eye close to it that would be a hole.
void GroundBodies::add_pebble(const GroundForm::Pebble& pebble) {
    constexpr float kDeep = 0.84f, kHigh = 0.44f, kMost = 1.8f, kStep = 0.6f, kBelowSnow = 0.3f, kDark = 0.55f, kShade = 3, kLong = 0.07f, kCornered = 0.05f, kTurn = 6.2832f;
    constexpr float kCovers = 1.2f;  // Beside the earth its picture would look out from below it.
    const int column = static_cast<int>(pebble.x / static_cast<float>(cell_) + 0.5f), row = static_cast<int>(pebble.y / static_cast<float>(cell_) + 0.5f);
    if (column < 0 || row < 0 || column >= columns_ || row >= rows_ || is_hidden_[node(column, row)] || to_foot_[node(column, row)] > 0) return;
    GroundCast& cast = made_.cast;
    // It lies as deep as the lowest place below it, so none looks out over the edge of the earth like a lid.
    float lowest = high_[node(column, row)];
    for (int i = 0; i < 8; i++) {
        const float turn = kTurn * static_cast<float>(i) / 8, to_x = (pebble.x + std::cos(turn) * pebble.wide) / static_cast<float>(cell_), to_y = (pebble.y + std::sin(turn) * pebble.wide) / static_cast<float>(cell_);
        lowest = std::min(lowest, high_[node(std::clamp(static_cast<int>(to_x + 0.5f), 0, columns_ - 1), std::clamp(static_cast<int>(to_y + 0.5f), 0, rows_ - 1))]);
    }
    const float high = std::min(kHigh * pebble.wide, kMost), lies = snow_.empty() ? std::max(lowest, 0.0f) : kBelowSnow, covers = lowest < 0 ? kCovers : 1;
    GroundCast::Stone stone{pebble.x, pebble.y, pebble.wide, pebble.wide * kDeep, lies + high, 0, 0, static_cast<uint32_t>(cast.rays.size()), 0, ground_.ground(static_cast<int>(pebble.x), static_cast<int>(pebble.y))};
    stone.is_loose = true;
    stone.count = static_cast<uint8_t>(std::clamp(static_cast<int>(kTurn * pebble.wide / (full_ ? 1.2f : 2.2f)) / 2 * 2, full_ ? 14 : 10, full_ ? 24 : 14));
    GroundCast::Rings rings;
    cast.find_ways(stone, rings);
    const auto roll = [&](int which) { return static_cast<float>(chance(static_cast<int>(std::floor(whole_x(stone.x) * 3)), static_cast<int>(std::floor(whole_y(stone.y) * 3)), kSeed + 300 + which + ground_.whole * 64)); };
    for (int i = 0; i < stone.count; i++) {
        // A little longer one way than the other, and with three blunt corners
        const float across = rings.way_x[i] / stone.wide, down = rings.way_y[i] / stone.tall, way = std::atan2(down, across);
        const float own = covers + kLong * std::cos(2 * way - roll(0) * kTurn) + kCornered * std::cos(3 * way - roll(1) * kTurn);
        cast.rays.push_back(static_cast<uint16_t>(own / std::hypot(across, down) * GroundCast::kFar));
    }
    // One that hardly looks out of the snow has snow on it.
    constexpr float kCovered = 0.45f;
    stone.is_buried = !snow_.empty() && snow_at(stone.x, stone.y) > stone.high - kCovered;
    cast.stones.push_back(stone);
    if (stone.is_buried) return;
    // It keeps some light from the earth around it, and whoever walks there steps on it.
    const int far = static_cast<int>((stone.wide + kShade) / static_cast<float>(cell_)) + 1;
    for (int at_row = std::max(row - far, 0); at_row <= std::min(row + far, rows_ - 1); at_row++) {
        for (int at_column = std::max(column - far, 0); at_column <= std::min(column + far, columns_ - 1); at_column++) {
            const size_t at = node(at_column, at_row);
            const float off = std::hypot((static_cast<float>(at_column * cell_) - stone.x) / stone.wide, (static_cast<float>(at_row * cell_) - stone.y) / stone.tall);
            open_[at] = std::min(open_[at], 1 - kDark * soft(kShade, 0, (off - 1) * stone.wide));
            if (off >= 1) continue;
            if (stepped_.empty()) stepped_.resize(nodes_.size());
            stepped_[at] = std::max(stepped_[at], kStep * high * (1 - off * off));
        }
    }
}

// Something has broken off a stone or has been washed out of the earth, and lies where no foot moves it.
void GroundBodies::add_crumb(int column, int row) {
    const auto roll = [&](int which) { return static_cast<float>(chance(column + ground_.left / Crumb::kStep, row + ground_.top / Crumb::kStep, kSeed + 100 + which + ground_.whole * 64)); };
    const float x = (static_cast<float>(column) + roll(0)) * Crumb::kStep, y = (static_cast<float>(row) + roll(1)) * Crumb::kStep;
    const int across = static_cast<int>(x / static_cast<float>(cell_) + 0.5f), down = static_cast<int>(y / static_cast<float>(cell_) + 0.5f);
    if (across >= columns_ || down >= rows_) return;
    const size_t at = node(across, down);
    const Node& here = nodes_[at];
    const float walked = use_->walked()[use_->node(x, y)], far = std::max(-to_foot_[at], 0.0f), inside = here.stone < 0 ? -kFurthest : GroundEdges::inside_of(slabs_[static_cast<size_t>(here.stone)], x, y);
    if (to_border_[at] < 1.5f || inside > -0.2f || to_foot_[at] > 0 || is_covered_[at] || is_hidden_[at] || is_timber(ground_.ground(static_cast<int>(x), static_cast<int>(y)))) return;
    if (!snow_.empty() && snow_[at] > high_[at] - 0.1f) return;
    const bool is_sand = ground_.sort(static_cast<int>(x), static_cast<int>(y)) == GroundStyle::kSand;  // The wind has covered most of them there.
    const float often = 0.10f + 0.34f * soft(4, 0.5f, -inside) + 0.50f * soft(6, 1, far) - 0.45f * walked;
    if (roll(2) > often * (is_sand ? 0.3f : 1)) return;
    const float size = roll(3), wide = (0.32f + 0.50f * size * size * size + 0.25f * soft(5, 1, far) * roll(4)) * (is_sand ? 0.65f : 1);
    // It is of the stone beside it, or of one that nobody sees any more.
    float u = x, v = y;
    if (here.stone >= 0 && roll(6) < 0.75f) {
        const Slab& slab = slabs_[static_cast<size_t>(here.stone)];
        u = slab.x + (roll(7) - 0.5f) * slab.wide, v = slab.y + (roll(8) - 0.5f) * slab.tall;
    }
    made_.cast.crumbs.push_back({static_cast<uint8_t>(column), static_cast<uint8_t>(row), static_cast<uint8_t>(std::min(wide * Crumb::kWide, 255.0f)), static_cast<int16_t>(u * Crumb::kPlace), static_cast<int16_t>(v * Crumb::kPlace)});
}

// Stones and crumbs, part by part
void GroundBodies::sort_parts() {
    GroundCast& cast = made_.cast;
    const auto of_stone = [&](const GroundCast::Stone& stone) { return cast.part_at(stone.x, stone.y); };
    const auto of_crumb = [&](const Crumb& crumb) { return cast.part_at((static_cast<float>(crumb.column) + 0.5f) * Crumb::kStep, (static_cast<float>(crumb.row) + 0.5f) * Crumb::kStep); };
    std::stable_sort(cast.stones.begin(), cast.stones.end(), [&](const auto& a, const auto& b) { return of_stone(a) < of_stone(b); });
    std::stable_sort(cast.crumbs.begin(), cast.crumbs.end(), [&](const auto& a, const auto& b) { return of_crumb(a) < of_crumb(b); });
    cast.parts.assign(static_cast<size_t>(cast.across() * cast.down()) + 1, {});
    for (const GroundCast::Stone& stone : cast.stones) cast.parts[static_cast<size_t>(of_stone(stone)) + 1].stones++;
    for (const Crumb& crumb : cast.crumbs) cast.parts[static_cast<size_t>(of_crumb(crumb)) + 1].crumbs++;
    for (size_t part = 1; part < cast.parts.size(); part++) cast.parts[part].stones += cast.parts[part - 1].stones, cast.parts[part].crumbs += cast.parts[part - 1].crumbs;
    cast.stones.shrink_to_fit(), cast.rays.shrink_to_fit(), cast.crumbs.shrink_to_fit();
}

// Where nobody treads on it something has come up: at the foot of whatever stands there, and here and there between two stones. Much of it is in a few places and
// long stretches have none.
void GroundBodies::grow(int column, int row) {
    using Sprout = GroundForm::Near::Sprout;
    const auto roll = [&](int which) { return static_cast<float>(chance(column + ground_.left / kSprout, row + ground_.top / kSprout, kSeed + 200 + which + ground_.whole * 64)); };
    const float x = (static_cast<float>(column) + roll(0)) * kSprout, y = (static_cast<float>(row) + roll(1)) * kSprout;
    const int across = static_cast<int>(x / static_cast<float>(cell_) + 0.5f), down = static_cast<int>(y / static_cast<float>(cell_) + 0.5f);
    if (across >= columns_ || down >= rows_) return;
    const size_t at = node(across, down);
    if (to_border_[at] < 1 || to_foot_[at] > -0.2f || is_covered_[at] || is_hidden_[at]) return;
    const uint8_t floor = ground_.ground(static_cast<int>(x), static_cast<int>(y));
    if (!is_body(ground_, floor) || style_of(floor).sort == GroundStyle::kSand) return;  // Snow lies on a kerb as well.
    const Node& here = nodes_[at];
    const float inside = here.stone < 0 ? -kFurthest : GroundEdges::inside_of(slabs_[static_cast<size_t>(here.stone)], x, y);
    // Its blades lean over the edge, but none comes out of a stone. Between a wall and the paving before it is little room.
    const float far = -to_foot_[at];
    if (inside > (far < 1.6f ? -0.3f : -0.9f)) return;
    const float walked = use_->walked()[use_->node(x, y)], wild = soft(0.34f, 0.68f, noise(x, y, 30, 8));
    const float at_foot = soft(4.2f, 1.2f, far) * (0.16f + 0.74f * wild), in_joint = soft(-3.8f, -1.4f, inside) * (0.02f + 0.22f * wild) * soft(0.45f, 0.10f, walked);
    float beside = 0;
    for (const GroundPlan::End& end : ground_.ends) {
        const float side = std::fabs(end.across(x, y));
        if (side > 11 && side < end.half + 5 && std::fabs(end.along(x, y)) < 24 && floor != GroundStyle::kTrodden) beside = 0.07f + 0.18f * wild;
    }
    if (roll(2) > std::max({at_foot, in_joint, beside}) * (1 - walked) - 0.10f * walked) return;
    const float which = roll(3), size = roll(4);
    const Sprout::Kind kind = at_foot > in_joint ? (which < 0.55f ? Sprout::kTuft : which < 0.72f ? Sprout::kDry : Sprout::kSmall)
                                                 : (which < 0.22f ? Sprout::kTuft : Sprout::kSmall);
    made_.near.sprouts.push_back({x, y, size, kind});
}

}  // namespace beyond
