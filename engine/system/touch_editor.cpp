#include "system/touch_editor.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace beyond {

namespace {

// All in units.
constexpr float kSlip = 9;         // so far a finger may go that only taps
constexpr float kBeside = 9;       // and so far beside a button it may come down
constexpr float kHandle = 44;      // so large the handle is for a finger,
constexpr float kOutside = 7;      // and so far outside of the corner its middle lies
constexpr float kDraws = 4;        // so near something is drawn to a line,
constexpr float kDrawsHome = 5;    // and to where it always lies
constexpr float kRather = 2.5f;    // so much nearer an edge has to be than a middle
constexpr float kGivesWay = 48;    // so far something goes out of the way while it gets larger
constexpr float kLeastLine = 2;    // what is left of a line between two buttons, or it is not worth drawing
constexpr float kAsAlways = 0.025f;  // of its size: so near to that of always it gets just that
constexpr size_t kRemembers = 100;

float middle_x(const TouchControls::Shape& one) { return one.x + one.width / 2; }
float middle_y(const TouchControls::Shape& one) { return one.y + one.height / 2; }

// The one on the other side of the screen.
uint32_t partner_of(uint32_t group) {
    constexpr uint32_t kPad = 1u << TouchControls::kPad, kL = 1u << TouchControls::kL, kR = 1u << TouchControls::kR;
    constexpr uint32_t kSelect = 1u << TouchControls::kSelect, kStart = 1u << TouchControls::kStart;
    constexpr std::pair<uint32_t, uint32_t> kPairs[] = {{kPad, TouchControls::kRoundOnes}, {kL, kR}, {kSelect, kStart}};
    for (const auto& [one, other] : kPairs) {
        if (group == one) return other;
        if (group == other) return one;
    }
    return 0;
}

}  // namespace

void TouchEditor::start() {
    if (mode_ == kOff) {
        screen_ = touch_.screen();
        history_.clear();
    }
    go_to(kMoves);
}

void TouchEditor::try_out() { go_to(kTries); }
void TouchEditor::stop() { go_to(kOff); }

void TouchEditor::go_to(Mode mode) {
    release_all();
    pick(-1);
    mode_ = mode;
}

void TouchEditor::release_all() {
    touch_.release_all();
    if (way_ != kRests) remember(before_);
    fingers_.clear();
    lines_.clear();
    way_ = kRests;
}

void TouchEditor::follow_window() {
    if (touch_.screen() == screen_) return;
    if (touch_.upright() != (screen_.width <= screen_.height)) {
        way_ = kRests;
        history_.clear();
    }
    release_all();
    screen_ = touch_.screen();
    pick(-1);
}

// --- Fingers ---------------------------------------------------------------------------------------------------------

bool TouchEditor::down(int64_t finger, float x, float y) {
    follow_window();
    up(finger);  // if the end of its last touch got lost
    if (fingers_.empty() && panel_.contains(x, y)) return false;
    if (mode_ != kMoves || !touch_.shown()) return touch_.down(finger, x, y);
    if (fingers_.size() >= 2) return true;
    fingers_.push_back({finger, {x, y}});
    if (fingers_.size() == 2) {
        begin(way_ == kPulls ? kPulls : kPinches);
        return true;
    }
    const int control = find(x, y);
    if (picked_ && handle().contains(x, y) && (control == TouchControls::kControls || !now()[control].contains(x, y))) {
        begin(kPulls);
        return true;
    }
    if (control == TouchControls::kControls) {
        fingers_.clear();
        pick(-1);
        return false;
    }
    was_picked_ = picked_ >> control & 1;
    if (!was_picked_) pick(control);
    begin(kPicks);
    return true;
}

bool TouchEditor::move(int64_t finger, float x, float y) {
    if (mode_ != kMoves) return touch_.move(finger, x, y);
    const auto found = std::find_if(fingers_.begin(), fingers_.end(), [&](const Finger& one) { return one.number == finger; });
    if (found == fingers_.end()) return false;
    found->at = {x, y};
    const Shift &first = fingers_.front().at, &last = fingers_.back().at;
    if (way_ == kPicks && std::hypot(first.x - from_.x, first.y - from_.y) > kSlip * unit()) {
        from_ = first;  // from here on it sticks to the finger
        way_ = kCarries;
    }
    if (way_ == kCarries) carry({first.x - from_.x, first.y - from_.y});
    const Shape box = TouchControls::around(begin_, picked_);
    if (way_ == kPulls && found == fingers_.begin()) {
        // The other corner stays where it is.
        const float wide = right_ ? box.width : -box.width, high = lower_ ? box.height : -box.height;
        const float more = ((first.x - from_.x) * wide + (first.y - from_.y) * high) / (wide * wide + high * high);
        resize(1 + more, {right_ ? box.x : box.x + box.width, lower_ ? box.y : box.y + box.height}, {});
    }
    if (way_ == kPinches) {
        const Shift middle = {(first.x + last.x) / 2, (first.y + last.y) / 2};
        resize(std::hypot(first.x - last.x, first.y - last.y) / far_, {middle_x(box), middle_y(box)}, {middle.x - middle_.x, middle.y - middle_.y});
    }
    return true;
}

