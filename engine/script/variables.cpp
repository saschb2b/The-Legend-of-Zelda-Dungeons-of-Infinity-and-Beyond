#include "script/variables.h"

#include "script/convert.h"

namespace beyond {

namespace {

struct PlainField {
    const char* name;
    Field field;
    size_t offset;
    bool can_write = true;
    uint8_t changed = 0;
    int length = 0;
    Thing thing = Thing::kObject;
};

// Those that are not marked as writable have effects, or need more than a new number. The world writes them with functions.
const PlainField plain_fields[] = {
    {"x", Field::kFloat, offsetof(InstanceFields, x), true, kMoved},
    {"y", Field::kFloat, offsetof(InstanceFields, y), true, kMoved},
    {"xstart", Field::kFloat, offsetof(InstanceFields, xstart)},
    {"ystart", Field::kFloat, offsetof(InstanceFields, ystart)},
    {"xprevious", Field::kFloat, offsetof(InstanceFields, xprevious)},
    {"yprevious", Field::kFloat, offsetof(InstanceFields, yprevious)},
    {"hspeed", Field::kFloat, offsetof(InstanceFields, motion.hspeed), false},
    {"vspeed", Field::kFloat, offsetof(InstanceFields, motion.vspeed), false},
    {"speed", Field::kFloat, offsetof(InstanceFields, motion.speed), false},
    {"direction", Field::kFloat, offsetof(InstanceFields, motion.direction), false},
    {"friction", Field::kFloat, offsetof(InstanceFields, friction)},
    {"gravity", Field::kFloat, offsetof(InstanceFields, gravity)},
    {"gravity_direction", Field::kFloat, offsetof(InstanceFields, gravity_direction)},
    {"image_index", Field::kFloat, offsetof(InstanceFields, image_index), true, kReshaped},
    {"image_speed", Field::kFloat, offsetof(InstanceFields, image_speed)},
    {"image_xscale", Field::kFloat, offsetof(InstanceFields, image_xscale), true, kReshaped},
    {"image_yscale", Field::kFloat, offsetof(InstanceFields, image_yscale), true, kReshaped},
    {"image_angle", Field::kFloat, offsetof(InstanceFields, image_angle), true, kReshaped},
    {"image_alpha", Field::kFloat, offsetof(InstanceFields, image_alpha)},
    {"image_blend", Field::kColour, offsetof(InstanceFields, image_blend)},
    {"depth", Field::kFloat, offsetof(InstanceFields, depth), false},
    {"visible", Field::kYesNo, offsetof(InstanceFields, visible)},
    {"solid", Field::kYesNo, offsetof(InstanceFields, solid)},
    {"persistent", Field::kYesNo, offsetof(InstanceFields, persistent)},
    {"alarm", Field::kWhole, offsetof(InstanceFields, alarm), true, 0, 12},
    {"sprite_index", Field::kReference, offsetof(InstanceFields, sprite), true, kReshaped, 0, Thing::kSprite},
    {"mask_index", Field::kReference, offsetof(InstanceFields, mask), true, kReshaped, 0, Thing::kSprite},
    {"layer", Field::kReference, offsetof(InstanceFields, layer), false, 0, 0, Thing::kLayer},
    {"object_index", Field::kReference, offsetof(InstanceFields, object), false, 0, 0, Thing::kObject},
    {"id", Field::kReference, offsetof(InstanceFields, id), false, 0, 0, Thing::kInstance},
};

// Setting one of these works out the others.
template <void (single::Motion::*kSet)(float)>
void write_motion(Call& call) {
    if (Instance* instance = call.instance()) (instance->motion.*kSet)(call.single(0));
}
const Variable motion_variables[] = {
    {"hspeed", nullptr, write_motion<&single::Motion::set_hspeed>},
    {"vspeed", nullptr, write_motion<&single::Motion::set_vspeed>},
    {"speed", nullptr, write_motion<&single::Motion::set_speed>},
    {"direction", nullptr, write_motion<&single::Motion::set_direction>},
};

}  // namespace

OwnVariables::OwnVariables(Names& names) : names_(names), variables_(1) {
    for (const PlainField& plain : plain_fields) {
        OwnVariable& variable = make(plain.name);
        variable.field = plain.field;
        variable.offset = static_cast<uint16_t>(plain.offset);
        variable.can_write = plain.can_write;
        variable.changed = plain.changed;
        variable.length = static_cast<uint16_t>(plain.length);
        variable.thing = plain.thing;
    }
    add(motion_variables, std::size(motion_variables));
}

OwnVariable& OwnVariables::make(std::string_view name) {
    const size_t number = static_cast<size_t>(names_.number(name));
    if (number >= places_.size()) places_.resize(number + 1, 0);
    if (places_[number] == 0) {
        places_[number] = static_cast<uint16_t>(variables_.size());
        variables_.emplace_back();
        variables_.back().name = names_.text(Name{static_cast<uint32_t>(number)});
    }
    return variables_[places_[number]];
}

void OwnVariables::add(const Variable* table, size_t count) {
    for (size_t i = 0; i < count; i++) {
        OwnVariable& variable = make(table[i].name);
        if (table[i].read) variable.read = table[i].read;
        if (table[i].write) variable.write = table[i].write, variable.can_write = false;
    }
}

Value read_field(const OwnVariable& variable, const InstanceFields& fields, int index) {
    const char* place = reinterpret_cast<const char*>(&fields) + variable.offset;
    switch (variable.field) {
        case Field::kFloat: return *reinterpret_cast<const float*>(place);
        case Field::kWhole: return reinterpret_cast<const int*>(place)[index];
        case Field::kYesNo: return *reinterpret_cast<const bool*>(place) ? 1 : 0;
        case Field::kColour: return *reinterpret_cast<const uint32_t*>(place);
        case Field::kReference: return Value::reference(variable.thing, *reinterpret_cast<const int*>(place));
        case Field::kNone: break;
    }
    return {};
}

void write_field(const OwnVariable& variable, Instance& instance, Instances* instances, double number, int index) {
    char* place = reinterpret_cast<char*>(static_cast<InstanceFields*>(&instance)) + variable.offset;
    switch (variable.field) {
        case Field::kFloat: *reinterpret_cast<float*>(place) = static_cast<float>(number); break;
        case Field::kWhole: reinterpret_cast<int*>(place)[index] = cut_to_int32(number); break;
        case Field::kYesNo: *reinterpret_cast<bool*>(place) = cut_to_int32(number) != 0; break;
        case Field::kColour: *reinterpret_cast<uint32_t*>(place) = static_cast<uint32_t>(cut_to_int64(number)); break;
        case Field::kReference: *reinterpret_cast<int*>(place) = cut_to_int32(number); break;
        case Field::kNone: break;
    }
    if (variable.changed != 0 && instances) instances->note(instance, variable.changed);
}

}  // namespace beyond
