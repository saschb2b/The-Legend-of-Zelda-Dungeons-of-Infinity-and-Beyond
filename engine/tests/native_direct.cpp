// Compares each way in compiler/direct.h with the function of the library that it stands for: both have to give the same answer or the same
// error for all kinds of arguments. tests/native_library.py checks that none of the ways is missing here. Then two games run one after the
// other in the same program.
//
//     test_native_direct REFERENCE FOLDER           the reference folder, and an empty folder to write to
#include <cmath>
#include <limits>
#include <utility>
#include <vector>

#include "compiler/direct.h"
#include "script/convert.h"
#include "tests/library_engine.h"

using namespace beyond;

namespace {

struct Answer {
    Value value;
    std::string error;
    uint32_t next_random;
};

std::string show(const Value& value) {
    char number[64];
    snprintf(number, sizeof number, "%.17g", value.holds_real() ? value.real() : 0.0);
    return std::string(kind_name(value)) + ' ' + (value.holds_real() ? number : to_text(value));
}

bool is_same(const Value& a, const Value& b) {
    if (a.kind() != b.kind()) return false;
    if (a.holds_real()) return a.real() == b.real() ? std::signbit(a.real()) == std::signbit(b.real()) : a.real() != a.real() && b.real() != b.real();
    return a.slot().whole == b.slot().whole;
}

class BothWays {
public:
    explicit BothWays(Engine& engine, Struct& self) : engine_(engine), self_(self) {}

    // Calls a function in both ways with every combination of arguments. There is a list for each of them.
    template <typename Way, typename... Lists>
    void run(const char* name, Way&& way, const Lists&... lists) {
        constexpr size_t kCount = sizeof...(lists);
        const std::vector<Value>* const all[] = {&lists...};
        const int wrong_before = failures;
        function_ = Value::reference(Thing::kScript, engine_.scripts.find_function(name));
        size_t places[kCount] = {};
        while (true) {
            Value given[kCount];
            for (size_t i = 0; i < kCount; i++) given[i] = (*all[i])[places[i]];
            one(name, given, way, std::make_index_sequence<kCount>());
            size_t i = 0;
            while (i < kCount && ++places[i] == all[i]->size()) places[i++] = 0;
            if (i == kCount || failures > wrong_before + 5) return;
        }
    }

private:
    template <size_t kCount, typename Way, size_t... kPlaces>
    void one(const char* name, const Value (&given)[kCount], Way&& way, std::index_sequence<kPlaces...>) {
        const Random before = engine_.random;
        const Answer ours = answer([&] { return Value(way(given[kPlaces]...)); });
        engine_.random = before;
        const Answer theirs = answer([&] { return engine_.scripts.call(function_, &self_, &self_, given, static_cast<int>(kCount)); });
        const bool good = ours.error == theirs.error && ours.next_random == theirs.next_random && (is_same(ours.value, theirs.value) || !ours.error.empty());
        if (good) return check(true, "");
        std::string arguments;
        for (const Value& value : given) arguments += (arguments.empty() ? "" : ", ") + show(value);
        check(false, std::string(name) + '(' + arguments + "): " + show(ours.value) + ' ' + ours.error + " instead of " + show(theirs.value) + ' ' + theirs.error);
    }

    template <typename Call>
    Answer answer(Call&& call) {
        Answer found;
        found.value = call();
        if (engine_.scripts.failed()) found.error = engine_.scripts.error().message;
        engine_.scripts.clear_error();
        Random random = engine_.random;
        found.next_random = random.draw();
        return found;
    }