bool TouchEditor::up(int64_t finger) {
    if (mode_ != kMoves) return touch_.up(finger);
    const auto found = std::find_if(fingers_.begin(), fingers_.end(), [&](const Finger& one) { return one.number == finger; });
    if (found == fingers_.end()) return false;
    const bool is_first = found == fingers_.begin();
    fingers_.erase(found);
    if (way_ == kPulls && !is_first) return true;  // that one did nothing
    lines_.clear();
    if (way_ == kPinches) {  // the other one goes on carrying it
        begin(kCarries);
        return true;
    }
    fingers_.clear();
    if (way_ == kPicks && was_picked_ && picked_ & TouchControls::kRoundOnes) {
        // A tap on one of the four that are picked together picks that one, and another tap all four again.
        const int control = find(from_.x, from_.y);
        is_single_ = !is_single_;
        pick(control);
    } else if (is_carried()) {
        choose_corner();
    }
    way_ = kRests;
    remember(before_);
    return true;
}

// The button that a finger means which comes down there, or kControls.
int TouchEditor::find(float x, float y) const {
    int found = TouchControls::kControls;
    float nearest = kBeside * unit();
    for (int i = 0; i < TouchControls::kControls; i++) {
        const float away = now()[i].away(x, y);
        if (!is_there(i) || away > nearest || (found != TouchControls::kControls && away == nearest)) continue;
        nearest = away;
        found = i;
    }
    return found;
}

void TouchEditor::pick(int control) {
    const bool is_round = control >= TouchControls::kA && control <= TouchControls::kY;
    is_single_ &= is_round;
    picked_ = control < 0 ? 0 : is_round && !is_single_ ? TouchControls::kRoundOnes : 1u << control;
    if (picked_) choose_corner();
}

// The handle lies where there is the most room for it, and rather towards the middle.
void TouchEditor::choose_corner() {
    const Shape box = around();
    const float width = static_cast<float>(screen_.width), height = static_cast<float>(screen_.height);
    const int inner_x = middle_x(box) < width / 2 ? 1 : 0, inner_y = middle_y(box) < height / 2 ? 1 : 0;
    float best = -1e9f;
    int best_right = 1, best_lower = 1;
    for (int corner = 0; corner < 4; corner++) {
        right_ = corner % 2, lower_ = corner / 2;
        const Shape there = handle();
        const float x = middle_x(there), y = middle_y(there);
        float room = 60 * unit();
        for (int i = 0; i < TouchControls::kControls; i++) {
            if (is_there(i) && !(picked_ >> i & 1)) room = std::min(room, now()[i].away(x, y));
        }
        if (!handle_is_seen()) room -= 1000 * unit();
        room += (right_ == inner_x ? 30 * unit() : 0) + (lower_ == inner_y ? 20 * unit() : 0);
        if (room > best) best = room, best_right = right_, best_lower = lower_;
    }
    right_ = best_right;
    lower_ = best_lower;
}

// Whether all of its disc lies in that part of the window that nothing hides.
bool TouchEditor::handle_is_seen() const {
    const Shape there = handle();
    const TouchControls::Edges safe = touch_.safe_part();
    const float x = middle_x(there), y = middle_y(there);
    return std::min({x - safe.left, y - safe.top, safe.right - x, safe.bottom - y}) >= kHandleRadius * unit();
}

TouchEditor::Shape TouchEditor::handle() const {
    if (!picked_) return {};
    const Shape box = around();
    const float size = kHandle * unit(), out = kOutside * unit();
    return {box.x + (right_ ? box.width + out : -out) - size / 2, box.y + (lower_ ? box.height + out : -out) - size / 2, size, size, true};
}

