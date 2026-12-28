// What the tests of the scripts need besides library/language.cpp, as long as no world and no other part of the library stands
// behind them: small stand-ins for lists, grids, maps, buffers, files, random numbers and the like.
//
// The library itself is not linked, because it needs every other folder.
#pragma once

#include <cmath>
#include <map>
#include <string>
#include <vector>

#include "core/format.h"
#include "core/fused.h"
#include "core/random.h"
#include "core/single.h"
#include "core/text.h"
#include "library/language.cpp"
#include "script/convert.h"
#include "script/scripts.h"
#include "tests/files.h"

namespace beyond {

// Instances without a world: made by hand, in the order in which they were made.
class TestInstances final : public Instances {
public:
    Instance& make(Memory& memory, int object) {
        all_.push_back(memory.make_instance(object));
        all_.back()->id = kFirstInstance + ++made_;
        add(*all_.back());
        version++;
        return *all_.back();
    }
    void destroy(Instance& instance) {
        instance.active = false;
        gone_.push_back(&instance);
        version++;
    }
    // What the world does at the end of an event with those that were destroyed.
    void bury() {
        for (Instance* instance : gone_) {
            remove(*instance);
            all_.erase(std::find_if(all_.begin(), all_.end(), [&](const Ref<Instance>& other) { return other.get() == instance; }));
        }
        gone_.clear();
        version++;
    }
    void wake_all() {  // those that wake come after all others
        std::stable_partition(all_.begin(), all_.end(), [&](const Ref<Instance>& instance) {
            const bool sleeps = !instance->active && std::find(gone_.begin(), gone_.end(), instance.get()) == gone_.end();
            if (sleeps) instance->active = true;
            return !sleeps;
        });
        version++;
    }
    void clear() {
        for (const Ref<Instance>& instance : all_) {
            remove(*instance);
            instance->clear();
        }
        all_.clear();
        gone_.clear();
        version++;
    }

    Instance* first(int object) override {
        for (const Ref<Instance>& instance : all_) {
            if (instance->active && is_a(instance->object, object)) return instance.get();
        }
        return nullptr;
    }
    void list(int object, std::vector<Instance*>& into) override {
        const size_t before = into.size();
        for (size_t n = all_.size(); n-- > 0;) {
            if (all_[n]->active && (object == kAll || is_a(all_[n]->object, object))) into.push_back(all_[n].get());
        }
        if (into.size() == before + 2 && object != kAll) std::swap(into[before], into[before + 1]);
    }

    const Game* game = nullptr;

private:
    bool is_a(int object, int wanted) const {
        for (; object >= 0 && object != wanted; object = game->objects[static_cast<size_t>(object)].parent) {}
        return object >= 0;
    }

