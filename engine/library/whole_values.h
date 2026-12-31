// Values of a running game. Containers have numbers in the order we meet them. Their heads travel separately,
// so we can make them all before anything refers to them, including circles.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <limits>
#include <memory>
#include <string>
#include <type_traits>
#include <unordered_map>
#include <vector>

#include "core/bytes.h"
#include "library/engine.h"
#include "library/said.h"
#include "library/whole_state.h"
#include "net/packets.h"
#include "script/code.h"
#include "script/method.h"
#include "script/packed.h"
#include "script/program.h"

namespace beyond {

struct WholeState::Packing {
    enum Stream { kRoots, kHeads, kShapes, kNames, kTexts, kFieldsOf, kContents, kPixels, kStreams };
    static constexpr const char* kStreamNames[kStreams] = {"roots", "heads", "shapes", "names", "texts", "fields", "contents", "pixels"};
    struct Streams {
        std::vector<uint8_t> streams[kStreams];
    };

    Packing(Engine& the_engine, bool does_read) : engine(the_engine), reads(does_read) {
        Program& program = *engine.scripts.program_;
        known.emplace(&engine.scripts.globals(), 0);
        for (auto* list : {&program.routines, &program.own_routines}) {
            for (Routine& routine : *list) {
                routines.push_back(&routine);
                if (routine.origin.statics) known.emplace(routine.origin.statics.get(), static_cast<uint32_t>(routines.size()));
            }
        }
        for (size_t n = 0; n < engine.memory.objects_.size(); n++) objects.emplace(engine.memory.objects_[n].get(), static_cast<int>(n));
    }

    Engine& engine;
    const bool reads;
    std::string error;
    Streams bytes;
    size_t at[kStreams] = {};
    Stream now = kRoots;
    std::vector<Routine*> routines;
    std::unordered_map<const Container*, uint32_t> known;  // the globals and the static variables, which are there from the start
    std::unordered_map<const Origin*, int> objects;

    struct Into {  // another stream for a while
        Packing& packing;
        Stream before;
        Into(Packing& the_packing, Stream stream) : packing(the_packing), before(the_packing.now) { packing.now = stream; }
        ~Into() { packing.now = before; }
    };
    void fail(const std::string& why) {
        if (error.empty()) error = why + " in " + kStreamNames[now] + " at " + std::to_string(at[now]);
    }

    // --- Plain data ----------------------------------------------------------------------------------------------------------
    size_t bytes_left = Packets::kLimit;
    size_t values_left = 8 * 1024 * 1024;
    bool allow(size_t size) {
        if (size > values_left) fail("too many values");
        if (!error.empty()) return false;
        values_left -= size;
        return true;
    }