int TouchEditor::size() const {
    for (int i = 0; i < TouchControls::kControls; i++) {
        if (picked_ >> i & 1) return static_cast<int>(std::lround(100 * now()[i].width / touch_.usual_width(static_cast<TouchControls::Control>(i))));
    }
    return 100;
}

void TouchEditor::begin(Gesture gesture) {
    if (way_ == kRests) before_ = layout();
    way_ = gesture;
    from_ = fingers_.front().at;
    std::copy(std::begin(now()), std::end(now()), begin_);
    if (fingers_.size() < 2) return;
    const Shift& other = fingers_.back().at;
    middle_ = {(from_.x + other.x) / 2, (from_.y + other.y) / 2};
    far_ = std::max(kSlip * unit(), std::hypot(from_.x - other.x, from_.y - other.y));
}

// --- What becomes of it ----------------------------------------------------------------------------------------------

void TouchEditor::remember(const TouchLayout& before) {
    if (before == layout()) return;
    history_.push_back(before);
    if (history_.size() > kRemembers) history_.erase(history_.begin());
}

void TouchEditor::undo() {
    release_all();
    if (history_.empty()) return;
    touch_.put(touch_.upright(), history_.back());
    history_.pop_back();
    if (picked_) choose_corner();
}

void TouchEditor::reset() {
    release_all();
    const TouchLayout before = layout();
    touch_.put(touch_.upright(), {});
    remember(before);
    if (picked_) choose_corner();
}

// The D-pad goes to the right and the four round ones to the left, or back. Those that somebody has moved are as far from that side then as they were from the other one, or, if some
// of the four lie where they always do, just as far from those as before.
void TouchEditor::swap_sides() {
    release_all();
    const TouchLayout before = layout();
    TouchLayout after = before, usual, other;
    after.is_swapped = other.is_swapped = !(usual.is_swapped = before.is_swapped);
    TouchControls here = touch_, there = touch_;
    here.put(touch_.upright(), usual);
    there.put(touch_.upright(), other);
    constexpr uint32_t kThumbs[] = {1u << TouchControls::kPad, TouchControls::kRoundOnes};
    for (const uint32_t group : kThumbs) {
        const Shape box = TouchControls::around(now(), group);
        bool all = true;
        for (int i = 0; i < TouchControls::kControls; i++) all &= !(group >> i & 1) || before.places[i].is_own;
        const TouchControls::Control first = group == TouchControls::kRoundOnes ? TouchControls::kX : TouchControls::kPad;
        const float way = all ? static_cast<float>(screen_.width) - 2 * box.x - box.width : there.home(first).x - here.home(first).x;
        for (int i = 0; i < TouchControls::kControls; i++) {
            if (!(group >> i & 1) || !before.places[i].is_own) continue;
            Shape shape = now()[i];
            shape.x += way;
            after.places[i] = touch_.place_of(shape, before.places[i].wide);
        }
    }
    touch_.put(touch_.upright(), after);
    remember(before);
    if (picked_) choose_corner();
}

// What is picked goes so far from where it was, or as near to that as there is room.
void TouchEditor::carry(Shift way) {
    Match across, down;
    if (!find_home(way)) {
        Shape box = TouchControls::around(begin_, picked_);
        box.x += way.x;
        box.y += way.y;
        find_matches(box, across, down);
        way.x += across.way;
        way.y += down.way;
    }
    if (!touch_.make_room(begin_, picked_, way)) return;
    Shapes shapes;
    std::copy(std::begin(begin_), std::end(begin_), shapes);
    for (int i = 0; i < TouchControls::kControls; i++) {
        if (picked_ >> i & 1) shapes[i].x += way.x, shapes[i].y += way.y;
    }
    put(shapes, false);
    lines_.clear();
    draw_line(across);
    draw_line(down);
}

// Something that comes near to where it always lies goes there.
bool TouchEditor::find_home(Shift& way) const {
    Shift home;
    bool any = false;
    for (int i = 0; i < TouchControls::kControls; i++) {
        if (!(picked_ >> i & 1)) continue;
        const Shape& there = touch_.home(static_cast<TouchControls::Control>(i));
        const Shift to = {middle_x(there) - middle_x(begin_[i]), middle_y(there) - middle_y(begin_[i])};
        if (!std::exchange(any, true)) home = to;
        if (std::hypot(to.x - home.x, to.y - home.y) > 0.5f * unit()) return false;  // they do not lie to each other as always
    }
    if (std::hypot(home.x - way.x, home.y - way.y) > kDrawsHome * unit()) return false;
    way = home;
    return true;
}

