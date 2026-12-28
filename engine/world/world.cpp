#include "world/world.h"

#include <algorithm>

namespace beyond {

World::World(const Game& the_game, Memory& the_memory, Scripts& the_scripts, Drawing& drawing)
    : steps_per_second(the_game.general.steps_per_second > 0 ? the_game.general.steps_per_second : 60),
      game(the_game),
      memory(the_memory),
      scripts(the_scripts),
      sprites(the_game),
      layers(the_game, drawing),
      lists(the_game),
      bodies(*this, sprites, lists),
      party(*this) {
    collect_events();
}

World::~World() {
    std::vector<Instance*> left = lists.everybody();
    let_go(left);
    let_go(gone_);
}

// --- Making instances ------------------------------------------------------------------------------------------------

Instance& World::make(int object, float x, float y, int id) {
    Instance& instance = *memory.make_instance(object).let_go();  // the world's reference, World::let_go gives it back
    const Game::Object& from = game.objects[static_cast<size_t>(object)];
    instance.id = id;
    instance.x = instance.xstart = instance.xprevious = x;
    instance.y = instance.ystart = instance.yprevious = y;
    instance.sprite = from.sprite;
    instance.mask = from.mask;
    instance.visible = from.visible;
    instance.solid = from.solid;
    instance.persistent = from.persistent;
    instance.bearer = static_cast<int8_t>(party.heir(instance, maker));
    maker = nullptr;
    add(instance);
    bodies.add(instance);
    version++;
    return instance;
}

Instance& World::create(int object, float x, float y, Layer& layer, Struct* variables) {
    Instance& instance = make(object, x, y, next_id_++);
    instance.layer = layer.id;
    instance.depth = layer.depth;
    return begin(instance, variables);
}

Instance& World::create(int object, float x, float y, float depth, Struct* variables) {
    Instance& instance = make(object, x, y, next_id_++);
    instance.depth = depth;
    return begin(instance, variables);
}

Instance& World::begin(Instance& instance, Struct* variables) {
    lists.join(instance);
    layers.put_back(instance);
    if (variables) {
        // By index: a variable that is one of GameMaker's own can have effects.
        for (size_t n = 0; n < variables->size() && !scripts.failed(); n++) {
            const Value value = variables->values[n];
            if (value.kind() != Kind::kUnset) scripts.write(instance, variables->shape->name(n), value);
        }
    }
    perform(instance, kCreateEvent, 0);
    return instance;
}

// --- What happens to them --------------------------------------------------------------------------------------------

void World::destroy(Instance& instance, bool with_destroy_event) {
    if (instance.destroyed || std::find(ending_.begin(), ending_.end(), &instance) != ending_.end()) return;
    ending_.push_back(&instance);
    if (with_destroy_event) perform(instance, kDestroyEvent, 0);
    perform(instance, kCleanUpEvent, 0);
    ending_.erase(std::find(ending_.begin(), ending_.end(), &instance));
    lists.leave(instance);
    bodies.take_out(instance);
    version++;
    gone_.push_back(&instance);
}

void World::put_to_sleep(Instance& instance) {
    if (!instance.active) return;
    lists.put_to_sleep(instance);
    version++;
}

void World::wake(Instance& instance) {
    if (instance.active || instance.destroyed) return;
    lists.wake(instance);
    if (instance.lies_on < 0) layers.put_last(instance);
    version++;
}

void World::change_object(Instance& instance, int object, bool with_events) {
    if (with_events) perform(instance, kDestroyEvent, 0);
    lists.change_object(instance, object);
    bodies.change_object(instance);
    version++;
    const Game::Object& to = game.objects[static_cast<size_t>(object)];
    instance.sprite = to.sprite;
    instance.mask = to.mask;
    instance.visible = to.visible;
    instance.solid = to.solid;
    instance.persistent = to.persistent;
    note(instance, kReshaped);
    if (with_events) perform(instance, kCreateEvent, 0);
}

// Scripts may keep one that is gone. Its variables stay as long as they do.
void World::let_go(std::vector<Instance*>& instances) {
    for (size_t n = 0; n < instances.size(); n++) {
        Instance& instance = *instances[n];
        instance.active = false;
        instance.destroyed = true;
        instance.lies_on = -1;
        bodies.remove(instance);
        remove(instance);
        count_down(slot_of(&instance));
    }
    if (!instances.empty()) version++;
    instances.clear();
}

}  // namespace beyond