    void block(void* thing, size_t size) {
        if (!error.empty()) return;
        if (size > bytes_left) return fail("too many bytes");
        bytes_left -= size;
        if (size == 0) return;
        std::vector<uint8_t>& stream = bytes.streams[now];
        if (!reads) {
            const uint8_t* const from = static_cast<const uint8_t*>(thing);
            stream.insert(stream.end(), from, from + size);
        } else if (stream.size() - at[now] < size) {
            std::memset(thing, 0, size);
            fail("it ends too early");
        } else {
            std::memcpy(thing, stream.data() + at[now], size);
            at[now] += size;
        }
    }
    // A bookmark can follow the player to a machine with a different byte order. Keep the order of the fields.
    template <typename T>
    void fixed(T& thing) {
        if constexpr (kLittleEndian || sizeof(T) == 1) {
            block(&thing, sizeof thing);
        } else if constexpr (std::is_arithmetic_v<T> || std::is_enum_v<T>) {
            uint8_t bytes_of_thing[sizeof(T)] = {};
            if (!reads) write_little(bytes_of_thing, thing);
            block(bytes_of_thing, sizeof(T));
            if (reads) copy_little<T>(&thing, bytes_of_thing);
        } else if constexpr (std::is_same_v<T, Picture::GuiPlace>) {
            fixed(thing.x), fixed(thing.y), fixed(thing.across), fixed(thing.down);
        } else if constexpr (std::is_same_v<T, Box>) {
            fixed(thing.left), fixed(thing.top), fixed(thing.right), fixed(thing.bottom);
        } else if constexpr (std::is_same_v<T, SearchTree::Told>) {
            fixed(thing.level), fixed(thing.number), fixed(thing.left), fixed(thing.top), fixed(thing.right), fixed(thing.bottom);
        } else if constexpr (std::is_same_v<T, Party::Grudge>) {
            fixed(thing.foe), fixed(thing.last), fixed(thing.strikes), fixed(thing.hated);
        } else {
            for (auto& item : thing) fixed(item);  // alarms and the random number generator
        }
    }
    template <typename T>
    void plain(T& thing) {
        static_assert(std::is_trivially_copyable_v<T>);
        static_assert(!std::is_pointer_v<T>);
        if constexpr (std::is_same_v<T, bool>) {
            uint8_t bit = thing ? 1 : 0;
            block(&bit, 1);
            if (bit > 1) fail("bad flag");
            thing = bit == 1;
        } else {
            fixed(thing);
            if constexpr (std::is_floating_point_v<T>) {
                if (reads && !std::isfinite(thing)) fail("bad number");
            }
        }
    }
    template <typename T, typename... More>
    void plain(T& thing, More&... more) {
        plain(thing);
        plain(more...);
    }
    uint8_t byte(uint8_t code = 0) {
        plain(code);
        return code;
    }
    // Small numbers take one byte.
    void number(uint64_t& number) {
        if (!reads) {
            uint64_t left = number;
            while (left >= 0x80) byte(static_cast<uint8_t>(left | 0x80)), left >>= 7;
            byte(static_cast<uint8_t>(left));
            return;
        }
        number = 0;
        for (int shift = 0; shift < 64; shift += 7) {
            const uint8_t code = byte();
            if (shift == 63 && code > 1) return fail("long number");
            number |= uint64_t{code & 0x7Fu} << shift;
            if (!(code & 0x80)) break;
        }
    }
    template <typename T>
    void whole(T& thing) {
        static_assert(std::is_integral_v<T>);  // an enum has no limits, so that only its 0 would come back
        const int64_t before = static_cast<int64_t>(thing);
        uint64_t turned = static_cast<uint64_t>(before) << 1 ^ static_cast<uint64_t>(before >> 63);
        number(turned);
        if (!reads) return;
        const int64_t value = static_cast<int64_t>(turned >> 1) ^ -static_cast<int64_t>(turned & 1);
        if (value < static_cast<int64_t>(std::numeric_limits<T>::min()) ||
            (value >= 0 && static_cast<uint64_t>(value) > static_cast<uint64_t>(std::numeric_limits<T>::max()))) return fail("number out of range");
        thing = static_cast<T>(value);
    }
    template <typename T, typename... More>
    void whole(T& thing, More&... more) {
        whole(thing);
        whole(more...);
    }
    template <typename List>
    size_t count(List& list, size_t most = 262144) {
        uint64_t size = list.size();
        number(size);
        if (size > most) fail("a list is too long");
        if (!allow(static_cast<size_t>(size))) return 0;
        return static_cast<size_t>(size);
    }
    template <typename T>
    void row(std::vector<T>& entries_in_row) {
        const size_t size = count(entries_in_row, std::min<size_t>(bytes_left / sizeof(T), 4 * 1024 * 1024));
        if (reads) entries_in_row.assign(size, T{});
        if constexpr (std::is_same_v<T, int>) {
            for (int& one : entries_in_row) whole(one);
        } else {
            static_assert(std::is_trivially_copyable_v<T>);
            if constexpr (kLittleEndian || sizeof(T) == 1) block(entries_in_row.data(), size * sizeof(T));
            else for (T& item : entries_in_row) fixed(item);
        }
    }

