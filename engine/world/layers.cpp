#include "world/layers.h"

#include <algorithm>
#include <cmath>

#include "draw/drawing.h"
#include "world/sprites.h"

namespace beyond {

namespace {

// Layers for single depths stay for a while when nothing lies on them any more, because most depths come again.
constexpr size_t kMostEmptyLayers = 32;

float alpha_of(uint32_t colour) { return static_cast<float>(colour >> 24) / 255.0f; }

// How far the pictures of a sprite go in one step.
float pictures_in_step(float speed, int speed_kind, double steps_per_second) {
    return speed_kind == 0 ? static_cast<float>(speed / steps_per_second) : speed;
}

template <typename Thing>
Thing* find_thing(const std::vector<std::unique_ptr<Thing>>& things, int id) {
    for (const std::unique_ptr<Thing>& thing : things) {
        if (thing->id == id) return thing.get();
    }
    return nullptr;
}

}  // namespace

// --- One layer -------------------------------------------------------------------------------------------------------

Element Layer::element_of(Instance* instance) {
    Element element;
    element.kind = Element::kInstance;
    element.instance = instance;
    return element;
}

void Layer::list(std::vector<Element>& into) const {
    for (size_t n = elements_.size(); n-- > 0;) {
        const Element& element = elements_[n];
        if (element.kind != Element::kInstance || (element.instance && element.instance->active)) into.push_back(element);
    }
}

Instance* Layer::next_woken(const Instance* last) const {
    Instance* next = nullptr;
    for (Instance* const instance : woken_) {
        if (!instance->active || (last && instance->joined <= last->joined)) continue;
        if (!next || instance->joined < next->joined) next = instance;
    }
    return next;
}

// --- Finding ---------------------------------------------------------------------------------------------------------

Layer* Layers::find(int id) const {
    for (const std::unique_ptr<Layer>& layer : layers_) {
        if (layer->id == id) return layer.get();
    }
    return nullptr;
}

Layer* Layers::find(std::string_view name) const {
    if (name.empty()) return nullptr;
    for (size_t n = order_.size(); n-- > 0;) {
        if (order_[n]->name == name) return order_[n];
    }
    return nullptr;
}

TileMapThing* Layers::find_tile_map(int id) const {
    const size_t place = static_cast<size_t>(id) - static_cast<size_t>(first_tile_map_);
    return place < tile_maps_.size() ? tile_maps_[place].get() : nullptr;
}

SequenceThing* Layers::find_sequence(int id) const { return find_thing(sequences_, id); }

TileMapThing* Layers::tile_map_of(const Layer& layer) const {
    for (const std::unique_ptr<TileMapThing>& map : tile_maps_) {
        if (map->layer == &layer) return map.get();
    }
    return nullptr;
}

// --- Making them -----------------------------------------------------------------------------------------------------

void Layers::open(const Game::Room& room) {
    order_.clear();
    layers_.clear();
    tile_maps_.clear();
    backgrounds_.clear();
    sprites_.clear();
    sequences_.clear();
    some_woken_ = false;
    first_tile_map_ = next_thing_;
    // The file has them from the nearest to the farthest.
    for (auto from = room.layers.rbegin(); from != room.layers.rend(); ++from) {
        Layer& layer = *layers_.emplace_back(std::make_unique<Layer>());
        order_.push_back(&layer);
        layer.id = from->id;
        layer.name = from->name;
        layer.depth = static_cast<float>(from->depth);
        layer.x = from->x, layer.y = from->y;
        layer.speed_x = from->speed_x, layer.speed_y = from->speed_y;
        layer.visible = from->visible;
        layer.effect_enabled = from->effect_enabled;
        if (!from->effect.empty()) layer.effect = std::make_shared<Effect>(drawing_.make_effect(from->effect, from->properties));
        next_layer_ = std::max(next_layer_, layer.id + 1);
        if (from->kind != Game::Layer::kTiles || from->tileset < 0) continue;

        static const TileSet nothing;  // as long as nothing is drawn, in tests
        const Game::Tileset& tiles = game_.tilesets[static_cast<size_t>(from->tileset)];
        const TileSet* const set = drawing_.find_tile_set(from->tileset);
        auto map = std::make_unique<TileMapThing>(drawing_.graphics, set ? *set : nothing, *from, tiles.tile_width, tiles.tile_height);
        map->id = next_thing_++;
        map->layer = &layer;
        Element element;
        element.kind = Element::kTileMap;
        element.tile_map = map.get();
        layer.elements_.push_back(element);
        tile_maps_.push_back(std::move(map));
    }
    for (auto from = room.layers.rbegin(); from != room.layers.rend(); ++from) {
        Layer& layer = *layers_[static_cast<size_t>(from - room.layers.rbegin())];
        if (from->kind == Game::Layer::kBackground) {
            const Game::Background& background = from->background;
            BackgroundThing& thing = *backgrounds_.emplace_back(std::make_unique<BackgroundThing>());
            thing.id = next_thing_++;
            thing.layer = &layer;
            thing.visible = background.visible;
            thing.sprite = background.sprite;
            thing.tile_x = background.tile_x, thing.tile_y = background.tile_y, thing.stretch = background.stretch;
            thing.colour = background.colour & 0xFFFFFF;
            thing.alpha = alpha_of(background.colour);
            thing.picture = background.first;
            thing.speed = background.speed;
            thing.speed_kind = background.speed_kind;
            Element element;
            element.kind = Element::kBackground;
            element.background = &thing;
            layer.elements_.push_back(element);
        }
        for (size_t n = from->sprites.size(); n-- > 0;) {
            const Game::LayerSprite& sprite = from->sprites[n];
            SpriteThing& thing = *sprites_.emplace_back(std::make_unique<SpriteThing>());
            thing.id = next_thing_++;
            thing.layer = &layer;
            thing.sprite = sprite.sprite;
            thing.x = static_cast<float>(sprite.x), thing.y = static_cast<float>(sprite.y);
            thing.xscale = sprite.scale_x, thing.yscale = sprite.scale_y, thing.angle = sprite.angle;
            thing.colour = sprite.colour & 0xFFFFFF;
            thing.alpha = alpha_of(sprite.colour);
            thing.picture = sprite.picture;
            thing.speed = sprite.speed;
            Element element;
            element.kind = Element::kSprite;
            element.sprite = &thing;
            layer.elements_.push_back(element);
        }
    }
}

SequenceThing& Layers::add_sequence(Layer& layer, float x, float y, int sequence) {
    SequenceThing& thing = *sequences_.emplace_back(std::make_unique<SequenceThing>());
    thing.id = next_thing_++;
    thing.layer = &layer;
    thing.sequence = sequence;
    thing.x = x, thing.y = y;
    Element element;
    element.kind = Element::kSequence;
    element.sequence = &thing;
    layer.elements_.insert(layer.elements_.begin(), element);
    for (const Element& other : layer.elements_) {
        if (other.kind == Element::kInstance && other.instance) other.instance->element++;
    }
    return thing;
}

// The layer for a single depth. It is drawn before the room's own layers of that depth.
Layer& Layers::make(float depth) {
    const auto is_farther = [](const Layer* layer, float than) { return layer->depth > than; };
    const auto place = std::lower_bound(order_.begin(), order_.end(), depth, is_farther);
    if (place != order_.end() && (*place)->for_depth_ && !((*place)->depth < depth)) return **place;
    Layer& layer = *layers_.emplace_back(std::make_unique<Layer>());
    layer.id = next_layer_++;
    layer.depth = depth;
    layer.for_depth_ = true;
    order_.insert(place, &layer);
    return layer;
}

// --- Instances -------------------------------------------------------------------------------------------------------

Layer& Layers::home_of(const Instance& instance) {
    Layer* const layer = instance.layer >= 0 ? find(instance.layer) : nullptr;
    return layer ? *layer : make(instance.depth);
}

void Layers::add(Instance& instance, Layer& layer) {
    instance.lies_on = layer.id;
    instance.element = static_cast<uint32_t>(layer.elements_.size());
    layer.elements_.push_back(Layer::element_of(&instance));
}

void Layers::put(Instance& instance, Layer& layer) {
    const bool lies = instance.lies_on >= 0;
    if (lies) take(instance);
    instance.layer = layer.id;
    instance.depth = layer.depth;
    if (lies) add(instance, layer);
}

void Layers::put(Instance& instance, float depth) {
    const bool lies = instance.lies_on >= 0;
    if (lies) take(instance);
    instance.layer = -1;
    instance.depth = depth;
    if (lies) add(instance, make(depth));
}

void Layers::take(Instance& instance) {
    if (instance.lies_on < 0) return;
    Layer* const layer = find(instance.lies_on);
    instance.lies_on = -1;
    if (!layer) return;
    std::vector<Element>& elements = layer->elements_;
    elements[instance.element].instance = nullptr;
    layer->gaps_++;
    while (!elements.empty() && elements.back().kind == Element::kInstance && !elements.back().instance) {
        elements.pop_back();
        layer->gaps_--;
    }
    if (layer->gaps_ * 2 <= elements.size()) return;
    const auto is_gap = [](const Element& element) { return element.kind == Element::kInstance && !element.instance; };
    elements.erase(std::remove_if(elements.begin(), elements.end(), is_gap), elements.end());
    layer->gaps_ = 0;
    for (size_t n = 0; n < elements.size(); n++) {
        if (elements[n].kind == Element::kInstance) elements[n].instance->element = static_cast<uint32_t>(n);
    }
}

void Layers::put_last(Instance& instance) {
    home_of(instance).woken_.push_back(&instance);
    some_woken_ = true;
}

void Layers::put_back(Instance& instance) {
    take(instance);
    add(instance, home_of(instance));
}

void Layers::forget_woken() {
    if (!some_woken_) return;
    for (const std::unique_ptr<Layer>& layer : layers_) layer->woken_.clear();
    some_woken_ = false;
}

// --- Moving on -------------------------------------------------------------------------------------------------------

void Layers::step(double steps_per_second, const SpriteTable& sprites) {
    size_t empty = 0;
    for (const std::unique_ptr<Layer>& layer : layers_) {
        layer->x += layer->speed_x;
        layer->y += layer->speed_y;
        if (layer->for_depth_ && layer->elements_.empty()) empty++;
    }
    if (empty > kMostEmptyLayers) {
        const auto is_empty = [](const Layer* layer) { return layer->for_depth_ && layer->elements_.empty(); };
        order_.erase(std::remove_if(order_.begin(), order_.end(), is_empty), order_.end());
        const auto goes = [&](const std::unique_ptr<Layer>& layer) { return is_empty(layer.get()); };
        layers_.erase(std::remove_if(layers_.begin(), layers_.end(), goes), layers_.end());
    }
    for (const std::unique_ptr<BackgroundThing>& background : backgrounds_) {
        background->picture += pictures_in_step(background->speed, background->speed_kind, steps_per_second);
    }
    for (const std::unique_ptr<SpriteThing>& thing : sprites_) {
        const SpriteFacts* const sprite = sprites.find(thing->sprite);
        if (sprite) thing->picture += thing->speed * pictures_in_step(sprite->speed, sprite->speed_kind, steps_per_second);
    }
}

void Layers::step_sequences(double steps_per_second) {
    for (const std::unique_ptr<SequenceThing>& thing : sequences_) {
        if (thing->paused || thing->finished || thing->sequence < 0) continue;
        const Game::Sequence& sequence = game_.sequences[static_cast<size_t>(thing->sequence)];
        // In 32 bits the small errors of every step add up, and the title's triangles come to lie beside GameMaker's.
        thing->time += thing->pace * (sequence.speed_kind == 0 ? sequence.speed / steps_per_second : sequence.speed);
        if (thing->time < sequence.length) continue;
        thing->time = sequence.length;
        thing->finished = true;
    }
}

}  // namespace beyond
