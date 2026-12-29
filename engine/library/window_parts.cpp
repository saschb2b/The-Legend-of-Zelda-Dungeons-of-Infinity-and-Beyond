#include "library/window_parts.h"

#include <algorithm>
#include <cmath>
#include <numeric>
#include <utility>

namespace beyond {

namespace {

constexpr double kAcross = 4, kDown = 3;  // the shape of the game's picture

int in_it(uint32_t heroes) {
    int count = 0;
    for (; heroes; heroes &= heroes - 1) count++;
    return count;
}

double shared(const Pane& one, const Pane& other) {
    const double across = std::min(one.right, other.right) - std::max(one.left, other.left), down = std::min(one.bottom, other.bottom) - std::max(one.top, other.top);
    return across > 0 && down > 0 ? across * down : 0;
}

// Whether they lie beside each other, or on each other. In one corner they don't meet.
bool meet(const Pane& one, const Pane& other) {
    const int across = std::min(one.right, other.right) - std::max(one.left, other.left), down = std::min(one.bottom, other.bottom) - std::max(one.top, other.top);
    return across >= 0 && down >= 0 && across + down > 0;
}

// The place of this one that is next to another one, without any size
Pane corner_to(const Pane& one, const Pane& other) {
    const int x = std::clamp((other.left + other.right) / 2, one.left, one.right), y = std::clamp((other.top + other.bottom) / 2, one.top, one.bottom);
    return {x, y, x, y};
}

bool holds(const Pane& whole, const Pane& part) { return part.left >= whole.left && part.top >= whole.top && part.right <= whole.right && part.bottom <= whole.bottom; }

// Where this one closes, or opens: its neighbours lie there afterwards (or have been there before), so in a row or a column it is the line between them. With nobody there it
// is the corner next to another one.
Pane line_in(const Pane& one, const std::vector<Pane>& neighbours, const Pane& other) {
    bool is_across = true, is_down = true, is_alone = true;
    int x = one.right, y = one.bottom;
    for (const Pane& pane : neighbours) {
        if (shared(one, pane) <= 0) continue;
        is_alone = false;
        is_down = is_down && pane.left <= one.left && pane.right >= one.right;
        is_across = is_across && pane.top <= one.top && pane.bottom >= one.bottom;
        // The one before it ends there, or the one behind it begins.
        x = pane.left <= one.left ? std::min(pane.right, one.right) : std::min(x, pane.left);
        y = pane.top <= one.top ? std::min(pane.bottom, one.bottom) : std::min(y, pane.top);
    }
    if (is_alone || is_down == is_across) return corner_to(one, other);
    return is_down ? Pane{one.left, y, one.right, y} : Pane{x, one.top, x, one.bottom};
}

// Everybody's corner in a picture for all, as a place in a window that is one wide and one high: the first two above, and the next two below (NovaPartyStatus.gml)
double away_from_corner(uint32_t heroes, const Pane& cell, const Size& window) {
    const double x = (cell.left + cell.right) / 2.0 / std::max(window.width, 1), y = (cell.top + cell.bottom) / 2.0 / std::max(window.height, 1);
    double least = 8;
    for (int hero = 0; hero < WindowParts::kMost; hero++) {
        if (!(heroes >> hero & 1)) continue;
        const double across = x - (hero % 2 ? 0.75 : 0.25), down = y - (hero / 2 ? 0.75 : 0.25);
        least = std::min(least, across * across + down * down);
    }
    return least;
}

// Divides `whole` among these, who lie at `there` somewhere else, along the lines that part them there: so they lie beside each other in the same order. A line that goes
// through `whole` stays where it is. Of two ways to do it the one that leaves them more of what they have there. Returns how much that is.
double share_out(const Pane& whole, std::vector<size_t> those, const std::vector<Pane>& there, std::vector<Pane>& shares) {
    if (those.size() < 2) {
        for (const size_t one : those) shares[one] = whole;
        return those.empty() ? 0 : shared(whole, there[those.front()]);
    }
    double most = -1;
    for (const bool is_across : {true, false}) {
        const auto begin = [&](size_t one) { return is_across ? there[one].left : there[one].top; };
        const auto end = [&](size_t one) { return is_across ? there[one].right : there[one].bottom; };
        std::stable_sort(those.begin(), those.end(), [&](size_t one, size_t other) { return begin(one) + end(one) < begin(other) + end(other); });
        for (size_t count = 1; count < those.size(); count++) {
            const auto next = those.begin() + static_cast<std::ptrdiff_t>(count);
            int line = end(those.front()), from = begin(*next);
            for (auto one = those.begin(); one != next; ++one) line = std::max(line, end(*one));
            for (auto one = next; one != those.end(); ++one) from = std::min(from, begin(*one));
            if (line > from) continue;
            Pane first = whole, rest = whole;
            const int low = is_across ? whole.left : whole.top, high = is_across ? whole.right : whole.bottom;
            const int at = line > low && line < high ? line : low + (high - low) * static_cast<int>(count) / static_cast<int>(those.size());
            (is_across ? first.right : first.bottom) = (is_across ? rest.left : rest.top) = at;
            std::vector<Pane> mine = shares;
            const double left = share_out(first, {those.begin(), next}, there, mine) + share_out(rest, {next, those.end()}, there, mine);
            if (left > most) most = left, shares = std::move(mine);
            break;
        }
    }
    if (most >= 0) return most;
    for (const size_t one : those) shares[one] = whole;  // they lie on each other there as well
    return 0;
}

}  // namespace

Pane mix(const Pane& from, const Pane& to, double part) {
    const auto at = [part](int a, int b) { return static_cast<int>(std::lround(a + (b - a) * part)); };
    return {at(from.left, to.left), at(from.top, to.top), at(from.right, to.right), at(from.bottom, to.bottom)};
}

std::vector<Pane> WindowParts::cells(const Size& window, int pictures) {
    int columns = 1, rows = 1;
    double largest = 0;
    const auto try_out = [&](int across, int down) {
        const double size = std::min(window.width / (across * kAcross), window.height / (down * kDown));
        if (size > largest * 1.001) largest = size, columns = across, rows = down;  // of two that are as good the first one
    };
    if (pictures > 2) try_out(2, 2);
    try_out(pictures, 1);
    try_out(1, pictures);
    std::vector<Pane> all;
    for (int row = 0; row < rows; row++) {
        for (int column = 0; column < columns; column++) {
            all.push_back({window.width * column / columns, window.height * row / rows, window.width * (column + 1) / columns, window.height * (row + 1) / rows});
        }
    }
    return all;
}

Placing WindowParts::placed(const Pane& part, const Pane& stage) {
    return {{part.width(), part.height()}, stage.left - part.left, stage.top - part.top, {stage.width(), stage.height()}};
}

const WindowPart* WindowParts::part_of(int hero) const {
    for (const WindowPart& part : parts_) {
        if (part.has(hero)) return &part;
    }
    return nullptr;
}

Size WindowParts::kept(const WindowPart& part) const {
    const Pane &from = part.stage_from, &to = part.stage_to;
    return from.width() < to.width() ? Size{from.width(), from.height()} : Size{to.width(), to.height()};
}

// Which cell each of these groups gets: the one that has the most of what its heroes see now. Of several that have as much the map comes last, and everybody is near his corner.
std::vector<WindowParts::Cell> WindowParts::places_for(const std::vector<uint32_t>& groups, std::vector<Pane>& left_over) const {
    const std::vector<Pane> all = cells(window_, static_cast<int>(groups.size()));
    const auto worth = [&](size_t group, size_t cell) {
        double sum = 0;
        for (const WindowPart& part : parts_) sum += in_it(part.heroes & groups[group]) * shared(now(part), all[cell]);
        return sum / std::max(static_cast<double>(all[cell].width()) * all[cell].height(), 1.0);
    };
    std::vector<size_t> order(all.size()), best;
    std::iota(order.begin(), order.end(), size_t{0});
    double most = -1, least_away = 0;
    size_t free = 0;
    do {
        double sum = 0, away = 0;
        for (size_t group = 0; group < groups.size(); group++) sum += worth(group, order[group]), away += away_from_corner(groups[group], all[order[group]], window_);
        const size_t rest = order.size() > groups.size() ? order.back() : 0;
        constexpr double kSame = 1e-3;
        const bool is_better = sum > most + kSame || (sum > most - kSame && (rest > free || (rest == free && away < least_away - kSame)));
        if (best.empty() || is_better) best = order, most = sum, free = rest, least_away = away;
    } while (std::next_permutation(order.begin(), order.end()));
    std::vector<Cell> places;
    const std::vector<Pane>* const stages = groups.size() <= stages_.size() ? &stages_[groups.size() - 1] : nullptr;
    for (size_t group = 0; group < groups.size(); group++) {
        const Pane& frame = all[best[group]];
        Pane stage = frame;
        if (stages && best[group] < stages->size()) {
            const Pane& there = (*stages)[best[group]];
            stage = {frame.left + there.left, frame.top + there.top, frame.left + there.right, frame.top + there.bottom};
        }
        places.push_back({frame, stage});
    }
    for (size_t rest = groups.size(); rest < best.size(); rest++) left_over.push_back(all[best[rest]]);
    return places;
}

// Everybody who has been together and stays so is one of them on the way.
std::vector<WindowPart> WindowParts::ways_to(const std::vector<uint32_t>& groups, const std::vector<int>& leads, const std::vector<Cell>& cells) const {
    struct Way {
        size_t part, group;
    };
    std::vector<Way> ways;
    std::vector<WindowPart> all;
    std::vector<Pane> were, will;
    for (size_t group = 0; group < groups.size(); group++) {
        for (size_t before = 0; before < parts_.size(); before++) {
            const uint32_t both = parts_[before].heroes & groups[group];
            if (!both) continue;
            WindowPart part;
            part.heroes = both;
            part.before = parts_[before].heroes, part.then = groups[group];
            for (size_t n = leads.size(); n-- > 0;) {
                if (part.has(leads[n])) part.lead = leads[n];
            }
            were.push_back(now(parts_[before]));
            will.push_back(cells[group].frame);
            part.from = were.back(), part.to = will.back();
            part.stage_from = mix(parts_[before].stage_from, parts_[before].stage_to, done_);
            part.stage_to = cells[group].stage;
            all.push_back(part);
            ways.push_back({before, group});
        }
    }
    // Those who come out of the same picture share its place at the beginning, and those who come into the same one share that at the end.
    for (const bool is_begin : {true, false}) {
        const std::vector<Pane>&here = is_begin ? were : will, &there = is_begin ? will : were;
        std::vector<Pane> shares(all.size());
        for (size_t first = 0; first < all.size(); first++) {
            const auto of = [&](size_t n) { return is_begin ? ways[n].part : ways[n].group; };
            std::vector<size_t> those, far;
            for (size_t n = 0; n < all.size(); n++) {
                if (of(n) == of(first)) (meet(here[n], there[n]) ? those : far).push_back(n);
            }
            if (std::min(those.empty() ? all.size() : those.front(), far.empty() ? all.size() : far.front()) != first) continue;  // it has had its turn with another one
            if (those.empty()) those.push_back(far.front()), far.erase(far.begin());
            share_out(here[first], those, there, shares);
            std::vector<Pane> neighbours;  // who has been there, or who is there afterwards
            if (is_begin) {
                for (const WindowPart& part : parts_) neighbours.push_back(now(part));
            } else {
                for (const Cell& cell : cells) neighbours.push_back(cell.frame);
            }
            for (const size_t n : far) {
                shares[n] = line_in(there[n], neighbours, here[n]);
                (is_begin ? all[n].stage_from : all[n].stage_to) = is_begin ? all[n].stage_to : all[n].stage_from;  // his picture stays in its place
            }
        }
        for (size_t n = 0; n < all.size(); n++) (is_begin ? all[n].from : all[n].to) = shares[n];
    }
    // Whoever grows over the place of somebody who slides away, or leaves his own to somebody who slides there, lies below with all of it. Where the map is he goes over it
    // step by step, and so he does beside somebody who gets smaller as he grows.
    const auto stays = [](const WindowPart& part) { return holds(part.to, part.from) || holds(part.from, part.to); };
    for (WindowPart& part : all) {
        if (part.from == part.to || !stays(part)) continue;
        const Pane& large = holds(part.to, part.from) ? part.to : part.from;
        const std::vector<Pane>& maps = &large == &part.to ? left_over_ : left_then_;
        double others = 0;
        for (const WindowPart& other : all) {
            if (!stays(other)) others += shared(large, &large == &part.to ? other.from : other.to);
        }
        const double mine = &large == &part.to ? shared(large, part.from) : shared(large, part.to);
        const double size = static_cast<double>(large.width()) * large.height();
        if (std::none_of(maps.begin(), maps.end(), [&](const Pane& map) { return shared(map, large) > 0; }) && mine + others >= size - 1) part.below = large;
    }
    std::stable_partition(all.begin(), all.end(), [](const WindowPart& part) { return !part.below.empty(); });
    return all;
}

// The window as a grid of all edges in it: between two fields with different pictures there is a seam.
std::vector<WindowSeam> WindowParts::seams() const {
    std::vector<int> across = {0, window_.width}, down = {0, window_.height};
    const auto add = [&](const Pane& pane) {
        for (const int x : {pane.left, pane.right}) across.push_back(std::clamp(x, 0, window_.width));
        for (const int y : {pane.top, pane.bottom}) down.push_back(std::clamp(y, 0, window_.height));
    };
    for (const WindowPart& part : parts_) add(now(part));
    for (const Pane& map : left_over_) add(map);
    for (std::vector<int>* const lines : {&across, &down}) {
        std::sort(lines->begin(), lines->end());
        lines->erase(std::unique(lines->begin(), lines->end()), lines->end());
    }
    const auto seen_at = [&](int x, int y) {  // the number of the part, or -1
        int found = -1;
        for (size_t n = 0; n < parts_.size(); n++) {
            const Pane pane = now(parts_[n]);
            if (x >= pane.left && x < pane.right && y >= pane.top && y < pane.bottom) found = static_cast<int>(n);
        }
        return found;
    };
    std::vector<WindowSeam> all;
    const auto draw = [&](int one, int other, const Pane& line) {
        if (one == other) return;
        WindowSeam seam{line, false, false};
        if (one >= 0 && other >= 0) {
            const WindowPart &a = parts_[static_cast<size_t>(one)], &b = parts_[static_cast<size_t>(other)];
            seam.begins = moves_ && a.before == b.before, seam.ends = moves_ && a.then == b.then;
        }
        for (WindowSeam& last : all) {  // goes on with the one before it
            if (last.begins != seam.begins || last.ends != seam.ends) continue;
            if (line.left == line.right && last.line.left == line.left && last.line.right == line.left && last.line.bottom == line.top) return void(last.line.bottom = line.bottom);
            if (line.top == line.bottom && last.line.top == line.top && last.line.bottom == line.top && last.line.right == line.left) return void(last.line.right = line.right);
        }
        all.push_back(seam);
    };
    for (size_t row = 0; row + 1 < down.size(); row++) {
        for (size_t column = 0; column + 1 < across.size(); column++) {
            const int left = across[column], top = down[row], right = across[column + 1], bottom = down[row + 1];
            const int here = seen_at(left, top);
            if (column + 2 < across.size()) draw(here, seen_at(right, top), {right, top, right, bottom});
            if (row + 2 < down.size()) draw(here, seen_at(left, bottom), {left, bottom, right, bottom});
        }
    }
    return all;
}

void WindowParts::fit(const Size& window, std::vector<std::vector<Pane>> stages) {
    // Everybody stays on his side, also if the window gets another shape.
    if (window_.width > 0 && window_.height > 0) {
        const auto scaled = [&](const Pane& pane) {
            return Pane{pane.left * window.width / window_.width, pane.top * window.height / window_.height, pane.right * window.width / window_.width, pane.bottom * window.height / window_.height};
        };
        for (WindowPart& part : parts_) part.from = scaled(part.from), part.to = scaled(part.to);
    }
    window_ = window;
    stages_ = std::move(stages);
    left_then_.clear();
    goals_ = places_for(groups_, left_then_);
    const int changes = changes_ + moves_;
    arrive();
    changes_ = changes;
}

// Each group is one part again.
void WindowParts::arrive() {
    parts_.clear();
    for (size_t group = 0; group < groups_.size(); group++) {
        const Cell& at = goals_[group];
        parts_.push_back({groups_[group], leads_[group], groups_[group], groups_[group], at.frame, at.frame, at.stage, at.stage, Pane()});
    }
    left_over_ = left_then_;
    done_ = 1;
    moves_ = false;
    changes_++;
}

// Each of these leaves his picture to those who stay in it, and is in that of the others who are with him now, as if he had been there all the time. So all that is on its way goes on.
void WindowParts::go_over(uint32_t over, const std::vector<uint32_t>& groups) {
    const auto part_with = [&](uint32_t heroes) { return std::find_if(parts_.begin(), parts_.end(), [heroes](const WindowPart& part) { return (part.heroes & heroes) != 0; }); };
    for (uint32_t his = 1; his < 1u << kMost; his <<= 1) {
        const auto group = std::find_if(groups.begin(), groups.end(), [his](uint32_t one) { return (one & his) != 0; });
        if (!(over & his) || group == groups.end()) continue;
        const auto out = part_with(his), in = part_with(*group & ~over);
        if (out == parts_.end() || in == parts_.end() || in == out || out->heroes == his) continue;
        const uint32_t there = in->heroes;
        const auto change = [&](uint32_t& bits) {
            bits &= ~his;
            if (bits & there) bits |= his;
        };
        out->heroes &= ~his, in->heroes |= his;
        for (WindowPart& part : parts_) change(part.before), change(part.then);
        for (uint32_t& one : groups_) change(one);
    }
    // They may come in another order now
    std::vector<size_t> were;
    for (const uint32_t group : groups) {
        const auto same = std::find(groups_.begin(), groups_.end(), group);
        if (same == groups_.end()) return;
        were.push_back(static_cast<size_t>(same - groups_.begin()));
    }
    if (were.size() != groups_.size()) return;
    std::vector<int> leads;
    std::vector<Cell> goals;
    for (const size_t one : were) leads.push_back(leads_[one]), goals.push_back(goals_[one]);
    groups_ = groups, leads_ = std::move(leads), goals_ = std::move(goals);
}

bool WindowParts::divide(const std::vector<uint32_t>& groups, const std::vector<int>& leads, uint32_t over) {
    if (over) go_over(over, groups);
    std::vector<int> mine;
    for (const uint32_t group : groups) {
        const auto lead = std::find_if(leads.begin(), leads.end(), [&](int hero) { return (group >> hero & 1) != 0; });
        mine.push_back(lead == leads.end() ? 0 : *lead);
    }
    if (groups == groups_) {
        if (mine != leads_ || over) {  // The same picture, but in the moment of somebody else
            leads_ = mine;
            for (WindowPart& part : parts_) {
                for (size_t n = leads.size(); n-- > 0;) {
                    if (part.has(leads[n])) part.lead = leads[n];
                }
            }
        }
        return false;
    }
    // Somebody who has just come is where all are who have been together until now, or where the first ones are.
    uint32_t known = 0;
    for (const WindowPart& part : parts_) known |= part.heroes;
    for (const uint32_t group : groups) {
        if (!(group & ~known)) continue;
        const auto with = std::max_element(parts_.begin(), parts_.end(), [&](const WindowPart& one, const WindowPart& other) { return in_it(one.heroes & group) < in_it(other.heroes & group); });
        with->heroes |= group & ~known;
    }
    left_then_.clear();
    goals_ = places_for(groups, left_then_);
    std::vector<WindowPart> ways = ways_to(groups, leads, goals_);
    groups_ = groups;
    leads_ = mine;
    if (std::all_of(ways.begin(), ways.end(), [&](const WindowPart& way) { return way.from == way.to && way.stage_from == way.stage_to; })) {
        arrive();
        return false;
    }
    parts_ = std::move(ways);
    for (const Pane& frame : left_then_) {
        if (std::find(left_over_.begin(), left_over_.end(), frame) == left_over_.end()) left_over_.push_back(frame);
    }
    done_ = 0;
    moves_ = true;
    changes_++;
    return true;
}

void WindowParts::go(double done) {
    if (!moves_) return;
    done_ = std::clamp(done, 0.0, 1.0);
    if (done_ >= 1) arrive();
}

void WindowParts::clear() {
    const Size window = window_;
    const int changes = changes_ + 1;
    std::vector<std::vector<Pane>> stages = std::move(stages_);
    *this = WindowParts();
    changes_ = changes;
    if (!stages.empty()) fit(window, std::move(stages));
}

bool WindowParts::ahead(int hero, WindowPart& part) const {
    std::vector<uint32_t> groups;
    const uint32_t his = 1u << hero;
    bool is_alone = true;
    for (const uint32_t group : groups_) {
        if (!(group & his) || group == his) {
            groups.push_back(group);
            continue;
        }
        is_alone = false;
        groups.push_back(group & ~his);
    }
    if (is_alone || groups.size() >= stages_.size()) return false;
    groups.push_back(his);
    std::sort(groups.begin(), groups.end(), [](uint32_t one, uint32_t other) { return (one & (~one + 1)) < (other & (~other + 1)); });
    std::vector<Pane> left_over;
    std::vector<int> leads;
    for (int one = 0; one < kMost; one++) leads.push_back(one);
    for (const WindowPart& one : ways_to(groups, leads, places_for(groups, left_over))) {
        if (one.heroes == his) part = one;
    }
    return true;
}

TiltedCamera::Sides WindowParts::most_beside(int heroes) const {
    constexpr Size kGame{static_cast<int>(TiltedCamera::kWidth), static_cast<int>(TiltedCamera::kHeight)};
    TiltedCamera::Sides most;
    for (int pictures = 1; pictures <= std::min(heroes, static_cast<int>(stages_.size())); pictures++) {
        const std::vector<Pane> all = cells(window_, pictures);
        const std::vector<Pane>& stages = stages_[static_cast<size_t>(pictures - 1)];
        for (size_t cell = 0; cell < std::min(all.size(), stages.size()); cell++) {
            most = most.with(sides_of({{all[cell].width(), all[cell].height()}, stages[cell].left, stages[cell].top, {stages[cell].width(), stages[cell].height()}}, kGame));
        }
    }
    return most;
}

}  // namespace beyond