    // --- Texts, names, shapes --------------------------------------------------------------------------------------------------
    std::vector<Ref<Text>> texts;
    std::unordered_map<uint64_t, Value> said;
    std::unordered_map<std::string_view, uint32_t> text_numbers;
    std::vector<Name> names;
    std::vector<uint32_t> name_numbers;  // by the name, from 1 on
    std::vector<Shape*> shapes;
    std::unordered_map<const Shape*, uint32_t> shape_numbers;

    void text(std::string_view& view) {
        uint64_t place = 0;
        if (!reads) {
            const auto [found, is_new] = text_numbers.emplace(view, static_cast<uint32_t>(text_numbers.size()));
            place = found->second;
            if (is_new) {
                const Into into(*this, kTexts);
                uint64_t size = view.size();
                number(size);
                block(const_cast<char*>(view.data()), view.size());
            }
        }
        number(place);
        if (reads) view = text_at(place)->view();
    }
    void text(std::string& text_of) {
        std::string_view view = text_of;
        text(view);
        if (reads) text_of = std::string(view);
    }
    // While reading they come in the order of their numbers.
    Ref<Text> empty = make_text("");
    const Ref<Text>& text_at(uint64_t place) {
        if (place >= 262144) {
            fail("too many texts");
            return empty;
        }
        while (texts.size() <= place && error.empty()) {
            const Into into(*this, kTexts);
            uint64_t size = 0;
            number(size);
            if (size > 4 * 1024 * 1024 || bytes.streams[kTexts].size() - at[kTexts] < size) {
                fail("a text is missing");
                return empty;
            }
            if (!error.empty()) return empty;
            texts.push_back(make_text({reinterpret_cast<const char*>(bytes.streams[kTexts].data() + at[kTexts]), static_cast<size_t>(size)}));
            at[kTexts] += static_cast<size_t>(size);
        }
        if (texts.size() <= place) return empty;
        return texts[static_cast<size_t>(place)];
    }
    void name(Name& name_of) {
        uint64_t place = 0;
        if (!reads) {
            const size_t own = static_cast<uint32_t>(name_of);
            if (own >= name_numbers.size()) name_numbers.resize(own + 1000, 0);
            if (name_numbers[own] == 0) {
                names.push_back(name_of);
                name_numbers[own] = static_cast<uint32_t>(names.size());
                const Into into(*this, kNames);
                std::string_view view = engine.memory.names.text(name_of);
                text(view);
            }
            place = name_numbers[own] - 1;
        }
        number(place);
        if (!reads) return;
        if (place >= 65536) return fail("too many names");
        while (names.size() <= place && error.empty()) {
            const Into into(*this, kNames);
            std::string_view view;
            text(view);
            if (view.empty() || view.size() > 1024) return fail("bad name");
            names.push_back(engine.memory.names.number(view));
        }
        name_of = place < names.size() ? names[static_cast<size_t>(place)] : kNoName;
    }
    void origin(const Origin*& of) {  // 0: none, 1: an object with its number, 2: a function
        uint64_t code = 0;
        int64_t which = 0;
        if (!reads && of) {
            const auto found = objects.find(of);
            code = found != objects.end() ? 1 : 2;
            which = found != objects.end() ? found->second : of->function;
        }
        number(code);
        if (code == 0) {
            of = nullptr;
            return;
        }
        whole(which);
        if (!reads) return;
        if (which < 0 || which > INT32_MAX || code > 2) return fail("bad origin");
        if (code == 1) {
            if (static_cast<size_t>(which) > engine.game.objects.size()) return fail("bad object");
            auto& all = engine.memory.objects_;
            while (all.size() <= static_cast<size_t>(which)) all.push_back(std::make_unique<Origin>());
            of = all[static_cast<size_t>(which)].get();
        } else {
            Routine* const routine = engine.scripts.program_->routine_of(static_cast<int>(which));
            if (!routine) fail("there is no such function");
            of = routine ? &routine->origin : nullptr;
        }
    }
    void shape(Shape*& of) {
        uint64_t place = 0;
        if (!reads) {
            const auto [found, is_new] = shape_numbers.emplace(of, static_cast<uint32_t>(shape_numbers.size()));
            place = found->second;
            if (is_new) {
                const Into into(*this, kShapes);
                const Origin* from = of->origin();
                origin(from);
                uint64_t size = of->size();
                number(size);
                for (size_t n = 0; n < size; n++) {
                    Name one = of->name(n);
                    name(one);
                }
            }
        }
        number(place);
        if (!reads) return;
        if (place >= 131072) return fail("too many shapes");
        while (shapes.size() <= place && error.empty()) {
            const Into into(*this, kShapes);
            const Origin* from = nullptr;
            origin(from);
            uint64_t size = 0;
            number(size);
            if (size > 65536 || !allow(static_cast<size_t>(size))) return fail("bad shape");
            Shape* made_of = &engine.memory.shapes.empty(from);
            for (size_t n = 0; n < size && error.empty(); n++) {
                Name one = kNoName;
                name(one);
                if (!error.empty() || made_of->find(one) >= 0) return fail("duplicate field");
                made_of = &engine.memory.shapes.add(*made_of, one);
            }
            shapes.push_back(made_of);
        }
        if (place >= shapes.size()) return;
        of = shapes[static_cast<size_t>(place)];
        if (of->is_single()) of = &engine.memory.shapes.separate(*of);  // each struct has one for itself
    }