    std::vector<Ref<Instance>> all_;
    std::vector<Instance*> gone_;
    int made_ = 0;
};

struct Engine {
    TestInstances* instances = nullptr;
    struct Event {
        int object = -1, kind = 0, number = 0;  // `object` is the one whose code runs, which can be a parent of the instance's
    } event;
    Random random;
    std::string folder;   // where the game's files are
    std::string written;  // everything that went into text files
    double precision = 1e-8;
    std::vector<std::vector<Value>> lists;
    std::vector<std::vector<std::pair<Value, Value>>> maps;
    struct Grid {
        int width = 0, height = 0;
        std::vector<Value> cells;
        Value& at(int x, int y) { return cells[static_cast<size_t>(y * width + x)]; }
    };
    std::vector<Grid> grids;
    struct Buffer {
        std::vector<uint8_t> bytes;
        size_t place = 0;
    };
    std::vector<Buffer> buffers;
};

namespace stand_in {

template <typename Things>
auto& thing(Call& call, Things& things, int i = 0) {
    const size_t number = static_cast<size_t>(call.whole(i));
    if (number < things.size()) return things[number];
    call.fail("there is no number %d", call.whole(i));
    if (things.empty()) things.emplace_back();
    return things[0];
}
template <typename Things>
Value make(Things& things) {
    things.emplace_back();
    return things.size() - 1;
}
inline Value nothing(Call&) { return {}; }
inline Value zero(Call&) { return 0; }
inline Value empty(Call&) { return ""; }
inline Value third(Call& call) { return call[2]; }
inline Value nobody(Call&) { return kNoone; }
inline Value eight_numbers(Call& call) { return call.memory().make_array(8); }

// --- Lists -----------------------------------------------------------------------------------------------------------

inline std::vector<Value>& list(Call& call) { return thing(call, call.engine().lists); }
inline Value list_create(Call& call) { return make(call.engine().lists); }
inline Value list_clear(Call& call) { return list(call).clear(), Value(); }
inline Value list_add(Call& call) {
    std::vector<Value>& to = list(call);
    for (int i = 1; i < call.count(); i++) to.push_back(call[i]);
    return {};
}
inline Value list_insert(Call& call) {
    std::vector<Value>& to = list(call);
    to.insert(to.begin() + std::min(call.whole(1), static_cast<int>(to.size())), call[2]);
    return {};
}
inline Value list_find_value(Call& call) {
    const std::vector<Value>& from = list(call);
    const size_t place = static_cast<size_t>(call.whole(1));
    return place < from.size() ? from[place] : Value();
}
inline Value list_find_index(Call& call) {
    const std::vector<Value>& from = list(call);
    for (size_t place = 0; place < from.size(); place++) {
        if (is_match(from[place], call[1], call.engine().precision)) return place;
    }
    return -1;
}
inline Value list_size(Call& call) { return list(call).size(); }
inline Value list_delete(Call& call) {
    std::vector<Value>& from = list(call);
    if (static_cast<size_t>(call.whole(1)) < from.size()) from.erase(from.begin() + call.whole(1));
    return {};
}
inline Value list_shuffle(Call& call) {
    std::vector<Value>& values = list(call);
    call.engine().random.shuffle(0, static_cast<int64_t>(values.size()), [&](int64_t a, int64_t b) { std::swap(values[static_cast<size_t>(a)], values[static_cast<size_t>(b)]); });
    return {};
}

// --- Maps and grids --------------------------------------------------------------------------------------------------

inline bool is_same_key(const Value& a, const Value& b) {
    if (!a.is_number() || !b.is_number()) return a.kind() == b.kind() && are_equal(a, b, 0);
    return a.kind() == Kind::kInt64 && b.kind() == Kind::kInt64 ? a.int64() == b.int64() : are_equal(a, b, 0);
}
inline std::pair<Value, Value>* find_entry(Call& call) {
    for (auto& entry : thing(call, call.engine().maps)) {
        if (is_same_key(entry.first, call[1])) return &entry;
    }
    return nullptr;
}
inline Value map_create(Call& call) { return make(call.engine().maps); }
inline Value map_clear(Call& call) { return thing(call, call.engine().maps).clear(), Value(); }
inline Value map_set(Call& call) {
    if (auto* entry = find_entry(call)) entry->second = call[2];
    else thing(call, call.engine().maps).emplace_back(call[1], call[2]);
    return {};
}
inline Value map_add(Call& call) {
    if (find_entry(call)) return 0;
    thing(call, call.engine().maps).emplace_back(call[1], call[2]);
    return 1;
}
inline Value map_exists(Call& call) { return find_entry(call) ? 1 : 0; }
inline Value map_size(Call& call) { return thing(call, call.engine().maps).size(); }
inline Value map_find_value(Call& call) {
    const auto* entry = find_entry(call);
    return entry ? entry->second : Value();
}

inline Engine::Grid& grid(Call& call) { return thing(call, call.engine().grids); }
inline bool is_inside(const Engine::Grid& grid, int x, int y) { return x >= 0 && y >= 0 && x < grid.width && y < grid.height; }
inline Value grid_create(Call& call) {
    const Value number = make(call.engine().grids);
    Engine::Grid& made = call.engine().grids.back();
    made.width = call.whole(0), made.height = call.whole(1);
    made.cells.assign(static_cast<size_t>(made.width * made.height), Value(0));
    return number;
}
inline Value grid_clear(Call& call) {
    for (Value& cell : grid(call).cells) cell = call[1];
    return {};
}
inline Value grid_set(Call& call) {
    if (is_inside(grid(call), call.whole(1), call.whole(2))) grid(call).at(call.whole(1), call.whole(2)) = call[3];
    return {};
}
inline Value grid_get(Call& call) { return is_inside(grid(call), call.whole(1), call.whole(2)) ? grid(call).at(call.whole(1), call.whole(2)) : Value(); }
inline Value grid_width(Call& call) { return grid(call).width; }
inline Value grid_height(Call& call) { return grid(call).height; }
inline Value grid_value_exists(Call& call) {
    for (int y = call.whole(2); y <= call.whole(4); y++) {
        for (int x = call.whole(1); x <= call.whole(3); x++) {
            if (is_inside(grid(call), x, y) && is_match(grid(call).at(x, y), call[5], call.engine().precision)) return 1;
        }
    }
    return 0;
}
inline Value set_precision(Call& call) { return call.engine().precision = call.real(0), Value(); }

// --- Buffers and files -----------------------------------------------------------------------------------------------

inline Engine::Buffer& buffer(Call& call) { return thing(call, call.engine().buffers); }
inline Value buffer_create(Call& call) {
    const Value number = make(call.engine().buffers);
    call.engine().buffers.back().bytes.resize(static_cast<size_t>(call.whole(0)));
    return number;
}
inline Value buffer_seek(Call& call) { return buffer(call).place = static_cast<size_t>(call.whole(2)), Value(); }
inline Value buffer_write(Call& call) {  // only texts and reals of 64 bits
    Engine::Buffer& to = buffer(call);
    const double number = call[2].text() ? 0 : call.real(2);
    const std::string_view text = call[2].text() ? call.text(2).view() : std::string_view();
    const size_t size = call[2].text() ? text.size() + 1 : 8;
    if (to.bytes.size() < to.place + size) to.bytes.resize(to.place + size);
    memcpy(to.bytes.data() + to.place, call[2].text() ? static_cast<const void*>(text.data()) : &number, call[2].text() ? text.size() : 8);
    to.place += size;
    return 0;
}
inline Value buffer_peek(Call& call) {  // only whole numbers of 32 bits
    uint32_t number = 0;
    memcpy(&number, buffer(call).bytes.data() + call.whole(1), 4);
    return Value::int64(number);
}
inline Value buffer_load(Call& call) {
    std::string path = call.engine().folder + call.text(0).data();
    std::replace(path.begin(), path.end(), '\\', '/');
    const Value number = make(call.engine().buffers);
    call.engine().buffers.back().bytes = read_file(path);
    return number;
}
inline Value buffer_read(Call& call) {  // only a text from the start on. A 0 ends it
    const std::vector<uint8_t>& from = buffer(call).bytes;
    const std::string_view all(reinterpret_cast<const char*>(from.data()), from.size());
    return all.substr(0, all.find('\0'));
}
inline Value buffer_delete(Call& call) { return buffer(call) = {}, Value(); }
inline Value object_get_sprite(Call& call) { return Value::reference(Thing::kSprite, call.engine().instances->game->objects.at(static_cast<size_t>(call.whole(0))).sprite); }
inline Value sprite_get_number(Call& call) {
    const size_t sprite = static_cast<size_t>(call.whole(0));
    const Game& game = *call.engine().instances->game;
    return sprite < game.sprites.size() ? game.sprites[sprite].pictures.size() : 0;
}
inline Value write_string(Call& call) { return call.engine().written += call.text(1), Value(); }
inline Value write_line(Call& call) { return call.engine().written += '\n', Value(); }

// --- Instances -------------------------------------------------------------------------------------------------------

// Runs an event of an object, or that of the nearest parent that has one.
inline void run_event(Scripts& scripts, Instance& instance, int object, int kind, int number, Struct* other = nullptr) {
    Engine::Event& now = scripts.engine.event;
    const Game& game = *scripts.engine.instances->game;
    for (; object >= 0; object = game.objects[static_cast<size_t>(object)].parent) {
        for (const Game::Event& event : game.objects[static_cast<size_t>(object)].events) {
            if (event.kind != kind || event.number != number) continue;
            const Engine::Event before = now;
            now = {object, kind, number};
            if (event.code >= 0) scripts.run(event.code, &instance, other ? other : &instance);
            now = before;
            return;
        }
    }
}
inline Value event_inherited(Call& call) {
    const Engine::Event now = call.engine().event;
    if (now.object >= 0) run_event(call.scripts(), *call.instance(), call.engine().instances->game->objects[static_cast<size_t>(now.object)].parent, now.kind, now.number, call.other);
    return {};
}
inline Value event_perform(Call& call) {
    run_event(call.scripts(), *call.instance(), call.instance()->object, call.whole(0), call.whole(1), call.other);
    return {};
}
inline Value event_user(Call& call) {
    run_event(call.scripts(), *call.instance(), call.instance()->object, 7, 10 + call.whole(0), call.other);
    return {};
}
// An instance with the fields that its object gives it, before its Create event.
inline Instance& make_instance(Scripts& scripts, int object, float x, float y) {
    Instance& made = scripts.engine.instances->make(scripts.memory, object);
    const Game::Object& known = scripts.engine.instances->game->objects.at(static_cast<size_t>(object));
    made.x = made.xstart = made.xprevious = x;
    made.y = made.ystart = made.yprevious = y;
    made.sprite = known.sprite, made.mask = known.mask, made.depth = static_cast<float>(known.depth);
    made.visible = known.visible, made.persistent = known.persistent, made.solid = known.solid;
    return made;
}
template <bool kWithDepth>
Value instance_create(Call& call) {
    Instance& made = make_instance(call.scripts(), call.whole(3), call.single(0), call.single(1));
    made.depth = kWithDepth ? call.single(2) : 0;
    if (const Struct* given = call[4].structure()) {
        for (size_t n = 0; n < given->size(); n++) call.scripts().write(made, given->shape->name(n), given->values[n]);
    }
    const int id = made.id;
    run_event(call.scripts(), made, made.object, 0, 0, call.self);
    return Value::reference(Thing::kInstance, id);
}
inline Value instance_destroy(Call& call) {
    Instance* const instance = call.count() == 0 ? call.instance() : call.engine().instances->find(call.whole(0));
    if (instance && instance->active) call.engine().instances->destroy(*instance);
    return {};
}
inline Value instance_deactivate_object(Call& call) {
    std::vector<Instance*> found;
    if (call.whole(0) < kFirstInstance) call.engine().instances->list(call.whole(0), found);
    else if (Instance* const instance = call.engine().instances->find(call.whole(0))) found.push_back(instance);
    for (Instance* instance : found) instance->active = false;
    return {};
}
inline Value instance_activate_all(Call& call) { return call.engine().instances->wake_all(), Value(); }
inline std::vector<Instance*> instances_of(TestInstances& instances, int object) {  // the oldest first
    std::vector<Instance*> found;
    instances.list(object, found);
    std::sort(found.begin(), found.end(), [](const Instance* a, const Instance* b) { return a->id < b->id; });
    return found;
}
inline Value motion_set(Call& call) { return call.instance()->motion.set(call.single(0), call.single(1)), Value(); }
inline Value motion_add(Call& call) { return call.instance()->motion.add(call.single(0), call.single(1)), Value(); }
inline Value instance_exists(Call& call) {
    Struct* const found = call.scripts().find_owner(call[0], call.self, call.other);
    return found && static_cast<Instance*>(found)->active ? 1 : 0;
}
inline Value instance_number(Call& call) { return instances_of(*call.engine().instances, call.whole(0)).size(); }
inline Value instance_find(Call& call) {
    const std::vector<Instance*> found = instances_of(*call.engine().instances, call.whole(0));
    const size_t number = static_cast<size_t>(call.whole(1));
    return number < found.size() ? Value::reference(Thing::kInstance, found[number]->id) : Value(kNoone);
}

// --- Texts and numbers -----------------------------------------------------------------------------------------------

inline Value string_char_at(Call& call) {
    const std::string_view text = call.text(0);
    const int number = std::max(call.whole(1), 1);
    const size_t start = find_character(text, static_cast<size_t>(number - 1));
    return text.substr(start, find_character(text, static_cast<size_t>(number)) - start);
}
inline Value string_copy(Call& call) {
    const std::string_view text = call.text(0);
    const size_t first = static_cast<size_t>(std::max(call.whole(1), 1) - 1), start = find_character(text, first);
    return text.substr(start, find_character(text, first + static_cast<size_t>(std::max(call.whole(2), 0))) - start);
}
inline Value string_delete(Call& call) {
    const std::string_view text = call.text(0);
    const size_t first = static_cast<size_t>(std::max(call.whole(1), 1) - 1);
    std::string rest(text.substr(0, find_character(text, first)));
    return rest.append(text.substr(find_character(text, first + static_cast<size_t>(std::max(call.whole(2), 0)))));
}
inline Value string_count(Call& call) {
    const std::string_view wanted = call.text(0), text = call.text(1);
    int count = 0;
    for (size_t at = text.find(wanted); at != text.npos; at = text.find(wanted, at + wanted.size())) count++;
    return count;
}
inline Value string_width(Call& call) { return call.text(0).characters() * 8; }
inline Value string_length(Call& call) { return call.text(0).characters(); }
inline Value string_pos(Call& call) {  // also string_pos_ext
    const std::string_view text = call.text(1);
    const size_t start = find_character(text, static_cast<size_t>(std::max(call.whole(2, 1), 1) - 1)), found = text.find(call.text(0), start);
    return found == text.npos ? 0 : count_characters(text.substr(0, found)) + 1;
}

template <double (*kFunction)(double)>
Value of_real(Call& call) { return kFunction(call.real(0)); }
inline double sign(double number) { return number > 0 ? 1 : number < 0 ? -1 : 0; }
inline double round_even(double number) { return std::nearbyint(number) + 0.0; }
inline double square(double number) { return number * number; }
inline double fraction(double number) { return std::fmod(number, 1); }
inline double to_radians(double number) { return number * M_PI / 180; }
inline double to_degrees(double number) { return number * 180 / M_PI; }
inline double sine_of_degrees(double number) { return std::sin(to_radians(number)); }
inline double cosine_of_degrees(double number) { return std::cos(to_radians(number)); }
template <float (*kFunction)(float, float)>
Value of_singles(Call& call) { return kFunction(call.single(0), call.single(1)); }
inline Value point_direction(Call& call) { return single::direction(call.single(0), call.single(1), call.single(2), call.single(3)); }
inline Value point_distance(Call& call) { return single::length(call.single(2) - call.single(0), call.single(3) - call.single(1)); }
inline Value clamp(Call& call) { return std::min(std::max(call.real(0), call.real(1)), call.real(2)); }
inline Value lerp(Call& call) { return fused(call.real(1) - call.real(0), call.real(2), call.real(0)); }
inline Value dot_product(Call& call) { return call.real(0) * call.real(2) + call.real(1) * call.real(3); }
inline Value string_format(Call& call) { return fixed_text(call.real(0), call.whole(1), call.whole(2)); }
inline Value mean(Call& call) {
    double sum = 0;
    for (int i = 0; i < call.count(); i++) sum += call.real(i);
    return sum / call.count();
}
inline Value median(Call& call) {
    std::vector<double> numbers;
    for (int i = 0; i < call.count(); i++) numbers.push_back(call.real(i));
    std::sort(numbers.begin(), numbers.end());
    return numbers[numbers.size() / 2];
}
template <bool kLess>
Value extreme(Call& call) {
    int best = 0;
    for (int i = 1; i < call.count(); i++) {
        if (kLess ? call.real(i) < call.real(best) : call.real(i) > call.real(best)) best = i;
    }
    return call[best];
}
inline Value power(Call& call) { return std::pow(call.real(0), call.real(1)); }
inline Value random_get_seed(Call& call) { return call.engine().random.seeded_with(); }
inline Value random_set_seed(Call& call) { return call.engine().random.seed(static_cast<uint32_t>(call.int64(0))), 0; }
inline Value random(Call& call) { return call.engine().random.real() * call.real(0); }
inline Value irandom(Call& call) { return call.engine().random.below(call.int64(0) + 1); }
inline Value choose(Call& call) { return call[static_cast<int>(call.engine().random.draw() % static_cast<uint32_t>(call.count()))]; }

const Function functions[] = {
    {"ds_list_create", 0, 0, list_create},
    {"ds_list_destroy", 1, 1, list_clear},
    {"ds_list_clear", 1, 1, list_clear},
    {"ds_list_add", 2, kAnyNumber, list_add},
    {"ds_list_insert", 3, 3, list_insert},
    {"ds_list_delete", 2, 2, list_delete},
    {"ds_list_find_value", 2, 2, list_find_value},
    {"ds_list_find_index", 2, 2, list_find_index},
    {"ds_list_size", 1, 1, list_size},
    {"ds_list_shuffle", 1, 1, list_shuffle},
    {"ds_map_create", 0, 0, map_create},
    {"ds_map_destroy", 1, 1, map_clear},
    {"ds_map_clear", 1, 1, map_clear},
    {"ds_map_add", 3, 3, map_add},
    {"ds_map_set", 3, 3, map_set},
    {"ds_map_exists", 2, 2, map_exists},
    {"ds_map_size", 1, 1, map_size},
    {"ds_map_find_value", 2, 2, map_find_value},
    {"ds_grid_create", 2, 2, grid_create},
    {"ds_grid_destroy", 1, 1, nothing},
    {"ds_grid_clear", 2, 2, grid_clear},
    {"ds_grid_set", 4, 4, grid_set},
    {"ds_grid_get", 3, 3, grid_get},
    {"ds_grid_width", 1, 1, grid_width},
    {"ds_grid_height", 1, 1, grid_height},
    {"ds_grid_value_exists", 6, 6, grid_value_exists},
    {"ds_set_precision", 1, 1, set_precision},
    {"buffer_create", 3, 3, buffer_create},
    {"buffer_seek", 3, 3, buffer_seek},
    {"buffer_write", 3, 3, buffer_write},
    {"buffer_peek", 3, 3, buffer_peek},
    {"buffer_load", 1, 1, buffer_load},
    {"buffer_read", 2, 2, buffer_read},
    {"buffer_delete", 1, 1, buffer_delete},
    {"object_get_sprite", 1, 1, object_get_sprite},
    {"sprite_get_number", 1, 1, sprite_get_number},
    {"instance_create_depth", 4, 5, instance_create<true>},
    {"instance_create_layer", 4, 5, instance_create<false>},
    {"event_inherited", 0, 0, event_inherited},
    {"event_perform", 2, 2, event_perform},
    {"event_user", 1, 1, event_user},
    {"instance_destroy", 0, 1, instance_destroy},
    {"instance_deactivate_object", 1, 1, instance_deactivate_object},
    {"instance_activate_all", 0, 0, instance_activate_all},
    {"instance_exists", 1, 1, instance_exists},
    {"instance_number", 1, 1, instance_number},
    {"instance_find", 2, 2, instance_find},
    {"motion_set", 2, 2, motion_set},
    {"motion_add", 2, 2, motion_add},
    {"place_meeting", 3, 3, zero},
    {"instance_place", 3, 3, nobody},
    {"instance_position", 3, 3, nobody},
    {"instance_nearest", 3, 3, nobody},
    {"collision_line", 7, 7, nobody},
    {"collision_point", 5, 5, nobody},
    {"collision_rectangle", 7, 7, nobody},
    {"collision_circle", 6, 6, nobody},
    {"sprite_get_uvs", 2, 2, eight_numbers},
    {"file_exists", 1, 1, zero},
    {"file_text_open_write", 1, 1, zero},
    {"file_text_open_append", 1, 1, zero},
    {"file_text_write_string", 2, 2, write_string},
    {"file_text_writeln", 1, 1, write_line},
    {"file_text_close", 1, 1, nothing},
    {"string_char_at", 2, 2, string_char_at},
    {"string_copy", 3, 3, string_copy},
    {"string_count", 2, 2, string_count},
    {"string_delete", 3, 3, string_delete},
    {"string_length", 1, 1, string_length},
    {"string_pos", 2, 2, string_pos},
    {"string_pos_ext", 3, 3, string_pos},
    {"string_width", 1, 1, string_width},
    {"floor", 1, 1, of_real<std::floor>},
    {"ceil", 1, 1, of_real<std::ceil>},
    {"round", 1, 1, of_real<round_even>},
    {"abs", 1, 1, of_real<std::fabs>},
    {"sign", 1, 1, of_real<sign>},
    {"sqr", 1, 1, of_real<square>},
    {"sqrt", 1, 1, of_real<std::sqrt>},
    {"frac", 1, 1, of_real<fraction>},
    {"sin", 1, 1, of_real<std::sin>},
    {"cos", 1, 1, of_real<std::cos>},
    {"dsin", 1, 1, of_real<sine_of_degrees>},
    {"dcos", 1, 1, of_real<cosine_of_degrees>},
    {"degtorad", 1, 1, of_real<to_radians>},
    {"radtodeg", 1, 1, of_real<to_degrees>},
    {"point_direction", 4, 4, point_direction},
    {"point_distance", 4, 4, point_distance},
    {"lengthdir_x", 2, 2, of_singles<single::lengthdir_x>},
    {"lengthdir_y", 2, 2, of_singles<single::lengthdir_y>},
    {"angle_difference", 2, 2, of_singles<single::angle_difference>},
    {"clamp", 3, 3, clamp},
    {"lerp", 3, 3, lerp},
    {"dot_product", 4, 4, dot_product},
    {"string_format", 3, 3, string_format},
    {"mean", 1, kAnyNumber, mean},
    {"median", 1, kAnyNumber, median},
    {"power", 2, 2, power},
    {"min", 1, kAnyNumber, extreme<true>},
    {"max", 1, kAnyNumber, extreme<false>},
    {"random_get_seed", 0, 0, random_get_seed},
    {"random_set_seed", 1, 1, random_set_seed},
    {"random", 1, 1, random},
    {"irandom", 1, 1, irandom},
    {"choose", 1, kAnyNumber, choose},
    {"font_add_sprite", 4, 4, zero},
    {"font_add_sprite_ext", 4, 4, zero},
    {"font_add_letters", 2, 2, zero},
    {"date_current_datetime", 0, 0, zero},
    {"date_datetime_string", 1, 1, empty},
    {"os_get_language", 0, 0, empty},
    {"os_get_region", 0, 0, empty},
    {"ini_open", 1, 1, nothing},
    {"ini_close", 0, 0, nothing},
    {"ini_read_real", 3, 3, third},
    {"ini_read_string", 3, 3, third},
    {"ini_write_real", 3, 3, nothing},
    {"ini_write_string", 3, 3, nothing},
    {"draw_set_color", 1, 1, nothing},
    {"draw_set_alpha", 1, 1, nothing},
    {"show_debug_message", 1, kAnyNumber, nothing},
    {"audio_stop_all", 0, 0, nothing},
};

inline void ignore(Call&) {}
const Variable variables[] = {
    {"layer", nullptr, ignore},
    {"depth", nullptr, ignore},
};

// Functions and variables that nobody has written yet give 0 or an empty text, so that a script can run past them.
inline void add_others(Scripts& scripts, const Game& game) {
    for (const Game::Function& function : game.functions) {
        const std::string_view name = function.name;
        if (name.substr(0, 11) == "gml_Script_" || name.substr(0, 2) == "@@" || scripts.find_function(name) >= 0) continue;
        const auto has = [&](std::string_view part) { return name.find(part) != name.npos; };
        const bool gives_text = (name.substr(0, 7) == "string_" || has("_string")) && !has("length") && !has("width") && !has("height") && !has("pos");
        const Function other = {name.data(), 0, kAnyNumber, gives_text ? empty : zero};
        scripts.add(&other, 1);
    }
    scripts.own_variables.add(variables, std::size(variables));
    for (const Game::Variable& variable : game.variables) {
        const bool is_own = variable.scope == -1 && variable.id == -6;
        if (!is_own || scripts.own_variables.find(scripts.memory.names.number(variable.name))) continue;
        const Variable other = {variable.name.data(), zero, ignore};
        scripts.own_variables.add(&other, 1);
    }
}

}  // namespace stand_in

}  // namespace beyond
