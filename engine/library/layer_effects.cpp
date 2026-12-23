// What changes the drawing of a whole layer: its effect, and the scripts that run before and after it.
#include <algorithm>
#include <iterator>

#include "library/draw.h"
#include "library/library.h"
#include "script/convert.h"

namespace beyond {

namespace {

// Argument 0: a layer by its name or number. nullptr if the room does not have it.
Layer* find_layer(Call& call) {
    Layers& layers = call.engine().world.layers;
    const Text* name = call[0].text();
    return name ? layers.find(name->view()) : layers.find(call.whole(0));
}

// --- Effects ---------------------------------------------------------------------------------------------------------
// For the scripts an effect is its place in Picture::effects.

Value fx_create(Call& call) {
    auto& effects = call.engine().picture.effects;
    Effect effect = drawing(call).make_effect(call.text(0));
    if (effect.shader < 0) return -1;
    effects.push_back(std::make_shared<Effect>(std::move(effect)));
    return effects.size() - 1;
}

std::shared_ptr<Effect> find_effect(Call& call, int i) {
    const auto& effects = call.engine().picture.effects;
    const int number = call.whole(i);
    return number >= 0 && static_cast<size_t>(number) < effects.size() ? effects[static_cast<size_t>(number)] : nullptr;
}

// A setting with several numbers, such as a colour, takes them as an array.
Value fx_set_parameter(Call& call) {
    const std::shared_ptr<Effect> effect = find_effect(call, 0);
    if (!effect) return {};
    float numbers[Effect::kMostNumbers];
    int count = 0;
    if (const Array* array = call[2].array()) {
        for (const Value& value : array->values) {
            double number = 0;
            if (count == Effect::kMostNumbers || !to_real(value, number)) break;
            numbers[count++] = static_cast<float>(number);
        }
    } else {
        numbers[count++] = call.single(2);
    }
    effect->set(call.text(1), numbers, count);
    return {};
}

// The layer shares the effect with the script, which goes on changing it. Without one the layer loses what it had.
Value layer_set_fx(Call& call) {
    if (Layer* layer = find_layer(call)) layer->effect = find_effect(call, 1);
    return {};
}

// --- Scripts ---------------------------------------------------------------------------------------------------------

// What cannot be called, such as -1, takes the present one away.
Value script(Call& call) { return call.scripts().function_of(call[1]) >= 0 ? call[1] : Value(); }

Value layer_script_begin(Call& call) {
    if (Layer* layer = find_layer(call)) layer->begin_script = script(call);
    return {};
}
Value layer_script_end(Call& call) {
    if (Layer* layer = find_layer(call)) layer->end_script = script(call);
    return {};
}

const Function layer_effect_functions[] = {
    {"fx_create", 1, 1, fx_create},
    {"fx_set_parameter", 3, 3, fx_set_parameter},
    {"layer_set_fx", 2, 2, layer_set_fx},
    {"layer_script_begin", 2, 2, layer_script_begin},
    {"layer_script_end", 2, 2, layer_script_end},
};

}  // namespace

void add_layer_effect_functions(Scripts& scripts) { scripts.add(layer_effect_functions); }

}  // namespace beyond