    // --- Containers ----------------------------------------------------------------------------------------------------------------
    enum Head : uint8_t { kArrayHead, kStructHead, kMethodHead, kInstanceHead, kPackedArray, kPackedStruct, kKnownHead };
    std::vector<uint32_t> seen;     // writing: by the place in the memory, from 1 on
    std::vector<Container*> things;
    std::vector<Value> made;        // reading: holds them
    Packs packs;

    uint32_t number_of(Container& container) {
        uint32_t& known_as = seen[container.place_];
        if (known_as == 0) {
            things.push_back(&container);
            known_as = static_cast<uint32_t>(things.size());
            write_head(container);
        }
        return known_as - 1;
    }
    void write_head(Container& container) {
        const Into into(*this, kHeads);
        if (container.is_packed) {
            byte(container.kind == Kind::kArray ? kPackedArray : kPackedStruct);
            const Memory::PackedPlace& from = engine.memory.packed_.find(&container)->second;
            uint64_t pack = 0;
            while (pack < packs.size() && packs[static_cast<size_t>(pack)] != from.packed) pack++;
            number(pack);
            if (pack == packs.size()) {
                size_t size = from.packed->size;  // enough to find it again
                whole(size);
                packs.push_back(from.packed);
            }
            uint64_t place = from.place;
            number(place);
            return;
        }
        if (container.kind == Kind::kArray) {
            byte(kArrayHead);
            count(static_cast<Array&>(container).values);
        } else if (container.kind == Kind::kMethod) {
            byte(kMethodHead);
            whole(static_cast<Method&>(container).function);
        } else {
            Struct& structure = static_cast<Struct&>(container);
            const auto found = structure.keeps_places ? known.find(&container) : known.end();
            byte(found != known.end() ? kKnownHead : structure.is_instance ? kInstanceHead : kStructHead);
            if (found != known.end()) return whole(found->second);
            if (structure.is_instance) whole(static_cast<Instance&>(structure).object);
            shape(structure.shape);
        }
    }
    void make_things(const Packs& kept) {
        const Into into(*this, kHeads);
        Memory& memory = engine.memory;
        while (at[kHeads] < bytes.streams[kHeads].size() && error.empty()) {
            if (things.size() >= 524288) return fail("too many containers");
            const uint8_t head = byte();
            Value value;
            Container* container = nullptr;
            if (head == kArrayHead) {
                std::vector<Value> nothing;
                const size_t size = count(nothing, 4 * 1024 * 1024);
                Ref<Array> array = memory.make_array();
                array->values.resize(size);
                container = array.get();
                value = array;
            } else if (head == kStructHead || head == kInstanceHead) {
                int object = -1;
                if (head == kInstanceHead) {
                    whole(object);
                    if (!engine.world.lists.is_object(object)) return fail("unknown object");
                }
                Shape* of = nullptr;
                shape(of);
                if (!of || !allow(of->size())) return fail("unknown shape");
                Ref<Struct> structure;
                if (head == kStructHead) {
                    structure = memory.make_struct(*of);
                } else {
                    Ref<Instance> instance = memory.make_instance(object);
                    structure = Ref<Struct>(instance.get());
                    structure->shape = of;
                    structure->shape_number = of->number();
                }
                structure->values.resize(of->size());
                container = structure.get();
                value = structure;
            } else if (head == kMethodHead) {
                int function = 0;
                whole(function);
                if (function < 0 || engine.scripts.function_name(function).empty()) return fail("unknown method");
                Ref<Method> method = memory.make_method(Value(), function);
                container = method.get();
                value = method;
            } else if (head == kPackedArray || head == kPackedStruct) {
                uint64_t pack = 0, place = 0;
                number(pack);
                if (pack == packs.size()) {
                    size_t size = 0;
                    whole(size);
                    packs.push_back(find_pack(size, kept));
                }
                number(place);
                const auto source_pack = pack < packs.size() ? packs[static_cast<size_t>(pack)] : nullptr;
                if (!source_pack) return fail("the large data are not there");
                if (place >= source_pack->size || source_pack->bytes[static_cast<size_t>(place)] != (head == kPackedArray ? 7 : 8)) return fail("bad packed place");
                value = memory.make_packed(head == kPackedArray ? Kind::kArray : Kind::kStruct, source_pack, static_cast<size_t>(place));
                container = static_cast<Container*>(value.slot().counted);
            } else {
                uint32_t which = 0;
                whole(which);
                if (head != kKnownHead || which > routines.size()) return fail("unknown static");
                if (which > 0 && !routines[which - 1]->origin.statics) {  // the interpreter makes them when it comes to the function
                    routines[which - 1]->origin.statics = memory.make_struct();
                    routines[which - 1]->origin.statics->keeps_places = true;
                }
                Struct& structure = which == 0 ? engine.scripts.globals() : *routines[which - 1]->origin.statics;
                container = &structure;
                value = Value(&structure);
            }
            things.push_back(container);
            made.push_back(std::move(value));
        }
    }
    std::shared_ptr<const Packed> find_pack(size_t size, const Packs& kept) {
        // The last room plan may have been opened while away. Then none of its pack is left in memory.
        for (const auto& pack : kept) {
            if (pack->size == size) return pack;
        }
        for (const auto& [container, from] : engine.memory.packed_) {
            if (from.packed->size == size) return from.packed;
        }
        return nullptr;
    }

