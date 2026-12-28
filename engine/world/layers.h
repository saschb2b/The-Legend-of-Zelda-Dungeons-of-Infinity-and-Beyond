// The layers of the room and everything that lies on them, in the order in which it is drawn.
//
// The farthest layer (the highest depth) comes first. What lies on a layer: instances, tile maps, backgrounds, sprites and
// sequences. Each thing but the instances has a number of its own, which scripts use.
//
//     for (Layer* layer : world.layers.all()) {
//         if (!layer->visible) continue;
//         layer->visit(elements, [&](const Element& element) { … });
#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "data/game.h"
#include "draw/effects.h"
#include "draw/tiles.h"
#include "script/instance.h"
#include "script/value.h"

namespace beyond {

class Drawing;
class Layer;
class SpriteTable;

// The base of everything on a layer that is no instance.
struct LayerThing {
    int id = 0;
    Layer* layer = nullptr;
};

struct TileMapThing : LayerThing {
    TileMapThing(Graphics& graphics, const TileSet& set, const Game::Layer& from, int width, int height)
        : tile_width(width), tile_height(height), map(graphics, set, from.columns, from.rows, from.tiles) {}
    float x = 0, y = 0;                    // from the layer's position
    int tile_width, tile_height;           // in pixels
    TileMap map;                           // map.draw(layer->x + x, layer->y + y, time)
};

struct BackgroundThing : LayerThing {
    bool visible = true;
    int sprite = -1;                       // none: the view is filled with the colour
    float x = 0, y = 0;                    // from the layer's position
    bool tile_x = false, tile_y = false, stretch = false;
    uint32_t colour = 0xFFFFFF;            // 0xBBGGRR
    float alpha = 1;
    float picture = 0;                     // goes on in every step
    float speed = 0;                       // of its pictures, as in the game file
    int speed_kind = 0;                    // 0: pictures a second, 1: pictures a step
};

struct SpriteThing : LayerThing {
    int sprite = -1;
    float x = 0, y = 0;                    // from the layer's position
    float xscale = 1, yscale = 1, angle = 0;
    uint32_t colour = 0xFFFFFF;            // 0xBBGGRR
    float alpha = 1;
    float picture = 0;                     // goes on in every step
    float speed = 1;                       // of its pictures, times that of the sprite
};

struct SequenceThing : LayerThing {
    int sequence = -1;                     // number in Game::sequences
    float x = 0, y = 0;                    // from the layer's position
    float xscale = 1, yscale = 1, angle = 0;
    double time = 0;                       // where it stands, in frames of the sequence. Goes on in every step
    double pace = 1;                       // times its own speed
    bool paused = false;
    bool finished = false;                 // it stays at its end
};

struct Element {
    enum Kind { kInstance, kTileMap, kBackground, kSprite, kSequence };
    Kind kind;
    union {
        Instance* instance;                // may have been destroyed since the list was made: look at `active`
        TileMapThing* tile_map;
        BackgroundThing* background;
        SpriteThing* sprite;
        SequenceThing* sequence;
    };
};

class Layer {
public:
    int id = 0;                            // as scripts know it
    std::string name;                      // empty for one that was made for a depth
    float depth = 0;
    float x = 0, y = 0;                    // its things are drawn moved by this, its instances are not
    float speed_x = 0, speed_y = 0;        // pixels in a step
    bool visible = true;

    // Functions that run before and after it is drawn, or undefined. They run with event_type and event_number of Draw.
    Value begin_script, end_script;

    // Changes what was drawn so far. The scripts can keep it and change its settings, so it is shared. nullptr for none.
    std::shared_ptr<Effect> effect;
    bool effect_enabled = true;

    // Calls `visit` with everything on it, in the order in which it is drawn. Sleeping and destroyed instances are left out, but
    // those that `visit` destroys or sends to sleep are not. `space` belongs to the caller, so that it is not made anew each time.
    //
    // Those that have just woken up come after everything else, also if one of the others wakes them only now.
    template <typename Visit>
    void visit(std::vector<Element>& space, Visit&& visit) const {
        space.clear();
        list(space);
        for (const Element& element : space) visit(element);
        for (Instance* woken = next_woken(nullptr); woken; woken = next_woken(woken)) visit(element_of(woken));
    }

private:
    friend struct WholeState;
    friend class Layers;
    static Element element_of(Instance* instance);
    void list(std::vector<Element>& into) const;
    Instance* next_woken(const Instance* last) const;  // in the order in which they had fallen asleep

    // From the last one drawn to the first, so that a new one goes to the end. An instance that left is a gap (nullptr) until
    // there are many.
    std::vector<Element> elements_;
    size_t gaps_ = 0;
    std::vector<Instance*> woken_;         // see Layers::put_last
    bool for_depth_ = false;               // was made for a depth, and goes away when nothing lies on it
};

class Layers {
public:
    // The drawing is only needed for the pictures of the tiles. It has to be started before the first room opens.
    Layers(const Game& game, Drawing& drawing) : game_(game), drawing_(drawing) {}

    // Every layer, the farthest first.
    const std::vector<Layer*>& all() const { return order_; }
    Layer* find(int id) const;                       // nullptr if there is none
    Layer* find(std::string_view name) const;        // the nearest one with that name

    // nullptr if there is none with that number.
    TileMapThing* find_tile_map(int id) const;
    SequenceThing* find_sequence(int id) const;
    TileMapThing* tile_map_of(const Layer& layer) const;  // the first one on a layer
    // It is drawn after everything that lies on the layer now, and after the instances that come later.
    SequenceThing& add_sequence(Layer& layer, float x, float y, int sequence);

    // --- For the world -----------------------------------------------------------------------------------------------
    // Puts the layers of a room in the place of those that were there. No instance may lie on one.
    void open(const Game::Room& room);
    // Puts an instance before everything that lies on a layer, or on the one for a depth, which is made if there is none. Sets
    // its fields `layer` and `depth`, and takes it from where it was. One that sleeps lies on no layer, it only gets the fields.
    void put(Instance& instance, Layer& layer);
    void put(Instance& instance, float depth);
    void take(Instance& instance);
    // For an instance that has just woken up: until `put_back` it is drawn after everything else on its layer.
    void put_last(Instance& instance);
    // Puts an instance on the layer that its fields name, or on the one for its depth.
    void put_back(Instance& instance);
    void forget_woken();
    // One step of everything that moves by itself. The sequences have their own time for it, after the alarms.
    void step(double steps_per_second, const SpriteTable& sprites);
    void step_sequences(double steps_per_second);

private:
    friend struct WholeState;
    Layer& make(float depth);
    Layer& home_of(const Instance& instance);
    void add(Instance& instance, Layer& layer);

    const Game& game_;
    Drawing& drawing_;
    std::vector<std::unique_ptr<Layer>> layers_;
    std::vector<Layer*> order_;
    std::vector<std::unique_ptr<TileMapThing>> tile_maps_;
    std::vector<std::unique_ptr<BackgroundThing>> backgrounds_;
    std::vector<std::unique_ptr<SpriteThing>> sprites_;
    std::vector<std::unique_ptr<SequenceThing>> sequences_;
    int first_tile_map_ = 0;               // the number of the first one, the others follow
    int next_layer_ = 0;
    int next_thing_ = 0;
    bool some_woken_ = false;
};

}  // namespace beyond
