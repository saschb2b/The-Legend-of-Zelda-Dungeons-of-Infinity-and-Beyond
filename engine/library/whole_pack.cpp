// Between two steps. The same walk writes the host's game and takes it up on the guest.
#include "library/whole_values.h"

#include <unordered_set>

#include "core/zip.h"

namespace beyond {

// --- Everything ------------------------------------------------------------------------------------------------------------------
// The game that reads has to let go of its own room.
void WholeState::Packing::make_room() {
    World& world = engine.world;
    std::vector<Instance*> left = world.lists.everybody();
    world.lists.clear();
    world.bodies.clear();
    world.let_go(left);
    world.let_go(world.gone_);
    world.changed.clear();
}
void WholeState::Packing::all() {
    auto& time = engine.shared_time;
    whole(time.start, time.date, time.steps);
    if (time.start < -1 || time.start > 1000000000000000LL || time.date < -2209161600LL || time.date > 253402300799LL ||
        time.steps < 0 || time.steps > INT32_MAX) return fail("bad clock");
    std::string language = engine.texts.language();
    text(language);
    if (reads && language != engine.texts.language()) {
        // Only a language that this program already knows can select a file.
        const auto all = engine.languages.all();
        auto found = std::find_if(all.begin(), all.end(), [&](const auto& one) { return language == one.code; });
        if (found == all.end() || !engine.languages.speak(found->code)) return fail("unknown language");
        engine.drawing.use_letters(engine.files.pack(), engine.texts.language());
        engine.said.clear();
    }
    auto dice = engine.random.state();
    auto seed = engine.random.seeded_with();
    plain(seed, dice);
    if (dice.back() > 15) return fail("bad dice");
    if (reads) {
        engine.random.seed(seed);
        engine.random.put_back(dice);
    }
    const auto part = [&](uint8_t which, void (Packing::*visit)()) {
        if (!error.empty()) return;
        (this->*visit)();
        if (byte(which) != which) fail("part " + std::to_string(which) + " is not read as it was written");
    };
    part(1, &Packing::lists);
    part(2, &Packing::rest_of_world);
    part(3, &Packing::sprites);
    part(4, &Packing::layers);
    part(5, &Packing::bodies);
    part(6, &Packing::timers);
    part(7, &Packing::data);
    part(9, &Packing::statics);
    part(10, &Packing::films);
    part(11, &Packing::party);
    if (!error.empty()) return;
    Value globals(&engine.scripts.globals());
    value(globals);
    plain(engine.scripts.epsilon);
    const Into into(*this, kContents);
    for (size_t n = 0; n < things.size() && error.empty(); n++) content(*things[n]);
    if (!reads || !error.empty()) return;
    // Finish checking the copy before the world takes ownership of any instance.
    for (int n = 0; n < kStreams; n++) {
        if (at[n] != bytes.streams[n].size()) return fail(std::string("bytes left in ") + kStreamNames[n]);
    }
    validate();
    if (!error.empty()) return;
    // The world finds them by their number and holds each of them.
    for (Container* const thing : things) {
        if (thing->is_packed || thing->kind != Kind::kStruct || !static_cast<Struct*>(thing)->is_instance) continue;
        Instance& one = static_cast<Instance&>(static_cast<Struct&>(*thing));
        if (!one.listed) continue;
        one.references++;
        one.listed = false;
        engine.world.add(one);
    }
    engine.world.changed = changed;
    engine.world.version++;
}
// Every raw instance reference must outlive the reader that holds the containers.
void WholeState::Packing::validate() {
    World& world = engine.world;
    Lists& lists = world.lists;
    Bodies& bodies = world.bodies;
    std::unordered_set<int> ids;
    std::unordered_set<Instance*> live;
    for (auto* list : {&lists.room_, &lists.asleep_, &world.gone_}) {
        for (auto* i : *list) {
            if (!i || !i->listed) return fail("unlisted instance");
            if (list != &world.gone_ && i->destroyed) continue;
            if (!ids.insert(i->id).second || !live.insert(i).second) return fail("duplicate instance");
        }
    }
    for (Container* thing : things) {
        if (thing->is_packed || thing->kind != Kind::kStruct || !static_cast<Struct*>(thing)->is_instance) continue;
        auto* instance = static_cast<Instance*>(static_cast<Struct*>(thing));
        if (instance->listed && (!live.count(instance) || world.find(instance->id))) return fail("unowned instance");
    }
    for (auto* list : {&lists.room_, &lists.asleep_, &lists.left_, &lists.late_, &lists.slept_, &lists.woken_, &changed}) {
        for (auto* i : *list) if (!live.count(i)) return fail("lost instance");
    }
    for (const auto& entry : lists.changed_) {
        if (!live.count(entry.instance) || !lists.is_object(entry.object)) return fail("bad change");
    }
    for (const auto& family : lists.families_) {
        for (const auto* entries : {&family.entries, &family.own}) {
            for (const auto& entry : *entries) if (!live.count(entry.instance)) return fail("lost relative");
        }
    }
    std::unordered_set<int> layers;
    std::unordered_set<Instance*> placed;
    for (const auto& layer : world.layers.layers_) {
        if (!layers.insert(layer->id).second) return fail("duplicate layer");
        for (auto* i : layer->woken_) if (!live.count(i)) return fail("lost waking instance");
        size_t gaps = 0;
        for (size_t n = 0; n < layer->elements_.size(); n++) {
            const auto& e = layer->elements_[n];
            if (e.kind != Element::kInstance) continue;
            if (!e.instance) gaps++;
            else if (!live.count(e.instance) || e.instance->element != n || e.instance->lies_on != layer->id || !placed.insert(e.instance).second)
                return fail("lost element");
        }
        if (layer->gaps_ != gaps) return fail("bad layer gaps");
    }
    for (const auto& hero : world.party.heroes_) {
        if (hero.instance && !live.count(hero.instance)) return fail("lost hero");
    }
    for (auto* i : live) {
        if (i->lies_on >= 0 && !placed.count(i)) return fail("missing layer");
        if (i->body < 0 || static_cast<size_t>(i->body) >= bodies.known_.size() ||
            bodies.known_[static_cast<size_t>(i->body)].instance != i) return fail("missing body");
    }
    if (bodies.waiting_of_.size() != lists.objects()) return fail("bad body counts");
    std::unordered_set<int> free;
    for (int n : bodies.free_) {
        if (static_cast<size_t>(n) >= bodies.known_.size() || bodies.known_[static_cast<size_t>(n)].instance || !free.insert(n).second)
            return fail("bad free body");
    }
    for (size_t n = 0; n < bodies.known_.size(); n++) {
        const auto& body = bodies.known_[n];
        if (!body.instance) continue;
        if (!live.count(body.instance) || static_cast<size_t>(body.instance->body) != n || !lists.is_object(body.object)) return fail("bad body");
        if (body.waits != -1 && (static_cast<size_t>(body.waits) >= bodies.waiting_.size() ||
            bodies.waiting_[static_cast<size_t>(body.waits)] != body.instance)) return fail("bad waiting body");
    }
    std::vector<int> waiting(lists.objects());
    for (size_t n = 0; n < bodies.waiting_.size(); n++) {
        auto* i = bodies.waiting_[n];
        if (!live.count(i)) return fail("missing waiting body");
        const auto& body = bodies.known_[static_cast<size_t>(i->body)];
        if (body.waits != static_cast<int>(n)) return fail("duplicate waiting body");
        for (int object : lists.kin(body.object)) waiting[static_cast<size_t>(object)]++;
    }
    if (waiting != bodies.waiting_of_) return fail("wrong waiting counts");
}

void WholeState::Packing::entries(std::vector<Lists::Entry>& list) {
    const size_t size = count(list);
    if (reads) list.assign(size, {});
    for (Lists::Entry& entry : list) {
        instance(entry.instance);
        if (!entry.instance) return fail("empty family member");
        whole(entry.joined);
    }
}
void WholeState::Packing::lists() {
    Lists& lists = engine.world.lists;
    for (auto* list : {&lists.room_, &lists.asleep_, &lists.slept_, &lists.woken_, &lists.left_, &lists.late_, &engine.world.gone_}) instances(*list);
    changed = engine.world.changed;
    instances(changed);
    whole(lists.awake_, lists.joined_);
    for (Lists::Family& family : lists.families_) {
        whole(family.awake);
        entries(family.entries);
        entries(family.own);
    }
    const size_t size = count(lists.changed_);
    if (reads) lists.changed_.assign(size, {});
    for (Lists::Change& one : lists.changed_) instance(one.instance), whole(one.object);
}
void WholeState::Packing::rest_of_world() {
    World& world = engine.world;
    Room& room = world.room;
    plain(room.number, room.width, room.height, room.background, room.draw_background, room.views_enabled, room.current_view, room.drawn);
    if (static_cast<size_t>(room.number) >= engine.game.rooms.size() || room.current_view < 0 || room.current_view >= Room::kViews) return fail("bad room");
    for (auto& view : room.views) plain(view.visible, view.port_x, view.port_y, view.port_width, view.port_height, view.camera);
    whole(world.next_id_, world.next_room_, world.steps_taken, world.exit_code_);
    plain(world.steps_per_second, world.ended_);
    if (world.steps_per_second != 60 || world.ended_ || world.next_room_ != -1 || world.next_id_ < kFirstInstance ||
        world.next_id_ > 1000000000 || world.steps_taken < 0 || world.steps_taken > INT32_MAX) return fail("bad step");
    int voice = engine.mixer.next_voice();
    whole(voice);
    if (voice < Mixer::kFirstVoice || voice > 2000000000) return fail("bad voice");
    if (reads) engine.mixer.begin_voices_at(voice);
    auto& cameras = world.cameras.cameras_;
    const size_t size = count(cameras, 1024);
    if (reads) cameras.clear(), cameras.resize(size);
    for (auto& camera : cameras) {
        if (byte(camera != nullptr) == 0) continue;
        if (reads) camera = std::make_unique<Camera>();
        plain(camera->id, camera->x, camera->y, camera->width, camera->height, camera->angle);
    }
}
void WholeState::Packing::facts(SpriteFacts& of) {
    plain(of.exists, of.measured);
    whole(of.width, of.height, of.origin_x, of.origin_y, of.pictures, of.speed_kind);
    plain(of.speed);
    CollisionShape& shape = of.shape;
    whole(shape.left, shape.top, shape.right, shape.bottom, shape.origin_x, shape.origin_y);
    plain(shape.sliced);
    whole(shape.width, shape.height, shape.border_left, shape.border_top, shape.border_right, shape.border_bottom, shape.mask_count);
    row(of.masks);
    if (!reads) return;
    if (of.width < 0 || of.width > 16384 || of.height < 0 || of.height > 16384 || of.pictures < 0 || of.pictures > 16384 ||
        shape.mask_count < 0 || shape.mask_count > 16384) return fail("bad sprite");
    if (!of.masks.empty()) {
        const int64_t w = int64_t{shape.right} - shape.left + 1, h = int64_t{shape.bottom} - shape.top + 1;
        if (w <= 0 || w > 16384 || h <= 0 || h > 16384 || (w + 7) / 8 * h * shape.mask_count > static_cast<int64_t>(of.masks.size()))
            return fail("short sprite mask");
        shape.masks = of.masks.data();
    } else if (shape.mask_count != 0) return fail("missing sprite mask");
    else shape.masks = nullptr;
}
// Those that scripts have made, and those of the game file whose origin or speed they have changed.
void WholeState::Packing::sprites() {
    auto& all = engine.world.sprites.sprites_;
    const auto& from = engine.game.sprites;
    size_t size = all.size();
    whole(size);
    if (size < from.size() || size > from.size() + 16384) return fail("too many sprites");
    if (reads) all.resize(size);
    std::vector<int> others;
    for (size_t n = 0; n < size && !reads; n++) {
        const SpriteFacts& s = all[n];
        if (n >= from.size() || !s.exists || !s.masks.empty() || s.width != from[n].width || s.height != from[n].height || s.origin_x != from[n].origin_x ||
            s.origin_y != from[n].origin_y || s.speed != from[n].speed || s.speed_kind != from[n].speed_kind) {
            if (!s.measured) engine.world.sprites.find_measured(static_cast<int>(n));
            others.push_back(static_cast<int>(n));
        }
    }
    row(others);
    for (const int n : others) {
        if (static_cast<size_t>(n) >= size) return fail("unknown sprite");
        facts(all[static_cast<size_t>(n)]);
    }
    row(engine.world.sprites.changed);
    pictures();
}
// The pictures of those that scripts have made. The next one that they make has the same number on both sides.
void WholeState::Packing::pictures() {
    Drawing& drawing = engine.drawing;
    const size_t first = engine.game.sprites.size();
    size_t size = drawing.sprites_.size();
    whole(size);
    if (size < first || size > first + 16384) return fail("too many pictures");
    if (reads) {
        for (size_t n = first; n < drawing.sprites_.size(); n++) drawing.remove_sprite(static_cast<int>(n));
        drawing.sprites_.resize(first);
    }
    for (size_t n = first; n < size; n++) {
        const Drawing::Sprite* const one = reads ? nullptr : drawing.find_sprite(static_cast<int>(n));
        int count = one ? static_cast<int>(one->pictures.size()) : 0;
        whole(count);
        if (count == 0) {
            if (reads) drawing.sprites_.push_back({});
            continue;
        }
        int width = one ? one->width : 0, height = one ? one->height : 0, origin_x = one ? one->origin_x : 0, origin_y = one ? one->origin_y : 0;
        whole(width, height, origin_x, origin_y);
        if (width <= 0 || height <= 0 || count < 0 || count > 16384 || width > 16384 / count || height > 16384 ||
            int64_t{width} * height * count * 4 > static_cast<int64_t>(bytes_left)) return fail("bad picture");
        const Into into(*this, kPixels);
        Pixels strip{width * count, height, std::vector<uint8_t>(static_cast<size_t>(width) * static_cast<size_t>(count) * static_cast<size_t>(height) * 4)};
        for (int each = 0; each < count; each++) {
            Pixels picture{width, height, std::vector<uint8_t>(static_cast<size_t>(width) * static_cast<size_t>(height) * 4)};
            if (!reads) drawing.read_picture(static_cast<int>(n), each, picture);
            block(picture.rgba.data(), picture.rgba.size());
            for (int y = 0; y < height && reads; y++) {
                std::memcpy(strip.rgba.data() + (static_cast<size_t>(y) * static_cast<size_t>(width * count) + static_cast<size_t>(width * each)) * 4,
                            picture.rgba.data() + static_cast<size_t>(y) * static_cast<size_t>(width) * 4, static_cast<size_t>(width) * 4);
            }
        }
        if (reads && drawing.add_sprite(strip, count, origin_x, origin_y) != static_cast<int>(n)) fail("a sprite has another number");
    }
}
void WholeState::Packing::layer(Layer*& one) {  // by its place
    auto& all = engine.world.layers.layers_;
    uint64_t place = 0;
    while (!reads && one && place < all.size() && all[static_cast<size_t>(place)].get() != one) place++;
    if (!reads && !one) place = all.size();
    number(place);
    if (reads) {
        one = place < all.size() ? all[static_cast<size_t>(place)].get() : nullptr;
        if (!one) fail("missing layer or element");
    }
}
template <typename Thing>
void WholeState::Packing::things_of(std::vector<std::unique_ptr<Thing>>& all) {
    const size_t size = count(all);
    if (reads) all.clear(), all.resize(size);
    for (auto& one : all) {
        if (reads) one = std::make_unique<Thing>();
        plain(one->id, one->x, one->y);
        layer(one->layer);
        if (!one->layer) return fail("no layer");
        if constexpr (std::is_same_v<Thing, BackgroundThing>) {
            plain(one->visible, one->sprite, one->tile_x, one->tile_y, one->stretch, one->colour, one->alpha, one->picture, one->speed, one->speed_kind);
        } else if constexpr (std::is_same_v<Thing, SpriteThing>) {
            plain(one->sprite, one->xscale, one->yscale, one->angle, one->colour, one->alpha, one->picture, one->speed);
        } else {
            plain(one->sequence, one->xscale, one->yscale, one->angle, one->time, one->pace, one->paused, one->finished);
            if (static_cast<size_t>(one->sequence) >= engine.game.sequences.size()) return fail("unknown sequence");
        }
    }
}
template <typename Thing>
void WholeState::Packing::element(std::vector<std::unique_ptr<Thing>>& all, Thing*& one) {
    uint64_t place = 0;
    while (!reads && place < all.size() && all[static_cast<size_t>(place)].get() != one) place++;
    number(place);
    if (reads) {
        one = place < all.size() ? all[static_cast<size_t>(place)].get() : nullptr;
        if (!one) fail("missing layer or element");
    }
}
void WholeState::Packing::layers() {
    Layers& layers = engine.world.layers;
    whole(layers.next_layer_, layers.next_thing_, layers.first_tile_map_);
    plain(layers.some_woken_);
    const size_t size = count(layers.layers_, 4096);
    if (reads) {
        layers.order_.clear(), layers.tile_maps_.clear(), layers.backgrounds_.clear(), layers.sprites_.clear(), layers.sequences_.clear();
        layers.layers_.clear(), layers.layers_.resize(size);
    }
    for (auto& one : layers.layers_) {
        if (reads) one = std::make_unique<Layer>();
        whole(one->id);
        text(one->name);
        plain(one->depth, one->x, one->y, one->speed_x, one->speed_y, one->visible, one->effect_enabled, one->for_depth_);
        value(one->begin_script), value(one->end_script);
        whole(one->gaps_);
        if (byte(one->effect != nullptr) && reads) {  // with the settings of the room, not with those of a script
            for (const Game::Layer& from : engine.game.rooms[static_cast<size_t>(engine.world.room.number)].layers) {
                if (from.id == one->id) one->effect = std::make_shared<Effect>(engine.drawing.make_effect(from.effect, from.properties));
            }
        }
    }
    const size_t ordered = count(layers.order_);
    if (reads) layers.order_.assign(ordered, nullptr);
    for (Layer*& one : layers.order_) layer(one);

    const size_t maps = count(layers.tile_maps_);
    if (reads) layers.tile_maps_.resize(maps);
    for (auto& one : layers.tile_maps_) {
        int set = 0, columns = 0, rows = 0, width = 0, height = 0;
        std::vector<uint32_t> tiles;
        if (!reads) {
            while (set < static_cast<int>(engine.game.tilesets.size()) && engine.drawing.find_tile_set(set) != &one->map.set()) set++;
            columns = one->map.columns(), rows = one->map.rows(), width = one->tile_width, height = one->tile_height;
            tiles = one->map.tiles();
        }
        whole(set, columns, rows, width, height);
        const size_t cells = count(tiles, 4 * 1024 * 1024);
        if (columns <= 0 || rows <= 0 || width <= 0 || height <= 0 || width > 4096 || height > 4096 ||
            int64_t{columns} * rows != static_cast<int64_t>(cells) || !engine.drawing.find_tile_set(set)) return fail("bad map");
        if (reads) tiles.resize(cells);
        for (uint32_t& tile : tiles) whole(tile);
        if (reads) {
            Game::Layer from;
            from.columns = columns, from.rows = rows, from.tiles = std::move(tiles);
            static const TileSet nothing;
            const TileSet* const pictures = engine.drawing.find_tile_set(set);
            one = std::make_unique<TileMapThing>(engine.drawing.graphics, pictures ? *pictures : nothing, from, width, height);
        }
        whole(one->id);
        layer(one->layer);
        plain(one->x, one->y);
    }
    things_of(layers.backgrounds_), things_of(layers.sprites_), things_of(layers.sequences_);
    for (auto& one : layers.layers_) {
        instances(one->woken_);
        const size_t elements = count(one->elements_);
        if (reads) one->elements_.assign(elements, {});
        for (Element& each : one->elements_) {
            uint8_t kind = byte(static_cast<uint8_t>(each.kind));
            if (kind > Element::kSequence) return fail("bad element");
            each.kind = static_cast<Element::Kind>(kind);
            switch (each.kind) {
                case Element::kInstance: instance(each.instance); break;
                case Element::kTileMap: element(layers.tile_maps_, each.tile_map); break;
                case Element::kBackground: element(layers.backgrounds_, each.background); break;
                case Element::kSprite: element(layers.sprites_, each.sprite); break;
                case Element::kSequence: element(layers.sequences_, each.sequence); break;
            }
        }
    }
}
void WholeState::Packing::bodies() {
    Bodies& bodies = engine.world.bodies;
    auto& all = engine.world.sprites.sprites_;
    const size_t size = count(bodies.known_);
    if (reads) bodies.known_.assign(size, {});
    for (Bodies::Known& one : bodies.known_) {
        plain(one.box);
        instance(one.instance);
        whole(one.object, one.waits);
        int sprite = -1;
        if (!reads && one.shape && one.instance) {  // a free place still has the shape of the last one
            sprite = shape_giver(*one.instance);
            if (static_cast<size_t>(sprite) >= all.size() || &all[static_cast<size_t>(sprite)].shape != one.shape) {
                for (sprite = 0; static_cast<size_t>(sprite) < all.size() && &all[static_cast<size_t>(sprite)].shape != one.shape; sprite++) {}
            }
        }
        whole(sprite);
        if (sprite < -1 || sprite >= static_cast<int>(all.size())) return fail("unknown shape");
        if (reads) one.shape = sprite < 0 ? nullptr : &all[static_cast<size_t>(sprite)].shape;
    }
    row(bodies.free_);
    std::vector<SearchTree::Told> tree;
    if (!reads) tree = bodies.tree_.told();
    row(tree);
    if (reads) {
        for (const auto& entry : tree) {
            if (entry.level == 0 && static_cast<size_t>(entry.number) >= size) return fail("unknown body");
        }
        if (!bodies.tree_.make_like(tree)) return fail("bad tree");
    }
    instances(bodies.waiting_);
    row(bodies.waiting_of_);
}
void WholeState::Packing::timers() {
    auto& all = engine.world.time_sources.sources_;
    const size_t size = count(all);
    if (reads) all.clear(), all.resize(size);
    for (auto& one : all) {
        if (byte(one != nullptr) != 1) return fail("missing timer");
        if (reads) one = std::make_unique<TimeSource>();
        int units = one->units, state = one->state;
        whole(one->id, units, one->repetitions, one->done, state);
        if (units < 0 || units > 1 || state < 0 || state > 3) return fail("bad timer");
        one->units = static_cast<TimeSource::Units>(units);
        one->state = static_cast<TimeSource::State>(state);
        plain(one->period, one->left);
        if (one->period <= 0 || one->done < 0 || one->done >= INT32_MAX) return fail("bad timer period");
        value(one->function), value(one->arguments);
    }
}
template <typename Thing, typename Visit>
void WholeState::Packing::numbered(Numbered<Thing>& all, Visit&& visit) {
    const size_t size = count(all.things_);
    if (reads) all.things_.clear(), all.things_.resize(size), all.free_ = {};
    for (size_t n = 0; n < size; n++) {
        auto& one = all.things_[n];
        if (byte(one != nullptr) == 0) {
            if (reads) all.free_.push(static_cast<int>(n));
            continue;
        }
        if (reads) one = std::make_unique<Thing>();
        visit(*one);
    }
}
void WholeState::Packing::data() {
    Data& data = engine.data;
    numbered(data.lists, [&](List& list) { values(list.values); });
    numbered(data.maps, [&](Map& map) {
        const size_t size = count(map.entries);
        if (reads) map.entries.resize(size);
        for (auto& [key, held] : map.entries) value(key), value(held);
    });
    numbered(data.grids, [&](Grid& grid) {
        whole(grid.width, grid.height);
        values(grid.cells);
        if (grid.width < 0 || grid.height < 0 || int64_t{grid.width} * grid.height != static_cast<int64_t>(grid.cells.size())) fail("bad grid");
    });
    numbered(data.queues, [&](Queue& queue) { values(queue.values); });
    numbered(data.priorities, [&](Priority& priority) {
        const size_t size = count(priority.entries);
        if (reads) priority.entries.resize(size);
        for (auto& entry : priority.entries) value(entry.value), value(entry.priority);
    });
    numbered(data.buffers, [&](Buffer& buffer) {
        whole(buffer.kind, buffer.alignment, buffer.place, buffer.used);
        plain(buffer.ends_with_zero);
        if (byte(static_cast<bool>(buffer.file))) {
            std::string_view view = reads ? std::string_view() : buffer.file->view();
            uint64_t place = 0;
            if (reads) number(place), buffer.file = text_at(place);
            else text(view);
        }
        row(buffer.bytes);
        if (buffer.kind < 0 || buffer.kind > 3 || buffer.alignment < 1 || buffer.alignment > 1024 ||
            buffer.used > buffer.size() || buffer.place > Packets::kLimit) fail("bad buffer");
    });
    data.text_files.each([&](TextFile&) { fail("a file is open"); });
    if (data.ini_is_open || !data.search.empty()) fail("a file is open");
}
void WholeState::Packing::statics() {
    for (Routine* const routine : routines) {
        if (byte(static_cast<bool>(routine->origin.statics)) == 0) {
            // Nobody has called it in that game yet. What it remembers here belongs to the game that was here before, so it begins anew
            if (reads && routine->origin.statics) {
                routine->statics_done = false;
                for (Value& one : routine->origin.statics->values) one = Value::unset();
            }
            continue;
        }
        plain(routine->statics_done);
        const Origin* parent = routine->origin.parent;
        origin(parent);
        if (reads && parent != routine->origin.parent) return fail("different function parent");
        Value held(routine->origin.statics);
        value(held);
    }
}
// What the engine keeps for scripts beside the world: a film between two rooms, what lies over everything, and where the picture of the game lies in
// the window, which the place of the pointer hangs on.
void WholeState::Packing::films() {
    Passage& passage = engine.passage;
    value(passage.step_), value(passage.before_), value(passage.over_), value(engine.overlay.script_);
    plain(passage.is_on_);
    int game = passage.game_;
    whole(game, passage.stood_);
    if (game < Passage::kGoesOn || game > Passage::kStandsSeen) return fail("bad film");
    passage.game_ = static_cast<Passage::Game>(game);
    Picture& picture = engine.picture;
    whole(picture.time_);
    if (picture.time_ < 0 || picture.time_ > 1000000000000000LL) return fail("bad film");
    if (reads) picture.has_began_ = false;
    plain(picture.shows_application_surface), plain(picture.gui_is_maximised_);
    plain(picture.maximised_);
}
// Several heroes: who they are, and what those of them have for themselves whose moment it is not.
void WholeState::Packing::party() {
    Party& party = engine.world.party;
    const size_t heroes = count(party.heroes_, static_cast<size_t>(Party::kMost));
    if (!heroes) return fail("no hero");
    if (reads) party.heroes_.assign(heroes, {});
    for (Party::Hero& hero : party.heroes_) {
        plain(hero.is_there);
        instance(hero.instance);
        plain(hero.left, hero.top, hero.right, hero.bottom, hero.camera_x, hero.camera_y);
        plain(hero.stands_still, hero.is_light);
        row(hero.engaged);
        whole(hero.room, hero.next_room, hero.holding);
    }
    if (!party.heroes_.front().is_there || !party.heroes_.back().is_there) return fail("nobody at the first place");
    const size_t owns = count(party.owns_);
    if (reads) party.owns_.assign(owns, {});
    for (Party::Own& own : party.owns_) {
        Value owner = reads ? Value() : Value(own.owner);
        value(owner);
        if (reads && (owner.slot().kind != Kind::kStruct || static_cast<Struct*>(owner.slot().counted)->is_packed)) return fail("what a hero has is in no struct");
        if (reads) own.owner = static_cast<Struct*>(owner.slot().counted);
        name(own.name);
        values(own.kept);
        if (own.kept.size() != heroes) return fail("missing hero");
    }
    row(party.own_objects_), row(party.turns_), row(party.tools_), row(party.grudges_);
    whole(party.now_);
    if (!party.has(party.now_)) return fail("bad hero");
    plain(party.sees_all);
    if (!reads) return;
    party.know_names();
    engine.world.lists.party = party.on() ? &party : nullptr;
    native::now.moments = party.on() ? &party : nullptr;
}

WholeState::Block WholeState::pack(Engine& engine, std::string& error, Packs* keep) {
    Packing writer(engine, false);
    writer.seen.resize(engine.memory.all_.size());
    writer.all();
    error = writer.error;
    if (!error.empty()) return {};
    Block plain;
    for (const auto& stream : writer.bytes.streams) {
        const auto size = static_cast<uint32_t>(stream.size());
        for (int i = 0; i < 4; i++) plain.push_back(static_cast<uint8_t>(size >> (8 * i)));
        plain.insert(plain.end(), stream.begin(), stream.end());
    }
    if (plain.size() > Packets::kLimit) {
        error = "too much to send";
        return {};
    }
    Block packed = zip({plain.data(), plain.size()}, beyond::Packing::kQuick);
    if (packed.size() > Packets::kLimit - 4) {
        error = "too much to send";
        return {};
    }
    const uint32_t sum = crc32({packed.data(), packed.size()});
    for (int i = 0; i < 4; i++) packed.push_back(static_cast<uint8_t>(sum >> (8 * i)));
    if (keep) *keep = std::move(writer.packs);
    return packed;
}

bool WholeState::unpack(Engine& engine, const Block& packed, std::string& error, const Packs& kept) {
    error = "bad game";
    Block plain;
    if (packed.size() <= 4 || packed.size() > Packets::kLimit) return false;
    const Bytes data{packed.data(), packed.size() - 4};
    if (crc32(data) != Bytes{packed.data(), packed.size()}.u32(data.size) || !unzip_at_most(data, plain, Packets::kLimit)) return false;
    const Bytes all{plain.data(), plain.size()};
    Packing reader(engine, true);
    size_t at = 0;
    for (auto& stream : reader.bytes.streams) {
        const auto size = all.u32(at);
        at += 4;
        if (!all.has(at, size)) return false;
        stream.assign(all.data + at, all.data + at + size);
        at += size;
    }
    if (at != plain.size()) return false;
    reader.make_things(kept);
    if (reader.error.empty()) {
        reader.make_room();
        reader.all();
        if (!reader.error.empty()) {
            engine.world.bodies.clear();
            engine.world.lists.clear();
            engine.world.gone_.clear();
            engine.world.changed.clear();
        }
    }
    error = reader.error;
    reader.made.clear();
    if (error.empty()) engine.memory.collect_everything();
    return error.empty();
}

uint32_t WholeState::sum(Engine& engine, std::string* parts) {
    const auto dice = engine.random.state();
    auto result = crc32({reinterpret_cast<const uint8_t*>(dice.data()), sizeof dice});
    const auto mix = [&](const auto& number) { result = crc32({reinterpret_cast<const uint8_t*>(&number), sizeof number}, result); };
    if (parts) *parts = "dice " + std::to_string(result);
    mix(engine.shared_time.start);
    mix(engine.shared_time.date);
    mix(engine.shared_time.steps);
    mix(engine.world.party.size());
    mix(engine.world.room.number);
    mix(engine.world.steps_taken);
    if (parts) *parts += " clock " + std::to_string(engine.shared_time.elapsed()) + " room " + std::to_string(engine.world.room.number) +
                         " step " + std::to_string(engine.world.steps_taken) + " heroes " + std::to_string(engine.world.party.size()) + " objects";
    std::vector<uint32_t> objects;
    if (parts) objects.resize(engine.game.objects.size());
    for (const Instance* instance : engine.world.lists.everybody()) {
        mix(instance->id);
        mix(instance->object);
        mix(instance->x);
        mix(instance->y);
        if (parts) {
            auto& sum = objects[static_cast<size_t>(instance->object)];
            const auto add = [&](const auto& value) { sum = crc32({reinterpret_cast<const uint8_t*>(&value), sizeof value}, sum); };
            add(instance->id);
            add(instance->x);
            add(instance->y);
        }
    }
    for (size_t n = 0; n < objects.size(); n++) {
        if (objects[n]) *parts += " " + std::to_string(n) + "=" + std::to_string(objects[n]);
    }
    return result;
}

uint32_t WholeState::order(Engine& engine) {
    const auto entries = engine.world.bodies.tree_.told();
    return crc32({reinterpret_cast<const uint8_t*>(entries.data()), entries.size() * sizeof(SearchTree::Told)});
}

}  // namespace beyond
