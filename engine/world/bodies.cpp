#include "world/bodies.h"

#include <algorithm>

namespace beyond {

namespace {

bool same(const Box& a, const Box& b) { return a.left == b.left && a.top == b.top && a.right == b.right && a.bottom == b.bottom; }

}  // namespace

// --- Who there is ----------------------------------------------------------------------------------------------------

void Bodies::add(Instance& instance) {
    put_back_kept();
    if (free_.empty()) {
        free_.push_back(static_cast<int>(known_.size()));
        known_.emplace_back();
    }
    instance.body = free_.back();
    free_.pop_back();
    known(instance) = {};
    known(instance).instance = &instance;
    known(instance).object = instance.object;
}

void Bodies::remove(Instance& instance) {
    put_back_kept();
    if (instance.body < 0) return;
    take_out(instance);
    known(instance).instance = nullptr;
    free_.push_back(instance.body);
    instance.body = -1;
}

void Bodies::clear() {
    put_back_kept();
    for (const Known& known : known_) {
        if (known.instance) known.instance->body = -1;
    }
    known_.clear();
    free_.clear();
    tree_.clear();
    waiting_.clear();
    std::fill(waiting_of_.begin(), waiting_of_.end(), 0);
}

void Bodies::take_out(Instance& instance) {
    put_back_kept();
    if (instance.body >= 0) leave(instance);
}

void Bodies::leave(Instance& instance) {
    end_waiting(instance);
    tree_.remove(instance.body);
}

void Bodies::change_object(Instance& instance) {
    put_back_kept();
    if (instance.body < 0) return;
    const bool waits = known(instance).waits >= 0;
    end_waiting(instance);
    known(instance).object = instance.object;
    if (waits) begin_waiting(instance);
}

void Bodies::note_all_with_sprites() {
    for (const Known& known : known_) {
        if (!known.instance) continue;
        const std::vector<int>& changed = sprites_.changed;
        if (std::find(changed.begin(), changed.end(), shape_giver(*known.instance)) != changed.end()) instances_.note(*known.instance, kReshaped);
    }
    sprites_.changed.clear();
}

// --- While a picture is drawn ----------------------------------------------------------------------------------------

void Bodies::keep() {
    if (std::exchange(is_kept_, true)) return;
    kept_.known = known_;
    kept_.tree = tree_;
    kept_.waiting = waiting_;
    kept_.waiting_of = waiting_of_;
    kept_.changed.clear();
}

// Also before somebody comes or goes in the middle of it: whatever a picture changes itself, stays. So whoever has moved until now has it before him once more to be looked at.
void Bodies::put_back_kept() {
    if (!std::exchange(is_kept_, false)) return;
    known_.swap(kept_.known);
    std::swap(tree_, kept_.tree);
    waiting_.swap(kept_.waiting);
    waiting_of_.swap(kept_.waiting_of);
    for (const auto& [instance, what] : kept_.changed) instances_.note(*instance, what);
}

// --- Keeping them up to date -----------------------------------------------------------------------------------------

const CollisionShape* Bodies::shape_of(Instance& instance) {
    if (!(instance.changed & kReshaped)) return known(instance).shape;
    const SpriteFacts* const sprite = sprites_.find_measured(shape_giver(instance));
    return sprite ? &sprite->shape : nullptr;
}

// Works the box out after a change. The instance stays in the list of those who have changed.
void Bodies::look_at(Instance& instance) {
    if (is_kept_) kept_.changed.push_back({&instance, instance.changed});
    Known& known = this->known(instance);
    const bool had_shape = known.shape != nullptr;
    known.shape = shape_of(instance);
    const Box box = box_now(instance, known.shape);
    const bool is_new = had_shape != (known.shape != nullptr) || !same(box, known.box) || !tree_.holds(instance.body);
    known.box = box;
    instance.changed = kWaiting;
    if (!known.shape) leave(instance);
    else if (is_new) begin_waiting(instance);
}

Box Bodies::box_now(const Instance& instance, const CollisionShape* shape) const {
    if (!shape) return {instance.x, instance.y, instance.x, instance.y};
    return box_of(*shape, instance.x, instance.y, instance.image_xscale, instance.image_yscale, instance.image_angle);
}

void Bodies::look_at_all() {
    // By index: measuring a sprite runs code of others.
    std::vector<Instance*>& changed = instances_.changed;
    for (size_t n = 0; n < changed.size(); n++) {
        Instance& instance = *changed[n];
        if (instance.changed & (kMoved | kReshaped)) look_at(instance);
        instance.changed = 0;
    }
    changed.clear();
}

void Bodies::wait(Instance& instance) {
    if (only_looks_) keep();
    begin_waiting(instance);
}

void Bodies::begin_waiting(Instance& instance) {
    Known& known = this->known(instance);
    if (known.waits >= 0 || !known.shape || instance.destroyed) return;
    known.waits = static_cast<int>(waiting_.size());
    waiting_.push_back(&instance);
    for (const int object : lists_.kin(known.object)) waiting_of_[static_cast<size_t>(object)]++;
}

// The last one takes its place.
void Bodies::end_waiting(Instance& instance) {
    Known& known = this->known(instance);
    if (known.waits < 0) return;
    Instance& last = *waiting_.back();
    waiting_[static_cast<size_t>(known.waits)] = &last;
    this->known(last).waits = known.waits;
    waiting_.pop_back();
    known.waits = -1;
    for (const int object : lists_.kin(known.object)) waiting_of_[static_cast<size_t>(object)]--;
}

// First those who are not in the tree yet, from the lowest depth to the highest and among equal ones from the oldest to the
// newest. Then the others, from the oldest to the newest.
void Bodies::put_in(int target, const Instance* with) {
    next_.clear();
    for (Instance* const instance : waiting_) {
        if (target == kAll || instance == with || (lists_.is_object(target) && lists_.is_a(instance->object, target))) next_.push_back(instance);
    }
    std::sort(next_.begin(), next_.end(), [&](const Instance* a, const Instance* b) {
        const bool a_is_in = tree_.holds(a->body), b_is_in = tree_.holds(b->body);
        if (a_is_in != b_is_in) return b_is_in;
        if (!a_is_in && a->depth != b->depth) return a->depth < b->depth;
        return a->id < b->id;
    });
    for (Instance* const instance : next_) put_in(*instance);
}

void Bodies::put_in(Instance& instance) {
    end_waiting(instance);
    tree_.remove(instance.body);
    tree_.insert(instance.body, known(instance).box);
}

// --- Once more -------------------------------------------------------------------------------------------------------

// Whether it does as soon as somebody asks for anything.
bool Bodies::will_wait(const Instance& instance) const {
    const Known& known = this->known(instance);
    if (known.waits >= 0) return true;
    if (!(instance.changed & (kMoved | kReshaped))) return false;
    const SpriteFacts* const sprite = sprites_.find(shape_giver(instance));
    return !same(box_now(instance, sprite ? &sprite->shape : nullptr), known.box);
}

std::vector<int32_t> Bodies::told() const {
    std::vector<int32_t> numbers;
    for (const SearchTree::Told& entry : tree_.told()) {
        numbers.insert(numbers.end(), {entry.level, entry.left, entry.top, entry.right, entry.bottom});
        const Instance* const instance = entry.number < 0 ? nullptr : known_[static_cast<size_t>(entry.number)].instance;
        if (!instance) {
            numbers.insert(numbers.end(), {-1, 0, 0});
            continue;
        }
        const auto is_older_one = [&](const Known& other) {
            const Instance* const one = other.instance;
            return one && one->object == instance->object && !one->destroyed && one->id < instance->id;
        };
        const auto older = static_cast<int32_t>(std::count_if(known_.begin(), known_.end(), is_older_one));
        numbers.insert(numbers.end(), {instance->object, older, will_wait(*instance)});
    }
    return numbers;
}

bool Bodies::put_back(const std::vector<int32_t>& told) {
    put_back_kept();
    note_sprites();
    look_at_all();
    // Everybody who can be meant, from the oldest to the newest
    std::vector<Instance*> all;
    for (const Known& known : known_) {
        if (known.instance && !known.instance->destroyed) all.push_back(known.instance);
    }
    std::sort(all.begin(), all.end(), [](const Instance* a, const Instance* b) { return a->id < b->id; });

    std::vector<SearchTree::Told> entries;
    std::vector<const Instance*> waiting;
    std::vector<int> gone;
    for (size_t at = 0; at + kNumbers <= told.size(); at += kNumbers) {
        const int32_t* const n = &told[at];
        SearchTree::Told& entry = entries.emplace_back(SearchTree::Told{n[0], -1, n[1], n[2], n[3], n[4]});
        if (entry.level != 0) continue;
        int older = 0;
        const auto is_meant = [&](const Instance* instance) { return instance->object == n[5] && older++ == n[6]; };
        const auto found = std::find_if(all.begin(), all.end(), is_meant);
        if (found != all.end() && known(**found).shape) {
            entry.number = (*found)->body;
            if (n[7]) waiting.push_back(*found);
            continue;
        }
        if (free_.empty()) {
            free_.push_back(static_cast<int>(known_.size()));
            known_.emplace_back();
        }
        entry.number = free_.back();
        free_.pop_back();
        gone.push_back(entry.number);
        known_[static_cast<size_t>(entry.number)] = {};
    }
    const bool is_right = told.size() % kNumbers == 0 && tree_.make_like(entries);
    if (!is_right) {
        tree_.clear();
        free_.insert(free_.end(), gone.begin(), gone.end());
    }
    for (Instance* const instance : all) {
        end_waiting(*instance);
        if (!tree_.holds(instance->body) || std::find(waiting.begin(), waiting.end(), instance) != waiting.end()) begin_waiting(*instance);
    }
    return is_right;
}

// --- Bodies ----------------------------------------------------------------------------------------------------------

Body Bodies::body(const Instance& instance) const {
    const Known& known = this->known(instance);
    return {known.shape,          static_cast<int>(instance.image_index), instance.x, instance.y, instance.image_xscale, instance.image_yscale,
            instance.image_angle, known.box};
}

Body Bodies::body_at(Instance& instance, float x, float y) {
    note_sprites();
    if (instance.changed & kReshaped) look_at(instance);
    Body body = this->body(instance);
    body.x = x;
    body.y = y;
    body.box = body.shape ? box_of(*body.shape, x, y, body.xscale, body.yscale, body.angle) : Box{x, y, x, y};
    return body;
}

}  // namespace beyond
