#include "world/tree.h"

namespace beyond {

SearchTree::Cover SearchTree::join(const Cover& a, const Cover& b) {
    return {std::min(a.left, b.left), std::min(a.top, b.top), std::max(a.right, b.right), std::max(a.bottom, b.bottom)};
}

int64_t SearchTree::area(const Cover& cover) { return static_cast<int64_t>(cover.right - cover.left) * (cover.bottom - cover.top); }

// --- Nodes -----------------------------------------------------------------------------------------------------------

void SearchTree::clear() {
    nodes_.clear();
    free_.clear();
    leaves_.clear();
    root_ = make(0);
}

int SearchTree::make(int level) {
    if (free_.empty()) {
        free_.push_back(static_cast<int>(nodes_.size()));
        nodes_.emplace_back();
    }
    const int number = free_.back();
    free_.pop_back();
    node(number).above = -1;
    node(number).level = static_cast<int16_t>(level);
    node(number).count = 0;
    return number;
}

SearchTree::Cover SearchTree::cover_of(const Node& node) {
    Cover cover = node.entries[0].cover;
    for (int n = 1; n < node.count; n++) cover = join(cover, node.entries[n].cover);
    return cover;
}

// Where the cover of a node stands, in the node above it.
SearchTree::Entry& SearchTree::entry_of(int number) {
    Entry* entry = node(node(number).above).entries;
    while (entry->what != number) entry++;
    return *entry;
}

void SearchTree::put(int at, const Entry& entry) {
    Node& into = node(at);
    into.entries[into.count++] = entry;
    if (into.level > 0) {
        node(entry.what).above = at;
        return;
    }
    if (static_cast<size_t>(entry.what) >= leaves_.size()) leaves_.resize(static_cast<size_t>(entry.what) + 1, -1);
    leaves_[static_cast<size_t>(entry.what)] = at;
}

// The last entry takes the place of the one that leaves.
void SearchTree::take_out(int at, int what) {
    Node& from = node(at);
    Entry* entry = from.entries;
    while (entry->what != what) entry++;
    *entry = from.entries[--from.count];
}

// --- In --------------------------------------------------------------------------------------------------------------

// Puts an entry into a node of this level. If that one is full it becomes two, and so on upwards.
void SearchTree::enter(Entry entry, int level) {
    int at = root_;
    while (node(at).level > level) at = best_for(entry.cover, node(at));
    while (node(at).count == kMost) {
        if (at == root_) {
            root_ = make(node(at).level + 1);
            put(root_, {cover_of(node(at)), at});
        }
        const int fresh = split(at, entry);
        entry_of(at).cover = cover_of(node(at));
        entry = {cover_of(node(fresh)), fresh};
        at = node(at).above;
    }
    put(at, entry);
    for (; at != root_; at = node(at).above) entry_of(at).cover = cover_of(node(at));
}

// The one below whose cover has to grow least, among equal ones the smallest, among these the first.
int SearchTree::best_for(const Cover& cover, const Node& node) {
    int best = 0;
    int64_t least_growth = 0, least_area = 0;
    for (int n = 0; n < node.count; n++) {
        const int64_t size = area(node.entries[n].cover);
        const int64_t more = area(join(cover, node.entries[n].cover)) - size;
        if (n > 0 && (more > least_growth || (more == least_growth && size >= least_area))) continue;
        best = n;
        least_growth = more;
        least_area = size;
    }
    return node.entries[best].what;
}

// Divides what is in a full node, and one entry more, between it and a new node. Within both the order stays.
int SearchTree::split(int at, const Entry& extra) {
    const int fresh = make(node(at).level);
    Entry entries[kMost + 1];
    std::copy(node(at).entries, node(at).entries + kMost, entries);
    entries[kMost] = extra;
    int group[kMost + 1];
    divide(entries, group);
    node(at).count = 0;
    for (int n = 0; n <= kMost; n++) put(group[n] == 0 ? at : fresh, entries[n]);
    return fresh;
}

// The quadratic way of the paper: the two entries that would waste most space together begin a group each. Then always that one
// follows for which it matters most where it goes, until one group must have the rest so that it gets enough.
void SearchTree::divide(const Entry* entries, int* group) {
    constexpr int kCount = kMost + 1;
    int first = 0, second = 1;
    int64_t most_waste = 0;
    for (int a = 0; a < kCount; a++) {
        for (int b = a + 1; b < kCount; b++) {
            const int64_t waste = growth(entries[a].cover, entries[b].cover) - area(entries[b].cover);
            const bool is_first = a == 0 && b == 1;
            if (!is_first && waste <= most_waste) continue;
            most_waste = waste;
            first = a;
            second = b;
        }
    }
    std::fill(group, group + kCount, -1);
    group[first] = 0;
    group[second] = 1;
    Cover covers[2] = {entries[first].cover, entries[second].cover};
    int counts[2] = {1, 1};
    while (counts[0] + counts[1] < kCount) {
        int next = -1, better = 0;
        int64_t most = 0;
        for (int n = 0; n < kCount; n++) {
            if (group[n] >= 0) continue;
            // An entry that both like equally goes to the first group.
            const int64_t difference = growth(covers[1], entries[n].cover) - growth(covers[0], entries[n].cover);
            const int liked = difference < 0 ? 1 : 0;
            const int64_t matters = difference < 0 ? -difference : difference;
            if (next >= 0 && (matters < most || (matters == most && counts[liked] >= counts[better]))) continue;
            next = n;
            better = liked;
            most = matters;
        }
        if (counts[0] == kCount - kLeast) better = 1;
        if (counts[1] == kCount - kLeast) better = 0;
        group[next] = better;
        covers[better] = join(covers[better], entries[next].cover);
        counts[better]++;
    }
}

// --- Out -------------------------------------------------------------------------------------------------------------

// A node that is left with too little is given up, and what was in it goes in again, beginning with the highest nodes.
void SearchTree::remove(int number) {
    if (!holds(number)) return;
    int at = leaves_[static_cast<size_t>(number)];
    leaves_[static_cast<size_t>(number)] = -1;
    take_out(at, number);
    while (at != root_) {
        const int above = node(at).above;
        if (node(at).count >= kLeast) {
            entry_of(at).cover = cover_of(node(at));
        } else {
            take_out(above, at);
            given_up_.push_back(at);
        }
        at = above;
    }
    while (!given_up_.empty()) {
        const Node old = node(given_up_.back());
        free_.push_back(given_up_.back());
        given_up_.pop_back();
        for (int n = 0; n < old.count; n++) enter(old.entries[n], old.level);
    }
    while (node(root_).level > 0 && node(root_).count == 1) {
        free_.push_back(root_);
        root_ = node(root_).entries[0].what;
    }
}

// --- Once more -------------------------------------------------------------------------------------------------------

std::vector<SearchTree::Told> SearchTree::told() const {
    std::vector<Told> all;
    tell(root_, all);
    return all;
}

void SearchTree::tell(int at, std::vector<Told>& into) const {
    const Node& node = nodes_[static_cast<size_t>(at)];
    for (int n = 0; n < node.count; n++) {
        const auto& [cover, what] = node.entries[n];
        if (node.level == 0) {
            into.push_back({0, what, cover.left, cover.top, cover.right, cover.bottom});
        } else {
            into.push_back({node.level, -1, 0, 0, 0, 0});
            tell(what, into);
        }
    }
}

bool SearchTree::make_like(const std::vector<Told>& told) {
    constexpr int kHighest = 12;  // no room of the game has that many things
    clear();
    if (told.empty()) return true;
    size_t next = 0;
    const int level = told.front().level;
    const int root = level >= 0 && level <= kHighest ? make_like(told, next, level) : -1;
    if (root < 0 || next < told.size() || (level > 0 && node(root).count < kLeast)) {
        clear();
        return false;
    }
    free_.push_back(root_);
    root_ = root;
    return true;
}

// The node that begins at `next`, with everything below it, or -1
int SearchTree::make_like(const std::vector<Told>& told, size_t& next, int level) {
    const int at = make(level);
    while (next < told.size() && told[next].level == level) {
        const Told& entry = told[next++];
        if (node(at).count == kMost) return -1;
        if (level == 0) {
            if (entry.number < 0 || holds(entry.number) || entry.left > entry.right || entry.top > entry.bottom) return -1;
            put(at, {{entry.left, entry.top, entry.right, entry.bottom}, entry.number});
            continue;
        }
        const int below = make_like(told, next, level - 1);
        if (below < 0 || node(below).count < kLeast) return -1;
        put(at, {cover_of(node(below)), below});
    }
    return at;
}

}  // namespace beyond
