// The values of the scripts and their memory: counting, circles, shapes, instances, texts, comparisons and JSON. Needs no game.
//
//   test_script_values
#include <algorithm>
#include <cmath>
#include <limits>
#include <string>
#include <vector>

#include "core/zip.h"
#include "script/array.h"
#include "script/convert.h"
#include "script/instance.h"
#include "script/json.h"
#include "script/memory.h"
#include "script/method.h"
#include "script/packed.h"
#include "script/struct.h"
#include "script/text.h"
#include "script/variables.h"
#include "tests/files.h"

using namespace beyond;

namespace {

Failures failures;

template <typename A, typename B>
void same(const A& ours, const B& expected, const std::string& what) {
    if (ours == expected) return;
    std::string text = what;
    if constexpr (std::is_arithmetic_v<A>) text += ": " + std::to_string(ours) + " instead of " + std::to_string(expected);
    else text += ": \"" + std::string(ours) + "\" instead of \"" + std::string(expected) + "\"";
    failures.check(false, text);
}

// --- Counting --------------------------------------------------------------------------------------------------------

void try_counting() {
    Memory memory;
    {
        Ref<Text> text = make_text("Link");
        same(text->references, 1u, "a new text");
        Value first = text, second = first;
        same(text->references, 3u, "a text in two values");
        first = 5;
        second = std::move(first);
        same(text->references, 1u, "a text that nobody uses any more");
        same(first.is_undefined(), true, "a value that was moved away");
        second = second;
        same(second.real(), 5.0, "a value given to itself");
    }
    {
        Ref<Array> array = memory.make_array(3);
        same(array->values[2].real(), 0.0, "a new array");
        array->grow_to(5) = "end";
        same(array->values.size(), size_t{6}, "an array that has grown");
        same(array->values[4].real(), 0.0, "a place between");
        Value value = array;
        same(value.array() == array.get(), true, "the same array");
        same(value.structure() == nullptr && value.text() == nullptr && value.method() == nullptr, true, "an array is nothing else");
        array->values.push_back(memory.make_array());
        same(memory.count(), size_t{2}, "two arrays");
    }
    same(memory.count(), size_t{0}, "all arrays are gone");

    // A chain that is longer than the program's own stack could follow.
    Value chain;
    for (int n = 0; n < 1000000; n++) {
        Ref<Array> next = memory.make_array();
        next->values.push_back(std::move(chain));
        chain = std::move(next);
    }
    chain = {};
    same(memory.count(), size_t{0}, "a long chain is gone");
}

// --- Circles ---------------------------------------------------------------------------------------------------------

// A struct with a method that is bound to it, as every constructor with functions makes them.
Ref<Struct> make_circle(Memory& memory) {
    Ref<Struct> made = memory.make_struct();
    made->set("run", memory.make_method(made, 1));
    made->set("list", memory.make_array(2));
    return made;
}

void try_circles() {
    Memory memory;
    {
        const Ref<Struct> held = make_circle(memory);
        make_circle(memory);
        make_circle(memory);
        same(memory.count(), size_t{9}, "three circles");
        same(memory.unsettled(), size_t{9}, "that nobody has looked at");
        same(memory.collect(), size_t{6}, "two of them are lost");
        same(memory.collect(), size_t{0}, "nothing else is");
        same(memory.unsettled(), size_t{0}, "and what is left has settled");
        same(held->size(), size_t{2}, "the one that is held has kept its content");
        same(held->find("run")->method()->self.structure() == held.get(), true, "and its method");
    }
    same(memory.count(), size_t{3}, "the last circle is lost now");
    same(memory.collect(), size_t{0}, "but it has settled");
    same(memory.collect_everything(), size_t{3}, "so only a look at everything finds it");
    same(memory.count(), size_t{0}, "then all is gone");

    // Whatever a circle holds goes with it, whatever else holds stays.
    Ref<Array> outside = memory.make_array(1);
    {
        const Ref<Array> circle = memory.make_array();
        circle->values.push_back(circle);
        circle->values.push_back(outside);
        circle->values.push_back(memory.make_struct());
    }
    same(memory.collect(), size_t{2}, "an array that holds itself, and what it holds");
    same(outside->references, 1u, "what is held from outside");

    // Those that have settled stand first in the memory's list. They go in any order, among new ones.
    TestDice dice;
    std::vector<Value> all;
    for (int round = 0; round < 300; round++) {
        for (size_t n = dice.below(60); n > 0; n--) {
            if (dice.below(4) == 0) all.push_back(make_circle(memory));
            else all.push_back(memory.make_array(dice.below(3)));
        }
        for (size_t n = dice.below(60); n > 0 && !all.empty(); n--) {
            const size_t place = dice.below(all.size());
            std::swap(all[place], all.back());
            all.pop_back();
        }
        if (round % 7 == 0) memory.collect();
        if (round % 31 == 0) memory.settle();
        if (round % 53 == 0) memory.collect_everything();
    }
    memory.collect_everything();
    size_t expected = 1;
    for (const Value& value : all) {
        expected += value.structure() ? 3 : 1;
        if (value.structure()) same(value.structure()->size(), size_t{2}, "a circle that is still used");
    }
    same(memory.count(), expected, "what is left after many rounds");
    all.clear();
    memory.collect_everything();
    same(memory.count(), size_t{1}, "and at the end");
}

// --- Structs and shapes ----------------------------------------------------------------------------------------------

std::string names_of(const Struct& structure) {
    std::string names;
    for (size_t place = 0; place < structure.size(); place++) names += (place > 0 ? " " : "") + std::string(structure.name(place));
    return names;
}

void try_structs() {
    Memory memory;
    const Ref<Struct> point = memory.make_struct(), other = memory.make_struct();
    for (const char* name : {"zeta", "alpha", "x"}) point->set(name, 1), other->set(name, 2);
    same(point->shape == other->shape, true, "the same names in the same order share a shape");
    same(names_of(*point), std::string("zeta alpha x"), "the order of names");
    point->set("alpha", 7);
    same(point->get("alpha").real() + other->get("alpha").real(), 9.0, "each has its own values");
    same(point->find("nothing") == nullptr && point->get("nothing").is_undefined(), true, "a name that is not there");
    other->set("y", 3);
    same(point->shape == other->shape, false, "one more name is another shape");
    point->set("z", 3);
    same(other->find("z") == nullptr && point->find("y") == nullptr, true, "two shapes that part");

    same(point->remove(memory.names.number("alpha")), true, "a name is removed");
    same(point->remove(memory.names.number("alpha")), false, "it was there only once");
    same(names_of(*point), std::string("zeta x z"), "the others stay in order");
    same(names_of(*other), std::string("zeta alpha x y"), "and those of the other struct");
    const uint32_t before = point->shape_number;
    point->set("w", 4);
    same(point->get("w").real(), 4.0, "a struct with a shape of its own grows");
    same(point->shape_number, before, "which changes nothing for those who know where the others are");
    point->clear();
    same(point->size(), size_t{0}, "an empty struct");

    // Many names, and some of them go again.
    const Ref<Struct> many = memory.make_struct();
    for (int n = 0; n < 500; n++) many->set("key" + std::to_string(n), n);
    for (int n = 0; n < 500; n += 3) many->remove(memory.names.number("key" + std::to_string(n)));
    int wrong = 0;
    for (int n = 0; n < 500; n++) {
        const Value value = many->get("key" + std::to_string(n));
        wrong += n % 3 == 0 ? !value.is_undefined() : value.real() != n;
    }
    same(wrong, 0, "a large struct");

    // Copies are plain, also those of a struct that has lost variables.
    const Ref<Struct> copy = memory.make_copy(*other), late_copy = memory.make_copy(*many);
    same(names_of(*copy), names_of(*other), "the names of a copy");
    copy->set("x", 50);
    same(other->get("x").real(), 2.0, "a copy has its own values");
    same(late_copy->size(), many->size(), "a copy of a struct with a shape of its own");
    Origin origin;
    origin.name = "Point";
    const Ref<Struct> made = memory.make_struct(memory.shapes.empty(&origin));
    made->set("x", 1);
    same(made->origin()->name, std::string_view("Point"), "the constructor of a struct");
    same(memory.make_copy(*made)->origin() == nullptr, true, "a copy has none");

    const Ref<Instance> instance = memory.make_instance(3), second = memory.make_instance(3);
    instance->set("hp", 5);
    second->set("hp", 6);
    same(instance->shape == second->shape && instance->shape != copy->shape, true, "instances of an object share their shapes");
    same(Value(instance).instance() == instance.get() && Value(copy).instance() == nullptr, true, "an instance is a struct, too");

    // A script could make structs with ever new names. That must not fill the memory with shapes.
    for (int n = 0; n < 60000; n++) {
        const Ref<Struct> single = memory.make_struct();
        single->set("only" + std::to_string(n), n);
        single->set("size", 2);
        if (n % 10000 == 9999) same(single->get("only" + std::to_string(n)).real() + single->get("size").real(), n + 2.0, "a struct with a new name");
    }
}

// --- Instances -------------------------------------------------------------------------------------------------------

struct World final : Instances {
    Instance* first(int) override { return nullptr; }
    void list(int, std::vector<Instance*>&) override {}
    void look_at_all() {
        for (Instance* instance : changed) instance->changed = 0;
        changed.clear();
    }
};

void try_instances() {
    Memory memory;
    World world;
    const Name x = memory.names.number("x");
    const OwnVariables own(memory.names);
    {
        const Ref<Instance> instance = memory.make_instance(3);
        instance->id = kFirstInstance;
        write_field(*own.find(x), *instance, &world, 5);
        same(world.changed.size(), size_t{0}, "an instance that the world does not know yet");
        world.add(*instance);
        same(world.changed.size(), size_t{1}, "a new instance has changed");
        world.look_at_all();
        write_field(*own.find(x), *instance, &world, 6);
        write_field(*own.find(x), *instance, &world, 7);
        same(world.changed.size(), size_t{1}, "an instance that has moved twice");
        same(instance->changed, uint8_t{kMoved}, "what has changed");
        world.remove(*instance);
        same(world.changed.size(), size_t{0}, "an instance that was removed");
        write_field(*own.find(x), *instance, &world, 8);
        world.look_at_all();
        same(world.changed.size(), size_t{0}, "one that a script goes on moving after that");
    }

    // Many of them, in any order. Numbers go up like in the game, with gaps.
    TestDice dice;
    std::vector<Ref<Instance>> all;
    std::vector<int> gone;
    int id = kFirstInstance;
    for (int round = 0; round < 20000; round++) {
        if (dice.below(5) > 1 || all.empty()) {
            all.push_back(memory.make_instance(1));
            all.back()->id = id += 1 + static_cast<int>(dice.below(3)) * 255;
            world.add(*all.back());
        } else {
            std::swap(all[dice.below(all.size())], all.back());
            gone.push_back(all.back()->id);
            world.remove(*all.back());
            all.pop_back();
        }
        if (dice.below(100) == 0) world.look_at_all();
    }
    size_t found = 0, wrongly = 0;
    for (const Ref<Instance>& instance : all) found += world.find(instance->id) == instance.get();
    for (const int number : gone) wrongly += world.find(number) != nullptr;
    same(found, all.size(), "all instances are found");
    same(wrongly, size_t{0}, "those that are gone are not");
    for (const Instance* instance : world.changed) found -= world.find(instance->id) == instance;
    same(all.size() - found, world.changed.size(), "the changed ones are all there");
}

// --- Texts -----------------------------------------------------------------------------------------------------------

void try_texts() {
    const Ref<Text> plain = make_text("Link"), other = make_text("h\xC3\xA4llo\xE2\x82\xAC");
    same(plain->is_plain(), true, "a plain text");
    same(other->characters(), 6, "characters of more than a byte");
    same(other->size, 9u, "and their bytes");
    same(join("ab", *plain)->view(), std::string_view("abLink"), "two texts in one");
    same(strlen(plain->data()), size_t{4}, "a 0 stands at the end");
    same(empty_text().size, 0u, "the empty text");
    same(make_text(std::string_view("a\0b", 3))->size, 3u, "a 0 within a text");
    constexpr const char* kLetters[] = {"a", "\xC3\xA4", "\xE2\x82\xAC", "\xF0\x9F\x98\x80"};
    std::string mixed;
    for (int n = 0; n < 60; n++) {
        same(make_text(mixed)->characters(), n, "characters of a longer text");
        mixed += kLetters[n * n % 7 % 4];
    }

    Memory memory;
    const Name name = memory.names.number("some_name");
    same(memory.names.number(*make_text("some_name")) == name, true, "the number of a name");
    same(memory.names.text(name), std::string_view("some_name"), "and its text");
    same(memory.names.number(*memory.names.shared_text(name)) == name, true, "the text of a name knows its number");
}

// --- Comparing and converting ----------------------------------------------------------------------------------------

void try_comparisons() {
    constexpr double kNan = std::numeric_limits<double>::quiet_NaN(), kInfinity = std::numeric_limits<double>::infinity();
    Memory memory;
    const Value array = memory.make_array(), same_array = array;
    const struct {
        Value a, b;
        Order order;
        const char* what;
    } cases[] = {
        {1, 1.000001, Order::kEqual, "within the epsilon"},
        {1, 1.1, Order::kLess, "two reals"},
        {kInfinity, kInfinity, Order::kEqual, "infinity"},
        {-kInfinity, kInfinity, Order::kLess, "both infinities"},
        {kNan, kNan, Order::kGreater, "nan and nan"},
        {kNan, 1, Order::kUnordered, "nan and a number"},
        {"nan", 1, Order::kUnordered, "the text nan and a number"},
        {Value::int64(5), Value::int64(6), Order::kLess, "two int64"},
        {Value::int64(int64_t{1} << 60), Value::int64((int64_t{1} << 60) + 1), Order::kLess, "two int64 that a double cannot tell apart"},
        {Value::int64(5), 5.000001, Order::kEqual, "an int64 and a real"},
        {"a", "b", Order::kLess, "two texts"},
        {"B", "a", Order::kLess, "capital letters come first"},
        {"12abc", 12, Order::kEqual, "a text that starts with a number"},
        {3, "2", Order::kGreater, "a real and a text"},
        {"abc", 0, Order::kDifferent, "a text without a number"},
        {Value(), Value(), Order::kEqual, "undefined"},
        {Value(), 0, Order::kDifferent, "undefined and a number"},
        {array, same_array, Order::kEqual, "the same array"},
        {array, memory.make_array(), Order::kDifferent, "two arrays"},
        {Value::reference(Thing::kSprite, 4), Value::reference(Thing::kSprite, 4), Order::kEqual, "the same sprite"},
        {Value::reference(Thing::kSprite, 4), Value::reference(Thing::kSound, 4), Order::kDifferent, "a sprite and a sound"},
        {Value::reference(Thing::kSprite, 4), 4, Order::kEqual, "a sprite and its number"},
        {true, 1, Order::kEqual, "true and 1"},
    };
    for (const auto& one : cases) {
        failures.check(compare(one.a, one.b, 0.00001) == one.order, std::string("comparing ") + one.what);
        const Order turned = one.order == Order::kLess ? Order::kGreater : one.order == Order::kGreater && one.a.kind() != one.b.kind() ? Order::kLess : one.order;
        failures.check(compare(one.b, one.a, 0.00001) == turned, std::string("comparing backwards ") + one.what);
    }
    same(is_match("true", true, 0) && is_match("1", true, 0) && !is_match("yes", true, 0), true, "searching for a bool among texts");

    const struct {
        Value value;
        bool truth;
        const char *text, *kind;
    } kinds[] = {
        {0.5, false, "0.50", "number"},
        {0.51, true, "0.51", "number"},
        {-3, false, "-3", "number"},
        {true, true, "1", "bool"},
        {Value::int32(7), true, "7", "int32"},
        {Value::int64(-9), false, "-9", "int64"},
        {Value(), false, "undefined", "undefined"},
        {"true", true, "true", "string"},
        {"0.2", false, "0.2", "string"},
        {array, true, "[  ]", "array"},
        {memory.make_struct(), true, "{  }", "struct"},
        {Value::reference(Thing::kSprite, 41), true, "ref sprite 41", "ref"},
        {Value::pointer(0), false, "0x0", "ptr"},
    };
    for (const auto& one : kinds) {
        same(is_true(one.value), one.truth, std::string("the truth of ") + one.text);
        same(to_text(one.value), std::string(one.text), "a value as text");
        same(std::string(kind_name(one.value)), std::string(one.kind), "the name of its kind");
    }
    const Ref<Struct> circle = memory.make_struct();
    circle->set("me", circle);
    failures.check(to_text(circle).size() < 1000, "a struct that holds itself as text");
    circle->clear();

    same(cut_to_int32(-3.9), -3, "cutting");
    same(cut_to_int32(1e20), INT32_MAX, "cutting something large");
    same(cut_to_int32(kNan), 0, "cutting nan");
    same(cut_to_int64(-1e30), INT64_MIN, "cutting something very low");
}

// --- JSON ------------------------------------------------------------------------------------------------------------

std::string read(Memory& memory, std::string_view json, Value& value) {
    std::string error;
    value = {};
    return read_json(memory, *make_text(json), value, error) ? "" : error;
}
std::string write(const Value& value, bool pretty = false) {
    std::string json;
    return write_json(value, pretty, json) ? json : "no end";
}
// The same in parts of so many characters.
std::string read_in_parts(Memory& memory, const std::string& json, size_t characters, Value& value) {
    JsonReader reader(memory, json);
    while (reader.read(characters)) {}
    std::string error;
    value = {};
    return reader.finish(value, error) ? "" : error;
}
// The bytes for a file, none if the value is small or not packed any more.
std::vector<uint8_t> file_of(const Memory& memory, const Value& value) {
    const std::shared_ptr<const Packed> packed = memory.find_packed(value);
    if (!packed) return {};
    PackedWriter writer(packed);
    while (writer.work()) {}
    return writer.finish();
}
// Makes the value of such a file, which begins at a place in it.
bool take_file(Memory& memory, const std::vector<uint8_t>& file, size_t begin, Value& value) {
    PackedReader reader(memory, file, begin);
    while (reader.work()) {}
    return reader.finish(value);
}
// What comes out when a text is read and written again.
std::string again(Memory& memory, std::string_view json) {
    Value value;
    const std::string error = read(memory, json, value);
    return error.empty() ? write(value) : error;
}

Value make_random(Memory& memory, TestDice& dice, int depth) {
    switch (dice.below(depth > 5 ? 7 : 10)) {
        case 0: return {};
        case 1: return dice.below(2) == 0;
        case 2: return static_cast<int32_t>(dice.roll());
        case 3: return static_cast<double>(static_cast<int32_t>(dice.roll())) / 1024;
        case 4: return static_cast<int>(dice.below(300)) - 20;
        case 5: return "text " + std::to_string(dice.below(50));
        case 6: return std::string(dice.below(30), static_cast<char>(1 + dice.below(126)));
        case 7: {
            const Ref<Struct> made = memory.make_struct();
            for (size_t n = dice.below(12); n > 0; n--) made->set("name" + std::to_string(dice.below(20)), make_random(memory, dice, depth + 1));
            return made;
        }
        default: {
            const Ref<Array> made = memory.make_array();
            for (size_t n = dice.below(depth == 0 ? 100 : 12); n > 0; n--) made->values.push_back(make_random(memory, dice, depth + 1));
            return made;
        }
    }
}

// The file of a value that is large enough for some blocks. `json` is what it was made of.
void try_file(const Memory& memory, const Value& value, const std::string& json) {
    const std::vector<uint8_t> file = file_of(memory, value);
    failures.check(memory.find_packed(value)->size > 2 << 16 && file.size() < json.size() / 20, "it fills three blocks, and little of a file");
    std::vector<uint8_t> behind(7 + file.size());
    std::copy(file.begin(), file.end(), behind.begin() + 7);
    Memory other;
    Value found;
    same(take_file(other, behind, 7, found), true, "one that begins later in a file");
    same(write(found) == write(value), true, "all of its values");
}

// Whatever stands in such a file: other values may come out, and nothing worse.
void try_strange_files() {
    std::string json = "[0";
    for (int n = 0; n < 60; n++) {
        json += R"(,{"name":"room )" + std::to_string(n % 7) + R"(","place":[)" + std::to_string(n) + R"(,-0.5,true,null],"doors":[[1,70000],{"a":300}]})";
    }
    json += "]";
    TestDice dice;
    int found = 0;
    for (int round = 0; round < 3000; round++) {
        Memory memory, other;
        Value value, strange;
        read(memory, json, value);
        const std::shared_ptr<const Packed> packed = memory.find_packed(value);
        for (size_t changes = 1 + dice.below(4); packed && changes > 0; changes--) {
            packed->bytes[dice.below(packed->size)] = static_cast<uint8_t>(dice.below(round % 2 == 0 ? 10 : 256));
        }
        found += take_file(other, file_of(memory, value), 0, strange) && !write(strange).empty();
    }
    same(found, 3000, "files with strange values");
}

// Such files stay with a player when he gets another version. So their form may only change together with its number: if this fails, raise
// kPackedForm and put the new checksum here.
void try_form() {
    std::string json = R"([null,true,false,0,7,246,247,-1,32767,32768,-32769,2147483647,2147483648,0.5,-0,"a text","a text",{"a":1,"b":[]},{"a":2,"b":{}})";
    for (int n = 0; n < 200; n++) json += "," + std::to_string(n * n * n);
    Memory memory;
    Value value;
    same(read(memory, json + "]", value), std::string(), "all kinds of values");
    const std::shared_ptr<const Packed> packed = memory.find_packed(value);
    same(kPackedForm, 3, "the number of the form");
    same(packed ? crc32({packed->bytes.get(), packed->size}) : 0, 1783423259u, "the form");
}

void try_json() {
    Memory memory;
    const char* const cases[][2] = {
        {" [ 1 , -2.5e1,0.1, 123456789012345678 ] ", "[1.0,-25.0,0.10000000000000001,1.2345678901234568e+17]"},
        {"{\"b\":[true,false,null],\"a\":{}}", "{\"b\":[true,false,null],\"a\":{}}"},
        {"\"\\u00e4\\ud83d\\ude00\\n\\/\\t\"", "\"\xC3\xA4\xF0\x9F\x98\x80\\n/\\t\""},
        {"[\"@@nan$$\",\"@@infinity$$\",\"@@-infinity$$\",\"@@else\"]", "[\"@@nan$$\",\"@@infinity$$\",\"@@-infinity$$\",\"@@else\"]"},
        {"{\"a\":1,\"a\":2,\"b\":3}", "{\"a\":1.0,\"b\":3.0}"},
        // Structs that are nearly like the one before.
        {"[{\"a\":1,\"b\":2},{\"a\":3},{\"a\":4,\"b\":5,\"c\":6},{\"b\":7,\"a\":8},{\"a\":9,\"b\":10,\"a\":11}]",
         "[{\"a\":1.0,\"b\":2.0},{\"a\":3.0},{\"a\":4.0,\"b\":5.0,\"c\":6.0},{\"b\":7.0,\"a\":8.0},{\"a\":9.0,\"b\":10.0}]"},
        {"[{\"ab\":1,\"b\":2},{\"a\":3,\"b\":4},{\"\\u0061\":5,\"b\":6},{\"abc\":7},{},{\"ab\":8,\"b\":9}]",
         "[{\"ab\":1.0,\"b\":2.0},{\"a\":3.0,\"b\":4.0},{\"a\":5.0,\"b\":6.0},{\"abc\":7.0},{},{\"ab\":8.0,\"b\":9.0}]"},
        {"-0", "-0.0"},
        {"[1,2", "a , or ] is expected at character 4"},
        {"[1,2] 3", "the end is expected at character 6"},
        {"{\"a\" 1}", "a : is expected at character 5"},
        {"{a:1}", "a name is expected at character 1"},
        {"\"abc", "a text has no end at character 4"},
        {"\"\\x\"", "a \\ without a meaning at character 1"},
        {"truth", "this is no value at character 3"},
        {"1.2.3", "this is no number at character 5"},
        {"", "a value is expected at character 0"},
    };
    Value value;
    for (const auto& [json, expected] : cases) {
        same(again(memory, json), std::string(expected), std::string("reading ") + json);
        const std::string error = read_in_parts(memory, json, 1, value);
        same(error.empty() ? write(value) : error, std::string(expected), std::string("reading it in parts: ") + json);
    }
    read(memory, "[\"@@nan$$\",1]", value);
    same(value.array()->values[0].kind() == Kind::kReal && std::isnan(value.array()->values[0].real()), true, "nan is a number");
    same(again(memory, std::string(128, '[') + std::string(128, ']')).size(), size_t{256}, "arrays inside of each other");
    same(again(memory, std::string(129, '[') + std::string(129, ']')).substr(0, 8), std::string("too many"), "too many of them");
    {
        // A struct that leads back to itself on many ways.
        const Ref<Struct> parent = memory.make_struct(), child = memory.make_struct();
        child->set("parent", parent);
        parent->set("left", child);
        parent->set("right", child);
        same(write(parent), std::string("no end"), "a struct that holds itself");
        same(to_text(parent).size() < 2000, true, "its text ends");
        same(write(memory.make_struct(), true), std::string("{\n}"), "an empty struct");
        parent->clear();
    }

    // Large values, of which most stay packed until they are written. Nobody may be able to tell.
    TestDice dice;
    int kept = 0;
    Memory other_memory;
    Value again_later;
    for (int round = 0; round < 60; round++) {
        const Value made = make_random(memory, dice, 0);
        const std::string json = write(made, round % 2 == 0);
        same(read(memory, json, value), std::string(), "reading what was written");
        if (round % 5 == 0) memory.collect();
        same(read(memory, json, again_later), std::string(), "reading it for a file");
        const std::vector<uint8_t> file = file_of(memory, again_later);
        if (!file.empty()) {
            kept++;
            same(take_file(other_memory, file, 0, again_later), true, "making it of a file");
            same(file_of(other_memory, again_later) == file, true, "a file of what was in a file");
            same(write(again_later, round % 2 == 0), json, "what was in a file");
            for (size_t size = 0; size < file.size(); size += 1 + size / 3) {
                same(take_file(other_memory, {file.begin(), file.begin() + static_cast<ptrdiff_t>(size)}, 0, again_later), false, "making it of a part of a file");
            }
        }
        same(write(value, round % 2 == 0), json, "what was read again");
        // Damaged texts give an error or another value, and nothing worse.
        for (int n = 0; n < 50; n++) {
            std::string damaged = json;
            damaged[dice.below(damaged.size())] = static_cast<char>(dice.below(256));
            if (n % 3 == 0) damaged.resize(dice.below(damaged.size()));
            const std::string error = read(memory, damaged, value);
            const std::string found = error.empty() ? write(value) : error, error_in_parts = read_in_parts(memory, damaged, dice.below(200), value);
            same(error_in_parts.empty() ? write(value) : error_in_parts, found, "a damaged text in parts");
        }
    }

    failures.check(kept >= 10, "only " + std::to_string(kept) + " of them were large enough to be kept");
    again_later = {};

    // Some of it is changed, some never looked at, and some lost in a circle.
    std::string large = "[";
    for (int n = 0; n < 200; n++) {
        large += n > 0 ? "," : "";
        large += "{\"number\":" + std::to_string(n) + ",\"list\":[" + std::string(300, '7') + ",\"" + std::string(300, 'x') + "\",";
        for (int k = 0; k < 150; k++) large += std::to_string(k * 1000) + ",";
        large += "0]}";
    }
    large += "]";
    same(read(memory, large, value), std::string(), "a large text");
    const size_t packed = memory.count();
    failures.check(packed < 250, "large structs stay packed until somebody looks into them");
    try_file(memory, value, large);
    read(memory, large, value);
    Array& array = *value.array();
    array.values[5].structure()->set("number", "changed");
    same(array.values[5].structure()->get("number").text()->view(), std::string_view("changed"), "a struct that was packed can be changed");
    same(array.values[7].structure()->get("list").array()->values.size(), size_t{153}, "an array that was packed");
    same(memory.find_packed(value) == nullptr && memory.find_packed(array.values[9]) == nullptr, true, "now it cannot be written any more");
    array.values[8].structure()->set("me", array.values[8]);
    array.values.erase(array.values.begin() + 8, array.values.begin() + 100);
    memory.collect_everything();
    same(array.values[50].structure()->get("number").real(), 142.0, "one that was not touched");
    value = {};
    memory.collect_everything();
    same(memory.count(), size_t{0}, "nothing is left");
}

}  // namespace

int main() {
    try_counting();
    try_circles();
    try_structs();
    try_instances();
    try_texts();
    try_comparisons();
    try_json();
    try_strange_files();
    try_form();
    printf(failures.count == 0 ? "values, memory, instances, comparisons and JSON are right\n" : "%d mistakes\n", failures.count);
    return failures.count > 0;
}
