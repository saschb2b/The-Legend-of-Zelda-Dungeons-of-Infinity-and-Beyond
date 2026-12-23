#include "world/bodies.h"

#include <algorithm>

namespace beyond {

namespace {

bool same(const Box& a, const Box& b) { return a.left == b.left && a.top == b.top && a.right == b.right && a.bottom == b.bottom; }

}  // namespace

// --- Who there is ----------------------------------------------------------------------------------------------------

void Bodies::add(Instance& instance) {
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
    if (instance.body < 0) return;
    take_out(instance);
    known(instance).instance = nullptr;
    free_.push_back(instance.body);
    instance.body = -1;
}

void Bodies::clear() {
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
    if (instance.body < 0) return;
    end_waiting(instance);
    tree_.remove(instance.body);
}

void Bodies::change_object(Instance& instance) {
    if (instance.body < 0) return;
    const bool waits = known(instance).waits >= 0;
    end_waiting(instance);
    known(instance).object = instance.object;
    if (waits) wait(instance);
}

void Bodies::note_all_with_sprites() {
    for (const Known& known : known_) {
        if (!known.instance) continue;
        const std::vector<int>& changed = sprites_.changed;
        if (std::find(changed.begin(), changed.end(), shape_giver(*known.instance)) != changed.end()) instances_.note(*known.instance, kReshaped);
    }
    sprites_.changed.clear();
}

// --- Keeping them up to date -----------------------------------------------------------------------------------------

// Works the box out after a change. The instance stays in the list of those who have changed.
void Bodies::look_at(Instance& instance) {
    Known& known = this->known(instance);
    const bool had_shape = known.shape != nullptr;
    if (instance.changed & kReshaped) {
        const SpriteFacts* const sprite = sprites_.find_measured(shape_giver(instance));
        known.shape = sprite ? &sprite->shape : nullptr;
    }
    const Box box = known.shape ? box_of(*known.shape, instance.x, instance.y, instance.image_xscale, instance.image_yscale, instance.image_angle)
                                : Box{instance.x, instance.y, instance.x, instance.y};
    const bool is_new = had_shape != (known.shape != nullptr) || !same(box, known.box) || !tree_.holds(instance.body);
    known.box = box;
    instance.changed = kWaiting;
    if (!known.shape) take_out(instance);
    else if (is_new) wait(instance);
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