// The others, one by one or the four round ones together.
std::vector<uint32_t> TouchEditor::others() const {
    std::vector<uint32_t> groups;
    if (!(picked_ & TouchControls::kRoundOnes)) groups.push_back(TouchControls::kRoundOnes);
    for (int i = 0; i < TouchControls::kControls; i++) {
        const bool is_alone = i > TouchControls::kY || (is_single_ && picked_ & TouchControls::kRoundOnes);
        if (is_alone && is_there(i) && !(picked_ >> i & 1)) groups.push_back(1u << i);
    }
    return groups;
}

float TouchEditor::way_to(Rule rule, const Shape& box, const Shape& other) const {
    const float width = static_cast<float>(screen_.width);
    switch (rule) {
        case kBelow: return middle_x(other) - middle_x(box);
        case kAsHigh: return middle_y(other) - middle_y(box);
        case kSameTop: return other.y - box.y;
        case kSameBottom: return other.y + other.height - box.y - box.height;
        case kOpposite: return middle_x(box) > width / 2 ? width - other.x - box.x - box.width : width - other.x - other.width - box.x;
        case kCentred: return width / 2 - middle_x(box);
        case kNone: break;
    }
    return 0;
}

// The nearest rule for each way that it can go, if that is near enough.
void TouchEditor::find_matches(const Shape& box, Match& across, Match& down) const {
    const float most = kDraws * unit();
    float least_across = most, least_down = most;
    const auto look = [&](Match& match, float& least, Rule rule, uint32_t other, float handicap = 0) {
        const float way = way_to(rule, box, TouchControls::around(now(), other)), far = std::fabs(way) + handicap * unit();
        if (std::fabs(way) >= most || far >= least) return;
        least = far;
        match = {rule, other, way};
    };
    const float middle = static_cast<float>(screen_.width) / 2;
    const uint32_t partner = partner_of(picked_);
    for (const uint32_t other : others()) {
        if (other == partner && (middle_x(TouchControls::around(now(), other)) < middle) != (middle_x(box) < middle)) look(across, least_across, kOpposite, other);
        look(across, least_across, kBelow, other);
        look(down, least_down, kAsHigh, other);
        look(down, least_down, kSameBottom, other, kRather);
        look(down, least_down, kSameTop, other, kRather);
    }
    constexpr uint32_t kWords = 1u << TouchControls::kSelect | 1u << TouchControls::kStart | 1u << TouchControls::kStatus;
    if (picked_ & kWords) look(across, least_across, kCentred, 0);
}

// If it is so in the end, after everything has made room.
void TouchEditor::draw_line(const Match& match) {
    const Shape box = around(), other = TouchControls::around(now(), match.other);
    if (match.rule == kNone || std::fabs(way_to(match.rule, box, other)) > 0.5f) return;
    const float width = static_cast<float>(screen_.width), x = middle_x(box), other_x = middle_x(other);
    const Shape &left = x < other_x ? box : other, &right = x < other_x ? other : box, &upper = box.y < other.y ? box : other, &lower = box.y < other.y ? other : box;
    const auto beside = [&](float at) { add_line({middle_x(left), at, middle_x(right), at}); };
    switch (match.rule) {
        case kBelow: add_line({other_x, upper.y + upper.height, other_x, lower.y}); break;
        case kAsHigh: add_line({left.x + left.width, middle_y(other), right.x, middle_y(other)}); break;
        case kSameTop: beside(other.y); break;
        case kSameBottom: beside(other.y + other.height); break;
        case kOpposite:
            if (std::min(box.x, width - box.x - box.width) < unit()) break;  // both lie at the very edge
            for (const Shape* one : {&box, &other}) {
                const float at = middle_y(*one);
                if (middle_x(*one) > width / 2) add_line({one->x + one->width, at, width, at});
                else add_line({0, at, one->x, at});
            }
            break;
        case kCentred: add_line({width / 2, box.y - 30 * unit(), width / 2, box.y + box.height + 30 * unit()}); break;
        case kNone: break;
    }
}