    enum Tag : uint8_t { kNothing, kUnsetTag, kReal, kFloat, kWhole, kNo, kYes, kInt32, kInt64, kPointer, kReferenceTag, kTextTag, kContainerTag, kSaidTag, kSmall = 16 };
    static constexpr int kSmallest = 256 - kSmall;
    void value(Value& value) {
        if (!reads) {
            const Slot& slot = value.slot();
            switch (slot.kind) {
                case Kind::kReal: {
                    double real = slot.real;
                    const double cut = real > -2e9 && real < 2e9 ? static_cast<double>(static_cast<int32_t>(real)) : 0;
                    if (cut == real && !(real == 0 && std::signbit(real))) {
                        if (real >= 0 && real < kSmallest) {
                            byte(static_cast<uint8_t>(kSmall + static_cast<int>(real)));
                            return;
                        }
                        byte(kWhole);
                        int32_t whole_part = static_cast<int32_t>(real);
                        return whole(whole_part);
                    }
                    float less = static_cast<float>(real);
                    const double again = less;
                    if (std::memcmp(&again, &real, 8) == 0) return byte(kFloat), plain(less);
                    byte(kReal);
                    return plain(real);
                }
                case Kind::kBool: byte(slot.real != 0 ? kYes : kNo); return;
                case Kind::kInt32: {
                    int32_t part = static_cast<int32_t>(slot.real);
                    byte(kInt32);
                    return whole(part);
                }
                case Kind::kInt64:
                case Kind::kPointer: {
                    int64_t part = slot.whole;
                    if (slot.kind == Kind::kPointer && part != 0) return fail("a pointer");
                    byte(slot.kind == Kind::kInt64 ? kInt64 : kPointer);
                    return whole(part);
                }
                case Kind::kUndefined: byte(kNothing); return;
                case Kind::kUnset: byte(kUnsetTag); return;
                case Kind::kReference: {
                    Reference reference = slot.reference;
                    byte(kReferenceTag);
                    int32_t thing = static_cast<int32_t>(reference.thing);
                    return whole(thing, reference.number);
                }
                case Kind::kText: {
                    // Two equal strings may answer differently when a shop asks for the price.
                    const auto from = slot.text->origin();
                    byte(from.empty() ? kTextTag : kSaidTag);
                    std::string_view view = from.empty() ? slot.text->view() : from;
                    return text(view);
                }
                default: {
                    uint64_t place = number_of(*static_cast<Container*>(slot.counted));
                    byte(kContainerTag);
                    return number(place);
                }
            }
        }
        const uint8_t tag = byte();
        if (tag >= kSmall) {
            value = Value(static_cast<double>(tag - kSmall));
            return;
        }
        switch (tag) {
            case kNothing: value = Value(); break;
            case kUnsetTag: value = Value::unset(); break;
            case kReal: {
                double real = 0;
                fixed(real);  // scripts also use infinity
                value = Value(real);
                break;
            }
            case kFloat: {
                float real = 0;
                fixed(real);  // scripts also use infinity
                value = Value(static_cast<double>(real));
                break;
            }
            case kWhole: {
                int32_t part = 0;
                whole(part);
                value = Value(static_cast<double>(part));
                break;
            }
            case kNo: value = Value(false); break;
            case kYes: value = Value(true); break;
            case kInt32: {
                int32_t part = 0;
                whole(part);
                value = Value::int32(part);
                break;
            }
            case kInt64:
            case kPointer: {
                int64_t part = 0;
                whole(part);
                if (tag == kPointer && part != 0) return fail("a pointer");
                value = tag == kInt64 ? Value::int64(part) : Value::pointer(part);
                break;
            }
            case kReferenceTag: {
                int32_t thing = 0, which = 0;
                whole(thing, which);
                if ((thing < 0 || thing > 10) && thing != 14 && thing != 100 && thing != 101) return fail("bad reference");
                if (thing == 5 && (which < 0 || engine.scripts.function_name(which).empty())) return fail("bad script");
                value = Value::reference(static_cast<Thing>(thing), which);
                break;
            }
            case kTextTag:
            case kSaidTag: {
                uint64_t place = 0;
                number(place);
                const auto& stored = text_at(place);
                if (tag == kTextTag) value = Value(stored);
                else {
                    auto& word = said[place];
                    if (word.is_undefined()) {
                        word = say_from_copy(engine, stored->view());
                        if (!word.text() || word.text()->size > bytes_left) return fail("bad offer or message");
                        bytes_left -= word.text()->size;
                    }
                    value = word;
                }
                break;
            }
            case kContainerTag: {
                uint64_t place = 0;
                number(place);
                if (place < made.size()) value = made[static_cast<size_t>(place)];
                else fail("a thing is missing");
                break;
            }
            default: fail("what is this value?");
        }
    }
    template <typename List>
    void values(List& list) {
        const size_t size = count(list, 4 * 1024 * 1024);
        if (reads) list.clear(), list.resize(size);
        for (Value& one : list) value(one);
    }

