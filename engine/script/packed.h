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
#include <utility>
#include <vector>

#include "core/bytes.h"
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
    std::unique_ptr<uint8_t[]> bytes;  // `size` of them: the values one after the other, see packed.cpp
#if defined(__3DS__)
    // Large level files stay in their checked, individually zipped blocks.
    struct Pages;
    std::shared_ptr<Pages> pages;
#endif
    size_t size = 0;
    std::vector<Ref<Text>> texts;      // each different one once
    std::vector<Shape*> shapes;        // of the structs
};

class Packer {
public:
    // If there is room for all of the values from the start, nothing has to be moved while they come.
    explicit Packer(Memory& memory, size_t room = 0) : packed_(std::make_shared<Packed>(memory)) { make_room(room); }

    void add_undefined();
    void add_bool(bool truth);
    void add_number(double number);
    void add_text(std::string_view text);

    // An array or a struct: `begin` gives the place where it starts, then come its values, then its end. A struct has one value
    // for each name of its shape. A single shape then belongs to the packer.
    size_t begin();
    void end_array(size_t start, uint32_t count);
    void end_struct(size_t start, Shape& shape);
    // Where the next value comes. `drop` forgets everything from such a place on.
    size_t place() const { return size_; }
    void drop(size_t place) { size_ = place; }

    // Take the result for several independent copies, or open the first value straight away.
    std::shared_ptr<const Packed> finish();
    Value open();

private:
    // Room for some bytes behind all others, which the caller fills.
    uint8_t* more(size_t size) {
        if (size_ + size > room_) make_room((size_ + size) * 2 + 1000);
        uint8_t* const at = bytes_.get() + size_;
        size_ += size;
        return at;
    }
    template <typename T>
    void add_plain(uint8_t code, T number);
    void end(size_t start, uint8_t code, uint32_t count);
    void make_room(size_t room);

    std::unique_ptr<uint8_t[]> bytes_;  // `size_` of `room_` are in use
    size_t size_ = 0, room_ = 0;
    std::shared_ptr<Packed> packed_;
    std::unordered_map<std::string_view, uint32_t> texts_;  // where each of them is in the list
    std::unordered_map<const Shape*, uint32_t> shapes_;
    // Few texts and shapes come again and again. Those are found without the maps, texts by their length and their ends.
    template <typename T>
    struct Known {
        const T* thing = nullptr;
        uint32_t place = 0;
    };
    Known<Text> often_[64];
    Known<Shape> usual_[16];
};

// Gives a container its content, which begins at a place in the bytes.
void fill(Container& container, const std::shared_ptr<const Packed>& packed, size_t place);

// Brings a packed value into a form for a file, so that nobody needs again what it was made of. That takes a while, so it goes step by step:
//
//     PackedWriter writer(memory.find_packed(value));
//     while (writer.work()) {}
//     std::vector<uint8_t> file = writer.finish();
class PackedWriter {
public:
    // Not for nullptr, which find_packed gives if a value is small or if somebody has looked into it already.
    explicit PackedWriter(std::shared_ptr<const Packed> packed) : packed_(std::move(packed)) {}
    // Zips one block more. False if all are done.
    bool work();
    std::vector<uint8_t> finish() const;

private:
    std::shared_ptr<const Packed> packed_;
    std::vector<uint8_t> blocks_;  // zipped, one behind the other
    std::vector<size_t> sizes_;    // of each of them
};

// Makes the value of such a file, which begins at a place in these bytes. That goes step by step as well.
class PackedReader {
public:
    PackedReader(Memory& memory, std::vector<uint8_t> file, size_t begin);
    // Unzips one block more. False if all are done, or if anything is wrong with the file.
    bool work();
    // To be asked when that is so. False if something was wrong.
    bool finish(Value& value);

private:
    bool read_head(Bytes all);
    std::vector<uint8_t> file_;
    std::vector<Bytes> blocks_;  // zipped, in the file
    size_t next_ = 0;            // of the blocks
    std::shared_ptr<Packed> packed_;
    bool good_;
};

// The number of the form in which values are packed and written. It rises whenever a file means something else than before.
constexpr int kPackedForm = 3;

}  // namespace beyond
