#include "script/instance.h"

#include <algorithm>

namespace beyond {

void Instances::add(Instance& instance) {
    if (instance.listed) return;
    instance.listed = true;
    if (instance.changed != 0) changed.push_back(&instance);
    if (++used_ * 2 > table_.size()) {
        std::vector<Entry> old(table_.size() * 2);
        old.swap(table_);
        for (const Entry& entry : old) {
            if (entry.id != 0) put(*entry.instance);
        }
    }
    put(instance);
}

void Instances::put(Instance& instance) {
    size_t at = home(instance.id);
    while (table_[at].id != 0) at = (at + 1) & (table_.size() - 1);
    table_[at] = {instance.id, &instance};
}

void Instances::remove(Instance& instance) {
    if (!instance.listed) return;
    instance.listed = false;
    if (instance.changed != 0) changed.erase(std::remove(changed.begin(), changed.end(), &instance), changed.end());
    size_t gap = home(instance.id);
    while (table_[gap].instance != &instance) gap = (gap + 1) & (table_.size() - 1);
    used_--;
    // Entries behind the gap that could not take their own place move up, so that a search never ends too early.
    for (size_t at = (gap + 1) & (table_.size() - 1); table_[at].id != 0; at = (at + 1) & (table_.size() - 1)) {
        const size_t distance_home = (at - home(table_[at].id)) & (table_.size() - 1);
        const size_t distance_gap = (at - gap) & (table_.size() - 1);
        if (distance_home >= distance_gap) {
            table_[gap] = table_[at];
            gap = at;
        }
    }
    table_[gap] = {};
}

}  // namespace beyond