    void content(Container& container) {
        if (container.is_packed) return;
        if (container.kind == Kind::kArray) {
            for (Value& one : static_cast<Array&>(container).values) value(one);
        } else if (container.kind == Kind::kMethod) {
            value(static_cast<Method&>(container).self);
        } else {
            Struct& structure = static_cast<Struct&>(container);
            if (structure.keeps_places) return by_name(structure);
            if (structure.is_instance) {
                const Into into(*this, kFieldsOf);
                Instance& i = static_cast<Instance&>(structure);
                const int object = i.object;
                plain(i.id, i.object, i.x, i.y, i.xstart, i.ystart, i.xprevious, i.yprevious, i.motion.hspeed, i.motion.vspeed, i.motion.speed,
                      i.motion.direction, i.friction, i.gravity, i.gravity_direction,
                      i.sprite, i.mask, i.image_index, i.image_speed, i.image_xscale, i.image_yscale, i.image_angle, i.image_alpha, i.image_blend,
                      i.depth, i.layer, i.visible, i.solid, i.persistent, i.alarm, i.active, i.listed, i.changed, i.destroyed, i.places, i.joined,
                      i.lies_on, i.element, i.body, i.bearer);
                if (i.object != object || i.id < kFirstInstance || i.id > 1000000000 || i.bearer < -1 || i.bearer >= engine.world.party.places() ||
                    i.body < -1 || i.body >= static_cast<int>(engine.world.bodies.known_.size()) ||
                    i.sprite >= static_cast<int>(engine.world.sprites.sprites_.size()) || i.mask >= static_cast<int>(engine.world.sprites.sprites_.size()))
                    return fail("bad instance");
            }
            for (Value& one : structure.values) value(one);
        }
    }
    // Instructions know the places of these, so what is there stays where it is.
    void by_name(Struct& structure) {
        const size_t size = count(structure.values);
        if (!reads) {
            for (size_t n = 0; n < size; n++) {
                Name one = structure.shape->name(n);
                name(one);
                value(structure.values[n]);
            }
            return;
        }
        std::vector<bool> has(structure.values.size(), false);
        for (size_t n = 0; n < size && error.empty(); n++) {
            Name one = kNoName;
            name(one);
            Value held;
            value(held);
            if (!error.empty()) return;
            const int place = structure.shape->find(one);
            if (place >= 0 && static_cast<size_t>(place) < has.size()) has[static_cast<size_t>(place)] = true;
            structure.set(one, std::move(held));
        }
        for (size_t n = 0; n < has.size(); n++) {
            if (!has[n]) structure.values[n] = Value::unset();
        }
    }

