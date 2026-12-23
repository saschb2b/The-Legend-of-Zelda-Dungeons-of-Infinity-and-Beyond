// How instances move and look: motion_*, move_*, and GameMaker's own variables of an instance that are more than a number.
#include "library/library.h"
#include "library/world.h"

namespace beyond {

namespace {

// --- Moving ----------------------------------------------------------------------------------------------------------

Value motion_set(Call& call) {
    if (Instance* const self = call.instance()) self->motion.set(call.single(0), call.single(1));
    return {};
}
Value motion_add(Call& call) {
    if (Instance* const self = call.instance()) self->motion.add(call.single(0), call.single(1));
    return {};
}
Value move_towards_point(Call& call) {
    Instance* const self = call.instance();
    if (self) self->motion.set(single::direction(self->x, self->y, call.single(0), call.single(1)), call.single(2));
    return {};
}

// --- The sprite ------------------------------------------------------------------------------------------------------

const SpriteFacts* sprite_of(Call& call) { return call.instance() ? world(call).sprites.find(call.instance()->sprite) : nullptr; }

// Another sprite goes on with the same picture if it has that one, otherwise it begins with the first. Measured.
void write_sprite_index(Call& call) {
    Instance* const self = call.instance();
    const int sprite = call.whole(0);
    if (!self || self->sprite == sprite) return;
    self->sprite = sprite;
    const SpriteFacts* const facts = sprite_of(call);
    if (self->image_index >= static_cast<float>(facts ? facts->pictures : 0)) self->image_index = 0;
    world(call).note(*self, kReshaped);
}

Value read_image_number(Call& call) { return sprite_of(call) ? sprite_of(call)->pictures : 0; }

template <int SpriteFacts::*kLength, float InstanceFields::*kScale>
Value read_sprite_length(Call& call) {
    const SpriteFacts* const sprite = sprite_of(call);
    return sprite ? static_cast<float>(sprite->*kLength) * (call.instance()->*kScale) : 0;
}

// --- The box ---------------------------------------------------------------------------------------------------------

template <float Box::*kSide>
Value read_box(Call& call) {
    Instance* const self = call.instance();
    if (!self) return {};
    World& world = beyond::world(call);
    if (self->body >= 0) return world.bodies.box(*self).*kSide;
    // One that is gone, but a script still has it.
    const SpriteFacts* const sprite = world.sprites.find_measured(shape_giver(*self));
    if (!sprite) return Box{self->x, self->y, self->x, self->y}.*kSide;
    return box_of(sprite->shape, self->x, self->y, self->image_xscale, self->image_yscale, self->image_angle).*kSide;
}

// --- Its place among the others --------------------------------------------------------------------------------------

void write_depth(Call& call) {
    Instance* const self = call.instance();
    const float depth = call.single(0);
    if (!self || !(self->depth < depth || self->depth > depth)) return;
    if (self->destroyed) self->depth = depth;
    else world(call).layers.put(*self, depth);
}

void write_layer(Call& call) {
    Instance* const self = call.instance();
    Layer* const layer = find_layer(call, 0);
    if (self && layer && !self->destroyed) world(call).layers.put(*self, *layer);
}

Value read_instance_count(Call& call) { return world(call).lists.count(kAll); }

const Function motion_functions[] = {
    {"motion_set", 2, 2, motion_set},
    {"motion_add", 2, 2, motion_add},
    {"move_towards_point", 3, 3, move_towards_point},
};

const Variable instance_variables[] = {
    {"sprite_index", nullptr, write_sprite_index},
    {"image_number", read_image_number, nullptr},
    {"sprite_width", read_sprite_length<&SpriteFacts::width, &InstanceFields::image_xscale>, nullptr},
    {"sprite_height", read_sprite_length<&SpriteFacts::height, &InstanceFields::image_yscale>, nullptr},
    {"sprite_xoffset", read_sprite_length<&SpriteFacts::origin_x, &InstanceFields::image_xscale>, nullptr},
    {"sprite_yoffset", read_sprite_length<&SpriteFacts::origin_y, &InstanceFields::image_yscale>, nullptr},
    {"bbox_left", read_box<&Box::left>, nullptr},
    {"bbox_top", read_box<&Box::top>, nullptr},
    {"bbox_right", read_box<&Box::right>, nullptr},
    {"bbox_bottom", read_box<&Box::bottom>, nullptr},
    {"depth", nullptr, write_depth},
    {"layer", nullptr, write_layer},
    {"instance_count", read_instance_count, nullptr},
};

}  // namespace

void add_motion_functions(Scripts& scripts) {
    scripts.add(motion_functions);
    scripts.add(instance_variables);
}

}  // namespace beyond
