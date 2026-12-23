// Values in a tight form, for large data of which the scripts use a little at a time. The game reads 47 MB of JSON with a
// million arrays and structs at its start and then picks one room after the other.
//
//     Packer packer(memory);
//     const size_t start = packer.begin();
//     packer.add_number(5);
//     packer.add_text("five");
//     packer.end_array(start, 2);
//     Value pair = packer.open();
//
// Nobody has to know about it. `open` makes ordinary values of everything small. A large array or struct is there too, but only
// gets its content when somebody looks into it: Value::array and Value::structure see to that.
#pragma once

#include <memory>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "script/memory.h"
#include "script/text.h"

namespace beyond {

// What a Packer has collected. The containers that are still packed share it.
struct Packed {
    explicit Packed(Memory& the_memory) : memory(the_memory) {}
    ~Packed();
    Packed(const Packed&) = delete;
    Packed& operator=(const Packed&) = delete;

    Memory& memory;
    std::vector<uint8_t> bytes;    // the values one after the other, see packed.cpp
    std::vector<Ref<Text>> texts;  // each different one once
    std::vector<Shape*> shapes;    // of the structs
};

class Packer {
public:
    explicit Packer(Memory& memory) : packed_(std::make_shared<Packed>(memory)) {}

    void add_undefined();
    void add_bool(bool truth);
    void add_number(double number);
    void add_text(std::string_view text);

    // An array or a struct: `begin` gives the place where it starts, then come its values, then its end. A struct has one value
    // for each name of its shape. A single shape then belongs to the packer.
    size_t begin() const { return packed_->bytes.size(); }
    void end_array(size_t start, uint32_t count);
    void end_struct(size_t start, Shape& shape);
    // Forgets everything from a place on.
    void drop(size_t start) { packed_->bytes.resize(start); }

    // The first value, and the only one when all is done.
    Value open() const;

private:
    template <typename T>
    void add_plain(uint8_t code, T number);
    void put_in_front(size_t start, uint8_t code, uint32_t count);

    std::shared_ptr<Packed> packed_;
    std::unordered_map<std::string_view, uint32_t> texts_;  // where each of them is in the list
    std::unordered_map<const Shape*, uint32_t> shapes_;
};

// Gives a container its content, which begins at a place in the bytes.
void fill(Container& container, const std::shared_ptr<const Packed>& packed, size_t place);

}  // namespace beyond