    // An instance, or nullptr.
    void instance(Instance*& one) {
        uint64_t place = 0;
        if (!reads && one) place = number_of(*one) + uint64_t{1};
        number(place);
        if (!reads) return;
        one = nullptr;
        if (place == 0) return;
        if (place > things.size()) return fail("unknown instance");
        auto* thing = things[static_cast<size_t>(place - 1)];
        if (thing->kind != Kind::kStruct || thing->is_packed || !static_cast<Struct*>(thing)->is_instance) return fail("unknown instance");
        one = static_cast<Instance*>(static_cast<Struct*>(thing));
    }
    void instances(std::vector<Instance*>& list) {
        const size_t size = count(list);
        if (reads) list.assign(size, nullptr);
        for (Instance*& one : list) {
            instance(one);
            if (!one) return fail("empty instance");
        }
    }

    std::vector<Instance*> changed;
    void make_room();
    void all();
    void validate();
    void entries(std::vector<Lists::Entry>& list);
    void lists();
    void rest_of_world();
    void facts(SpriteFacts& of);
    void sprites();
    void pictures();
    void layer(Layer*& one);
    template <typename Thing>
    void things_of(std::vector<std::unique_ptr<Thing>>& all);
    template <typename Thing>
    void element(std::vector<std::unique_ptr<Thing>>& all, Thing*& one);
    void layers();
    void bodies();
    void timers();
    template <typename Thing, typename Visit>
    void numbered(Numbered<Thing>& all, Visit&& visit);
    void data();
    void statics();
    void films();
    void party();
};

}  // namespace beyond
