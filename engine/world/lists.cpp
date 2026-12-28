#include "world/lists.h"

#include <algorithm>

#include "world/layers.h"
#include "world/party.h"

namespace beyond {

namespace {

// So many leave a list one by one. For more of them it is quicker to go through the list once.
constexpr size_t kFew = 4;

bool is_older(const Instance* a, const Instance* b) { return a->joined < b->joined; }

}  // namespace

Lists::Lists(const Game& game) : families_(game.objects.size()), kinship_((game.objects.size() * game.objects.size() + 63) / 64) {
    for (size_t object = 0; object < families_.size(); object++) {
        std::vector<int>& kin = families_[object].kin;
        for (int number = static_cast<int>(object); is_object(number); number = game.objects[static_cast<size_t>(number)].parent) {
            if (std::find(kin.begin(), kin.end(), number) != kin.end()) break;  // a damaged file
            kin.push_back(number);
            const size_t place = object * families_.size() + static_cast<size_t>(number);
            kinship_[place / 64] |= uint64_t{1} << (place % 64);
        }
    }
}

// --- What happens to instances ---------------------------------------------------------------------------------------

void Lists::count(const Instance& instance, int by) {
    awake_ += by;
    for (const int object : kin(instance.object)) family(object).awake += by;
}

void Lists::enter_families(Instance& instance) {
    joined_++;
    for (const int object : kin(instance.object)) family(object).entries.push_back({&instance, joined_});
}

void Lists::join(Instance& instance) {
    enter_families(instance);
    instance.joined = joined_;
    instance.places = kInRoom;
    room_.push_back(&instance);
    family(instance.object).own.push_back({&instance, joined_});
    if (instance.active) count(instance, 1);
}

void Lists::put_to_sleep(Instance& instance) {
    if (!instance.active) return;
    instance.active = false;
    count(instance, -1);
    if ((instance.places & kInRoom) && !(instance.places & kSlept)) {
        instance.places |= kSlept;
        slept_.push_back(&instance);
    }
}

// One that has only slept since the last `tidy` still has all of its places.
void Lists::wake(Instance& instance) {
    if (instance.active || instance.destroyed) return;
    instance.active = true;
    count(instance, 1);
    if (instance.places & (kInRoom | kWoken)) return;
    instance.places |= kWoken;
    woken_.push_back(&instance);
    enter_families(instance);
}

void Lists::order_slept() { std::sort(slept_.begin(), slept_.end(), is_older); }

void Lists::leave(Instance& instance) {
    if (instance.destroyed) return;
    if (instance.active) count(instance, -1);
    instance.active = false;
    instance.destroyed = true;
    left_.push_back(&instance);
}

// `with` finds it for both objects until the lists are in order again.
void Lists::change_object(Instance& instance, int object) {
    if (instance.object == object) return;
    const int before = instance.object;
    if (instance.active) count(instance, -1);
    instance.object = object;
    if (instance.active) count(instance, 1);
    if (!(instance.places & (kInRoom | kWoken))) return;
    joined_++;
    for (const int number : kin(object)) {
        if (!is_a(before, number)) family(number).entries.push_back({&instance, joined_});
    }
    changed_.push_back({&instance, before});
}

// --- Bringing them in order ------------------------------------------------------------------------------------------

void Lists::remove(std::vector<Entry>& entries, const Instance& instance) {
    const auto is_before = [](const Entry& entry, uint32_t joined) { return entry.joined < joined; };
    auto found = std::lower_bound(entries.begin(), entries.end(), instance.joined, is_before);
    if (found == entries.end() || found->instance != &instance) {
        // It got this place by another way than `join`.
        found = std::find_if(entries.begin(), entries.end(), [&](const Entry& entry) { return entry.instance == &instance; });
        if (found == entries.end()) return;
    }
    entries.erase(found);
}

void Lists::remove_marked(std::vector<Entry>& entries) {
    const auto is_leaving = [](const Entry& entry) { return (entry.instance->places & kLeaving) != 0; };
    entries.erase(std::remove_if(entries.begin(), entries.end(), is_leaving), entries.end());
}

// Takes everything in leaving_ out of the families.
void Lists::remove_leaving() {
    for (Instance* const instance : leaving_) {
        instance->places |= kLeaving;
        for (const int object : kin(instance->object)) family(object).leaving++;
    }
    for (Instance* const instance : leaving_) {
        for (const int object : kin(instance->object)) {
            Family& of = family(object);
            if (of.leaving == 0) continue;  // was seen to
            if (static_cast<size_t>(of.leaving) <= kFew) {
                remove(of.entries, *instance);
                if (object == instance->object) remove(of.own, *instance);
                of.leaving--;
                continue;
            }
            remove_marked(of.entries);
            remove_marked(of.own);
            of.leaving = 0;
        }
    }
    for (Instance* const instance : leaving_) instance->places &= static_cast<uint8_t>(~kLeaving);
}

bool Lists::tidy(Layers& layers, bool after_drawing) {
    if (slept_.empty() && woken_.empty() && left_.empty() && late_.empty() && changed_.empty()) return false;

    for (const Change& change : changed_) {
        Instance& instance = *change.instance;
        for (const int number : kin(change.object)) {
            if (!is_a(instance.object, number)) remove(family(number).entries, instance);
        }
        if (!(instance.places & kInRoom)) continue;
        remove(family(change.object).own, instance);
        remove(family(instance.object).own, instance);  // it may have changed several times
        family(instance.object).own.push_back({&instance, ++joined_});
    }
    changed_.clear();

    // First out of the families: those that left, and those that woke, whose place there was only for the meantime.
    leaving_.clear();
    for (Instance* const instance : slept_) {
        instance->places &= static_cast<uint8_t>(~kSlept);
        if (!instance->active && !instance->destroyed) leaving_.push_back(instance);
    }
    slept_.clear();
    const size_t sleepers = leaving_.size();
    for (Instance* const instance : left_) {
        if (instance->places & (kInRoom | kWoken)) leaving_.push_back(instance);
    }
    for (Instance* const instance : woken_) {
        if (!instance->destroyed) leaving_.push_back(instance);
    }
    remove_leaving();

    // Then out of the room's list. The destroyed ones of the last time go now, too.
    leaving_.resize(sleepers);
    std::sort(leaving_.begin(), leaving_.end(), is_older);
    size_t gaps = 0;
    const auto leave_room = [&](Instance* instance) {
        if (!(instance->places & kInRoom)) return;
        instance->places &= static_cast<uint8_t>(~kInRoom);
        gaps++;
    };
    for (Instance* const instance : leaving_) leave_room(instance);
    if (!after_drawing) {
        for (Instance* const instance : left_) leave_room(instance);
        for (Instance* const instance : late_) leave_room(instance);
        late_.clear();
    }
    if (gaps > 0) {
        const auto has_left = [](const Instance* instance) { return !(instance->places & kInRoom); };
        room_.erase(std::remove_if(room_.begin(), room_.end(), has_left), room_.end());
    }
    for (Instance* const instance : left_) {
        layers.take(*instance);
        if (instance->places & kInRoom) late_.push_back(instance);
    }

    // Now that nobody needs the old order, everybody gets a new place.
    if (!woken_.empty() || !left_.empty()) {
        const auto has_left = [](const Instance* instance) { return instance->active || instance->destroyed; };
        asleep_.erase(std::remove_if(asleep_.begin(), asleep_.end(), has_left), asleep_.end());
    }
    left_.clear();
    layers.forget_woken();
    std::sort(woken_.begin(), woken_.end(), is_older);
    for (Instance* const instance : woken_) {
        instance->places = 0;
        if (!instance->active) continue;
        enter_families(*instance);
        family(instance->object).own.push_back({instance, joined_});
        instance->joined = joined_;
        instance->places = kInRoom;
        room_.push_back(instance);
        layers.put_back(*instance);
    }
    woken_.clear();
    for (size_t n = 0; n < sleepers; n++) {
        leaving_[n]->joined = ++joined_;
        asleep_.push_back(leaving_[n]);
        layers.take(*leaving_[n]);
    }
    return true;
}

void Lists::clear() {
    for (Family& family : families_) {
        family.entries.clear();
        family.own.clear();
        family.awake = 0;
    }
    awake_ = 0;
    for (std::vector<Instance*>* list : {&room_, &asleep_, &slept_, &woken_, &left_, &late_}) list->clear();
    changed_.clear();
}

std::vector<Instance*> Lists::everybody() const {
    std::vector<Instance*> found;
    for (const std::vector<Instance*>* list : {&room_, &asleep_}) {
        for (Instance* const instance : *list) {
            if (!instance->destroyed) found.push_back(instance);
        }
    }
    return found;
}

// --- Questions -------------------------------------------------------------------------------------------------------

bool Lists::sees(const Instance& instance) const { return party->sees(instance); }

int Lists::count_seen(int object) const {
    int seen = 0;
    each(object, [&](Instance&) { seen++; });
    return seen;
}

Instance* Lists::first(int object) const {
    if (!is_object(object)) return nullptr;
    Instance* other = nullptr;  // of somebody else, whom one only sees while a picture is drawn. The hero of the moment goes before them
    for (const Entry& entry : families_[static_cast<size_t>(object)].entries) {
        if (entry.instance->destroyed || (party && !sees(*entry.instance))) continue;
        if (!party || !party->is_of_another(*entry.instance)) return entry.instance;
        if (!other) other = entry.instance;
    }
    return other;
}

Instance* Lists::find(int object, int n) const {
    if (n < 0 || n >= count(object)) return nullptr;
    if (object == kAll) {
        for (Instance* const instance : room_) {
            if (instance->active && (!party || sees(*instance)) && n-- == 0) return instance;
        }
        return nullptr;
    }
    for (const Entry& entry : families_[static_cast<size_t>(object)].entries) {
        if (entry.instance->active && (!party || sees(*entry.instance)) && n-- == 0) return entry.instance;
    }
    return nullptr;
}

// From the newest to the oldest. Two are the exception, they come in the order of the list. Those that slept in this very event
// and are awake again come first, the one that fell asleep last before the others.
void Lists::list(int object, std::vector<Instance*>& into) const {
    if (object == kAll) {
        for (size_t n = room_.size(); n-- > 0;) {
            if (room_[n]->active && (!party || sees(*room_[n]))) into.push_back(room_[n]);
        }
        return;
    }
    if (!is_object(object)) return;
    const std::vector<Entry>& entries = families_[static_cast<size_t>(object)].entries;
    const size_t before = into.size();
    for (size_t n = slept_.size(); n-- > 0;) {
        if (slept_[n]->active && is_a(slept_[n]->object, object) && (!party || sees(*slept_[n]))) into.push_back(slept_[n]);
    }
    for (size_t n = entries.size(); n-- > 0;) {
        if (entries[n].instance->active && !(entries[n].instance->places & kSlept) && (!party || sees(*entries[n].instance))) into.push_back(entries[n].instance);
    }
    if (into.size() != before + 2) return;
    into.resize(before);
    for (const Entry& entry : entries) {
        if (entry.instance->active && (!party || sees(*entry.instance))) into.push_back(entry.instance);
    }
}

}  // namespace beyond