// Across or upright, and only what of it lies outside of all frames: whoever sees where a button is in line still wants to read its letter.
void TouchEditor::add_line(const Line& line) {
    const bool across = line.y == line.end_y;
    const float at = across ? line.y : line.x;
    std::vector<std::pair<float, float>> parts = {across ? std::pair(line.x, line.end_x) : std::pair(line.y, line.end_y)};
    const auto leave_out = [&](const Shape& one, float beside) {
        const float middle = across ? middle_x(one) : middle_y(one), aside = std::fabs(at - (across ? middle_y(one) : middle_x(one)));
        const float wide = (across ? one.width : one.height) / 2 + beside * unit(), high = (across ? one.height : one.width) / 2 + beside * unit();
        if (aside >= high) return;
        const float half = one.round ? std::sqrt(high * high - aside * aside) : wide;
        std::vector<std::pair<float, float>> rest;
        for (const auto& [from, till] : parts) {
            rest.push_back({from, std::min(till, middle - half)});
            rest.push_back({std::max(from, middle + half), till});
        }
        parts = rest;
        parts.erase(std::remove_if(parts.begin(), parts.end(), [&](const auto& part) { return part.second - part.first < kLeastLine * unit(); }), parts.end());
    };
    leave_out(around(), kPickedFrame);
    for (int i = 0; i < TouchControls::kControls; i++) {
        if (is_there(i) && !(picked_ >> i & 1)) leave_out(now()[i], kFrame);
    }
    for (const auto& [from, till] : parts) lines_.push_back(across ? Line{from, at, till, at} : Line{at, from, at, till});
}

// It becomes so many times as large as it was, around a point that stays, and goes so far.
void TouchEditor::resize(float scale, Shift anchor, Shift way) {
    lines_.clear();
    float least = 0, most = 1e9f;
    for (int i = 0; i < TouchControls::kControls; i++) {
        if (!(picked_ >> i & 1)) continue;
        const TouchControls::Limits& limits = touch_.limits(static_cast<TouchControls::Control>(i));
        least = std::max(least, std::min(1.0f, limits.least / begin_[i].width));
        most = std::min(most, std::max(1.0f, limits.most / begin_[i].width));
        const float always = touch_.home(static_cast<TouchControls::Control>(i)).width / begin_[i].width;
        if (std::fabs(scale / always - 1) < kAsAlways) scale = always;
    }
    scale = std::clamp(scale, least, std::max(least, most));
    Shapes shapes;
    // Whether there is room for it when it is so large, not too far from where it should be.
    const auto fits = [&](float size) {
        std::copy(std::begin(begin_), std::end(begin_), shapes);
        for (int i = 0; i < TouchControls::kControls; i++) {
            if (!(picked_ >> i & 1)) continue;
            Shape& one = shapes[i];
            const float x = anchor.x + (middle_x(one) - anchor.x) * size, y = anchor.y + (middle_y(one) - anchor.y) * size;
            one = touch_.with_width(static_cast<TouchControls::Control>(i), one.width * size);
            one.x = x - one.width / 2;
            one.y = y - one.height / 2;
        }
        Shift there = way;
        if (!touch_.make_room(shapes, picked_, there) || std::hypot(there.x - way.x, there.y - way.y) > kGivesWay * unit()) return false;
        for (int i = 0; i < TouchControls::kControls; i++) {
            if (picked_ >> i & 1) shapes[i].x += there.x, shapes[i].y += there.y;
        }
        return true;
    };
    if (!fits(scale)) {
        float small = 1, large = scale;
        for (int i = 0; i < 8; i++) (fits((small + large) / 2) ? small : large) = (small + large) / 2;
        if (!fits(small)) return;
    }
    put(shapes, true);
}

// That is the layout now. What lies where it always does, and is as large as there, belongs to nobody again.
void TouchEditor::put(const Shapes& shapes, bool resized) {
    TouchLayout after = layout();
    bool is_home = true;
    for (int i = 0; i < TouchControls::kControls; i++) {
        if (!(picked_ >> i & 1)) continue;
        const TouchControls::Control control = static_cast<TouchControls::Control>(i);
        const Shape &one = shapes[i], &home = touch_.home(control);
        // What only goes somewhere else keeps the number for its size, so that nothing gets lost on the way.
        const float wide = resized || !after.places[i].is_own ? touch_.wide_of(control, one.width) : after.places[i].wide;
        after.places[i] = touch_.place_of(one, wide);
        is_home &= std::hypot(middle_x(one) - middle_x(home), middle_y(one) - middle_y(home)) < 0.5f && std::fabs(one.width - home.width) < 0.002f * home.width;
    }
    if (is_home) {
        for (int i = 0; i < TouchControls::kControls; i++) {
            if (picked_ >> i & 1) after.places[i] = {};
        }
    }
    touch_.put(touch_.upright(), after, true);
    if (way_ != kPulls && !handle_is_seen()) choose_corner();  // carried to the edge
}

}  // namespace beyond
