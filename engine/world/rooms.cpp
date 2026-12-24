// The beginning and the end of rooms and of the game.
#include <algorithm>

#include "world/world.h"

namespace beyond {

// --- The game --------------------------------------------------------------------------------------------------------

void World::start(const std::function<void()>& meanwhile) {
    next_id_ = std::max(next_id_, game.general.last_instance + 1);
    for (const Game::Room& from : game.rooms) {
        for (const Game::Instance& instance : from.instances) next_id_ = std::max(next_id_, instance.id + 1);
    }
    for (const int code : game.start_codes) {
        scripts.run(code);
        report_error();
        if (meanwhile) meanwhile();
    }
    go_to_room(game.general.room_order.front());
    change_room();
}

void World::stop() {
    lists.tidy(layers, false);
    run_for_all(kOtherEvent, kGameEnd);
    clean_up_all(true);
    std::vector<Instance*> left = lists.everybody();
    lists.clear();
    let_go(left);
    let_go(gone_);
    room.number = -1;
}

void World::end(int exit_code) {
    if (ended_) return;
    ended_ = true;
    exit_code_ = exit_code;
}

// --- Rooms -----------------------------------------------------------------------------------------------------------

void World::go_to_room(int number) { next_room_ = number; }

// A script of the new room can ask for another one at once.
bool World::change_room() {
    if (next_room_ < 0 || ended_) return false;
    while (next_room_ >= 0 && !ended_) {
        const int number = next_room_;
        next_room_ = -1;
        leave_room();
        open_room(number);
        lists.tidy(layers, false);
    }
    return true;
}

// Sleeping ones have things to clean up, too.
void World::clean_up_all(bool persistent_too) {
    for (Instance* const instance : lists.everybody()) {
        if (instance->destroyed || (instance->persistent && !persistent_too)) continue;
        run(*instance, code_of(instance->object, kCleanUpEvent, 0), kCleanUpEvent, 0);
    }
}

void World::leave_room() {
    clean_up_all(false);
    std::vector<Instance*> left;
    kept_.clear();
    for (Instance* const instance : lists.everybody()) {
        const Layer* const layer = layers.find(instance->layer);
        if (instance->persistent) kept_.push_back({instance, layer ? layer->name : std::string()});
        else left.push_back(instance);
    }
    lists.clear();
    bodies.clear();
    let_go(left);
    let_go(gone_);
    for (const View& view : room.views) cameras.remove(view.camera);
}

void World::open_room(int number) {
    const Game::Room& from = game.rooms[static_cast<size_t>(number)];
    room = {};
    room.number = number;
    room.width = from.width;
    room.height = from.height;
    room.background = from.background & 0xFFFFFF;
    room.draw_background = from.draw_background;
    for (size_t n = 0; n < from.views.size() && n < Room::kViews; n++) {
        const Game::View& view = from.views[n];
        View& into = room.views[n];
        into.visible = view.enabled;
        into.port_x = view.port_x, into.port_y = view.port_y;
        into.port_width = view.port_width, into.port_height = view.port_height;
        into.camera = cameras.make(static_cast<float>(view.x), static_cast<float>(view.y), static_cast<float>(view.width), static_cast<float>(view.height)).id;
        room.views_enabled = room.views_enabled || view.enabled;
    }
    layers.open(from);
    version++;

    for (const Kept& kept : kept_) {
        Instance& instance = *kept.instance;
        const Layer* const layer = layers.find(kept.layer);
        instance.layer = layer ? layer->id : -1;
        if (layer) instance.depth = layer->depth;
        instance.lies_on = -1;
        const bool sleeps = !instance.active;
        instance.active = true;
        lists.join(instance);
        bodies.add(instance);
        note(instance, kReshaped);
        layers.put_back(instance);
        if (sleeps) put_to_sleep(instance);
    }
    kept_.clear();

    // First all of them are there, then the events run.
    std::vector<std::pair<Instance*, const Game::Instance*>> made;
    for (const Game::Instance& place : from.instances) {
        if (place.object < 0 || find(place.id)) continue;  // a persistent one may still be there from the last visit
        Instance& instance = make(place.object, static_cast<float>(place.x), static_cast<float>(place.y), place.id);
        instance.image_xscale = place.scale_x;
        instance.image_yscale = place.scale_y;
        instance.image_angle = place.angle;
        instance.image_speed = place.image_speed;
        instance.image_index = place.image_index;
        instance.image_blend = place.colour & 0xFFFFFF;
        instance.image_alpha = static_cast<float>(place.colour >> 24) / 255.0f;
        lists.join(instance);
        made.emplace_back(&instance, &place);
    }
    for (const Game::Layer& layer : from.layers) {
        for (size_t n = layer.instances.size(); n-- > 0;) {
            Instance* const instance = find(layer.instances[n]);
            if (!instance || instance->lies_on >= 0) continue;
            instance->layer = layer.id;
            instance->depth = static_cast<float>(layer.depth);
            layers.put_back(*instance);
        }
    }
    const auto run_code = [&](int code, Instance& instance) {
        if (code < 0 || !instance.active) return;
        scripts.run(code, &instance, &instance);
        report_error();
    };
    for (const auto& [instance, place] : made) {
        run_code(place->pre_code, *instance);
        perform(*instance, kCreateEvent, 0);
        run_code(place->code, *instance);
    }
    if (from.code >= 0) {
        scripts.run(from.code);
        report_error();
    }
}

}  // namespace beyond