    Engine& engine_;
    Struct& self_;
    Value function_;
};

std::vector<Value> join(std::vector<Value> values, const std::vector<Value>& more) {
    values.insert(values.end(), more.begin(), more.end());
    return values;
}

// The arguments as the way wants them, and an answer of 1 or 0 as a real.
#define NUMBERS(way) [](const auto&... values) { return native::real(native::way(values.real()...)); }
#define VALUES(way) [](const auto&... values) { return native::to_value(native::way(values...)); }

// What the code of the scripts has remembered in one game must not count in the next. There everything has the same numbers as before, but
// they stand for something else.
void remember(Engine& engine, bool is_first) {
    using namespace native;
    static struct {
        native::Place hp{0};
        Literal<2> pair{{0, 1}};
    } at;
    Memory& memory = engine.memory;
    if (!is_first) memory.names.number("this one takes the number of mp");
    check(memory.names.text(memory.names.number(*TEXT("mp").text())) == "mp", "a text knows its number as a name");
    const Name names[] = {memory.names.number("hp"), memory.names.number("mp")};
    now.names = names;
    const Ref<Struct> link = memory.make_struct();
    link->set(is_first ? "mp" : "hp", 5);
    link->set(is_first ? "hp" : "mp", 5 + is_first);
    for (int i = 0; i < 2; i++) check(real(get(*link, at.hp)) == 5 + is_first, "a variable is found where it lies in this game");
    const Value pair = literal(at.pair, 7, 8);
    const Value* const mp = pair.structure()->find("mp");
    check(mp && mp->real() == 8, "a struct in curly braces has the names of this game");
}

void compare_all_ways(TestEngine& test) {
    Engine& engine = *test.engine;
    start_direct(engine);

    // Something of every kind. Reals are the only ones that a `double` stands for.
    constexpr double kInfinity = std::numeric_limits<double>::infinity();
    const std::vector<Value> few = {0, 1, -1, 0.5, 2.5, -7.25, 1e20, std::nan("")};
    const std::vector<Value> reals = join(few, {-0.0, 1.5, 3.5, -0.5, -2.5, 0.2, 90, 135, 359.9, 0.00001, 1234567.875, 268435456 + 5.0, 4294967295.0, 1e15, 1e300, -1e300, kInfinity, -kInfinity});

    const Ref<Struct> structure = engine.memory.make_struct();
    const Ref<Array> array = engine.memory.make_array();
    array->values = {1, 2, 3};
    const Value method = engine.memory.make_method(structure, engine.scripts.find_function("abs"));
    int list = 0, grid = 0;
    for (int n = 0; n < 3; n++) list = engine.data.lists.add(), grid = engine.data.grids.add();
    engine.data.lists.remove(1);
    engine.data.grids.remove(1);
    engine.data.lists[list].values = {5, "six", array, Value()};
    engine.data.grids[grid].resize(3, 2);
    engine.data.grids[grid].at(1, 0) = "cell";
    engine.data.grids[grid].at(2, 1) = structure;

    // Instances of two objects: one is awake, one asleep, one is destroyed.
    engine.world.start();
    engine.scripts.clear_error();
    Struct* self = &engine.scripts.globals();
    std::vector<Value> instances = {kSelf, kOther, kAll, kNoone, kGlobal, kFirstInstance, kFirstInstance + 1, 999999};
    for (Instance* const instance : engine.world.lists.everybody()) {
        instances.push_back(Value::reference(Thing::kInstance, instance->id));
        instances.push_back(instance->id);
        instances.push_back(Value::reference(Thing::kObject, instance->object));
        instances.push_back(instance);
        self = instance;
        if (instances.size() > 40) break;
    }
    check(self->is_instance, "there is an instance");

    const std::vector<Value> others = {true, false, Value::int64(1), Value::int64(-5), Value::int32(2), Value(), "", "2", "two", array, structure, method, Value::pointer(0),
                                       Value::reference(Thing::kSprite, 1), Value::reference(Thing::kObject, 5), Value::reference(Thing::kInstance, kNoone)};
    const std::vector<Value> everything = join(reals, others);

    BothWays both(engine, *self);
    both.run("abs", NUMBERS(abs), reals);
    both.run("sign", NUMBERS(sign), reals);
    both.run("floor", NUMBERS(floor), reals);
    both.run("ceil", NUMBERS(ceil), reals);
    both.run("round", NUMBERS(round), reals);
    both.run("sqr", NUMBERS(sqr), reals);
    both.run("min", NUMBERS(min), reals, reals);
    both.run("min", NUMBERS(min), reals, reals, reals);
    both.run("max", NUMBERS(max), reals, reals);
    both.run("max", NUMBERS(max), reals, reals, reals);
    both.run("clamp", NUMBERS(clamp), reals, reals, reals);
    both.run("lengthdir_x", NUMBERS(lengthdir_x), reals, reals);
    both.run("lengthdir_y", NUMBERS(lengthdir_y), reals, reals);
    both.run("point_distance", NUMBERS(point_distance), few, few, few, few);
    both.run("point_direction", NUMBERS(point_direction), few, few, few, few);
    both.run("random", NUMBERS(random), reals);
    both.run("random_range", NUMBERS(random_range), reals, reals);
    both.run("is_array", VALUES(is_array), everything);
    both.run("is_string", VALUES(is_string), everything);
    both.run("is_struct", VALUES(is_struct), everything);
    both.run("is_array", VALUES(is_array), instances);
    both.run("is_struct", VALUES(is_struct), instances);
    both.run("array_length", VALUES(array_length), everything);
    both.run("ds_list_size", VALUES(ds_list_size), everything);
    both.run("ds_list_find_value", VALUES(ds_list_find_value), everything, everything);
    both.run("ds_grid_get", VALUES(ds_grid_get), everything, everything, everything);

#define TILE(way) [](const Value& tile, const Value& yes) { return Value(native::way(tile.real(), native::yes(yes))); }
    both.run("tile_set_mirror", TILE(tile_set_mirror), reals, everything);
    both.run("tile_set_flip", TILE(tile_set_flip), reals, everything);
    both.run("tile_set_rotate", TILE(tile_set_rotate), reals, everything);

    const auto exists = [self](const Value& whom) { return Value(native::real(native::instance_exists(*self, whom))); };
    const auto exists_asset = [](const Value& whom) { return Value(native::real(native::instance_exists(native::Asset{whom.reference().thing, whom.reference().number}))); };
    std::vector<Value> assets;
    for (const Value& one : join(instances, others)) {
        if (one.is_reference()) assets.push_back(one);
    }
    for (int object = 0; object < static_cast<int>(engine.game.objects.size()); object++) assets.push_back(Value::reference(Thing::kObject, object));
    const std::vector<Value> whoever = join(join(instances, everything), assets);
    for (int round = 0; round < 3; round++) {
        both.run("instance_exists", exists, whoever);
        both.run("instance_exists", exists_asset, assets);
        for (Instance* const instance : engine.world.lists.everybody()) {  // half of them go to sleep, then some are destroyed
            if (round == 0 && instance->id % 2 == 0) engine.world.put_to_sleep(*instance);
            if (round == 1 && instance->id % 3 == 0) engine.world.destroy(*instance, false);
        }
    }
}

}  // namespace

int main(int count, char** arguments) {
    if (count < 3) return printf("what to do is at the top of tests/native_direct.cpp\n"), 2;
    for (const bool is_first : {true, false}) {
        TestEngine test;
        if (!test.open(arguments[1], arguments[2])) return 1;
        if (is_first) compare_all_ways(test);
        remember(*test.engine, is_first);
    }
    return result();
}
