#include "script/packed.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <iterator>
#include <utility>

#include "core/zip.h"
#include "script/array.h"
#include "script/struct.h"

namespace beyond {

// So many bytes of the values are zipped together. A slow handheld needs a few milliseconds for them.
constexpr size_t kBlock = 1 << 16;

#if defined(__3DS__)
// Opening one room shouldn't keep the whole nine-megabyte level catalogue inflated.
// These views point into file. PackedReader has already checked every block.
struct Packed::Pages {
    std::vector<uint8_t> file;
    std::vector<Bytes> blocks;
    std::vector<uint8_t> page;
    size_t current = SIZE_MAX;

    uint8_t at(size_t offset, size_t total) {
        const size_t block = offset / kBlock;
        if (block != current) {
            if (!unzip(blocks[block], page, std::min(kBlock, total - block * kBlock))) return 0;
            current = block;
        }
        return page[offset % kBlock];
    }
};
#endif

namespace {

// Every value begins with one of these. From kSmall on it is a whole number, 0 or above, and that is all.
//     kWhole16, kWhole32, kReal    2, 4 or 8 bytes
//     kText                        its place in the list of texts
//     kArray                       the count of values, how many bytes they take, the values
//     kStruct                      the place in the list of shapes, how many bytes its values take, the values
// Places, counts and sizes have 7 bits in a byte, the lowest first. The highest bit says that more follow.
enum : uint8_t { kUndefined, kFalse, kTrue, kWhole16, kWhole32, kReal, kText, kArray, kStruct, kSmall };

// A container with more bytes than this stays packed. A small one costs less when it is made at once.
constexpr uint32_t kSmallContainer = 200;

// Reads what may come from a file, where anything can stand. What is behind the end counts as 0.
struct Reader {
    Bytes in;
    size_t at = 0;

    size_t left() const { return at < in.size ? in.size - at : 0; }
#if defined(__3DS__)
    const Packed* packed = nullptr;
#endif
    uint8_t take_byte() {
#if defined(__3DS__)
        if (packed && packed->pages) {
            const size_t pos = at++;
            return pos < in.size ? packed->pages->at(pos, packed->size) : 0;
        }
#endif
        return in.u8(at++);
    }
    template<typename Number>
    Number take_number() {
        Number value = 0;
        if (left() < sizeof(Number)) {
            at += sizeof(Number);
            return value;
        }
#if defined(__3DS__)
        if (packed && packed->pages) {
            // A number can straddle two blocks.
            uint8_t bytes[sizeof(Number)];
            for (auto& byte : bytes) byte = take_byte();
            copy_little<Number>(&value, bytes);
            return value;
        }
#endif
        copy_little<Number>(&value, in.data + at);
        at += sizeof(Number);
        return value;
    }
    uint32_t take_size() {
        uint32_t size = 0;
        for (int shift = 0; shift < 32; shift += 7) {
            const uint32_t byte = take_byte();
            size |= (byte & 0x7F) << shift;
            if (byte < 0x80) break;
        }
        return size;
    }
    Bytes take_bytes(size_t size) {
        const Bytes bytes = in.part(at, size);
        at += bytes.size;
        return bytes;
    }
    std::string_view take_text() {
        const Bytes text = take_bytes(take_size());
        return {reinterpret_cast<const char*>(text.data), text.size};
    }
};

// Reads values from a place on.
class Opener {
public:
    Opener(const std::shared_ptr<const Packed>& packed, size_t place) : packed_(packed), from_{{packed->bytes.get(), packed->size}, place} {
#if defined(__3DS__)
        from_.packed = packed.get();
#endif
    }

    void fill(Container& container) {
        const uint8_t code = from_.take_byte();
        const uint32_t count = from_.take_size(), size = from_.take_size();
        // Nothing in there reaches behind its end, so it has no more values than bytes.
        const size_t around = from_.in.size, end = from_.at + std::min<size_t>(size, from_.left());
        from_.in.size = end;
        if (code == kArray) {
            take_values(static_cast<Array&>(container).values, std::min<size_t>(count, from_.left()));
        } else {
            Struct& structure = static_cast<Struct&>(container);
            structure.shape = &shape(count);
            structure.shape_number = structure.shape->number();
            take_values(structure.values, structure.shape->size());
        }
        from_.in.size = around;
        from_.at = end;
    }

    Value take_value() {
        const size_t start = from_.at;
        const uint8_t code = from_.take_byte();
        switch (code) {
            case kUndefined: return {};
            case kFalse: return false;
            case kTrue: return true;
            case kWhole16: return from_.take_number<int16_t>();
            case kWhole32: return from_.take_number<int32_t>();
            case kReal: return from_.take_number<double>();
            case kText: {
                const uint32_t place = from_.take_size();
                return place < packed_->texts.size() ? Value(packed_->texts[place]) : Value();
            }
            case kArray:
            case kStruct: break;
            default: return code - kSmall;
        }
        from_.take_size();
        const uint32_t size = from_.take_size();
        if (size > kSmallContainer) {
            from_.at += std::min<size_t>(size, from_.left());
            return packed_->memory.make_packed(code == kArray ? Kind::kArray : Kind::kStruct, packed_, start);
        }
        from_.at = start;
        if (code == kArray) return make(packed_->memory.make_array());
        return make(packed_->memory.make_struct());
    }

private:
    void take_values(std::vector<Value>& values, size_t count) {
        values.reserve(count);
        while (values.size() < count) values.push_back(take_value());
    }
    template <typename T>
    Value make(Ref<T> container) {
        fill(*container);
        return container;
    }
    // An empty one if there is none at this place, or if it has more names than bytes are left for its values.
    Shape& shape(uint32_t place) {
        Shapes& all = packed_->memory.shapes;
        if (place >= packed_->shapes.size() || packed_->shapes[place]->size() > from_.left()) return all.empty();
        Shape& shape = *packed_->shapes[place];
        return shape.is_single() ? all.separate(shape) : shape;
    }

    const std::shared_ptr<const Packed>& packed_;
    Reader from_;
};

// The bytes in front of an array or struct if its count and size are small.
constexpr size_t kSmallHead = 3;

size_t bytes_of_size(uint32_t number) {
    size_t bytes = 1;
    while (number >>= 7) bytes++;
    return bytes;
}

uint8_t* write_size(uint8_t* at, uint32_t number) {
    for (; number >= 0x80; number >>= 7) *at++ = static_cast<uint8_t>(number | 0x80);
    *at++ = static_cast<uint8_t>(number);
    return at;
}

Bytes bytes_of(const std::vector<uint8_t>& bytes) { return {bytes.data(), bytes.size()}; }

}  // namespace

Packed::~Packed() {
    for (Shape* shape : shapes) memory.shapes.leave(*shape);
}

void fill(Container& container, const std::shared_ptr<const Packed>& packed, size_t place) { Opener(packed, place).fill(container); }

void Packer::make_room(size_t room) {
    std::unique_ptr<uint8_t[]> larger(new uint8_t[room]);
    if (size_ > 0) memcpy(larger.get(), bytes_.get(), size_);
    bytes_ = std::move(larger);
    room_ = room;
}

void Packer::add_undefined() { *more(1) = kUndefined; }
void Packer::add_bool(bool truth) { *more(1) = truth ? kTrue : kFalse; }

template <typename T>
void Packer::add_plain(uint8_t code, T number) {
    uint8_t* const at = more(1 + sizeof number);
    *at = code;
    write_little(at + 1, number);
}

void Packer::add_number(double number) {
    const int32_t whole = std::fabs(number) < 0x1p31 ? static_cast<int32_t>(number) : 0;
    if (whole != number || (whole == 0 && std::signbit(number))) add_plain(kReal, number);
    else if (whole >= 0 && whole <= UINT8_MAX - kSmall) *more(1) = static_cast<uint8_t>(kSmall + whole);
    else if (whole >= INT16_MIN && whole <= INT16_MAX) add_plain(kWhole16, static_cast<int16_t>(whole));
    else add_plain(kWhole32, whole);
}

void Packer::add_text(std::string_view text) {
    const size_t ends = text.empty() ? 0 : static_cast<uint8_t>(text.front()) * size_t{7} + static_cast<uint8_t>(text.back());
    Known<Text>& often = often_[(ends + text.size()) % std::size(often_)];
    if (!often.thing || often.thing->view() != text) {
        auto known = texts_.find(text);
        if (known == texts_.end()) {
            packed_->texts.push_back(make_text(text));
            known = texts_.emplace(packed_->texts.back()->view(), static_cast<uint32_t>(packed_->texts.size() - 1)).first;
        }
        often = {packed_->texts[known->second].get(), known->second};
    }
    uint8_t* const at = more(1 + bytes_of_size(often.place));
    *at = kText;
    write_size(at + 1, often.place);
}

size_t Packer::begin() {
    more(kSmallHead);
    return size_ - kSmallHead;
}

void Packer::end_array(size_t start, uint32_t count) { end(start, kArray, count); }

void Packer::end_struct(size_t start, Shape& shape) {
    Known<Shape>& usual = usual_[shape.size() % std::size(usual_)];
    if (usual.thing != &shape) {
        const auto [known, is_new] = shapes_.emplace(&shape, static_cast<uint32_t>(packed_->shapes.size()));
        if (is_new) packed_->shapes.push_back(&shape);
        usual = {&shape, known->second};
    }
    end(start, kStruct, usual.place);
}

// Writes what stands in front of the values, now that it is known.
void Packer::end(size_t start, uint8_t code, uint32_t count) {
    const size_t size = size_ - start - kSmallHead, head = 1 + bytes_of_size(count) + bytes_of_size(static_cast<uint32_t>(size));
    if (head > kSmallHead) {
        more(head - kSmallHead);
        memmove(bytes_.get() + start + head, bytes_.get() + start + kSmallHead, size);
    }
    uint8_t* const at = bytes_.get() + start;
    *at = code;
    write_size(write_size(at + 1, count), static_cast<uint32_t>(size));
}

std::shared_ptr<const Packed> Packer::finish() {
    packed_->bytes = std::move(bytes_);
    packed_->size = std::exchange(size_, 0);
    room_ = 0;
    return std::move(packed_);
}

Value Packer::open() { return Opener(finish(), 0).take_value(); }

// --- In a file -------------------------------------------------------------------------------------------------------------------------
//
// The checksum of everything behind it, the size of the zipped head, the head, the zipped blocks. In the head are the texts, for each shape
// its names, how many bytes the values have, and the zipped size of each block.

// A file that wants more is not right. The larger one of the game's has 9 MB of values and a head of 25 KB.
constexpr size_t kMost = 1 << 26, kMostOfHead = 1 << 20;

bool PackedWriter::work() {
    const size_t begin = sizes_.size() * kBlock;
    if (begin >= packed_->size) return false;
#if defined(__3DS__)
    if (packed_->pages) {
        const Bytes block = packed_->pages->blocks[sizes_.size()];
        blocks_.insert(blocks_.end(), block.data, block.data + block.size);
        sizes_.push_back(block.size);
        return true;
    }
#endif
    const std::vector<uint8_t> block = zip({packed_->bytes.get() + begin, std::min(kBlock, packed_->size - begin)}, Packing::kQuick);
    blocks_.insert(blocks_.end(), block.begin(), block.end());
    sizes_.push_back(block.size());
    return true;
}

std::vector<uint8_t> PackedWriter::finish() const {
    std::vector<uint8_t> head;
    const auto add_size = [&](size_t size) {
        uint8_t written[5];
        head.insert(head.end(), written, write_size(written, static_cast<uint32_t>(size)));
    };
    const auto add_text = [&](std::string_view text) {
        add_size(text.size());
        head.insert(head.end(), text.begin(), text.end());
    };
    add_size(packed_->texts.size());
    for (const Ref<Text>& text : packed_->texts) add_text(*text);
    add_size(packed_->shapes.size());
    for (const Shape* shape : packed_->shapes) {
        add_size(shape->size());
        for (size_t place = 0; place < shape->size(); place++) add_text(packed_->memory.names.text(shape->name(place)));
    }
    add_size(packed_->size);
    for (const size_t size : sizes_) add_size(size);

    head = zip(bytes_of(head), Packing::kQuick);
    std::vector<uint8_t> file(4 + 5);
    file.resize(static_cast<size_t>(write_size(file.data() + 4, static_cast<uint32_t>(head.size())) - file.data()));
    file.insert(file.end(), head.begin(), head.end());
    file.insert(file.end(), blocks_.begin(), blocks_.end());
    const uint32_t checksum = crc32(bytes_of(file).part(4, file.size()));
    write_little(file.data(), checksum);
    return file;
}

PackedReader::PackedReader(Memory& memory, std::vector<uint8_t> file, size_t begin)
    : file_(std::move(file)), packed_(std::make_shared<Packed>(memory)), good_(read_head(bytes_of(file_).part(begin, file_.size()))) {}

bool PackedReader::read_head(Bytes all) {
    if (all.size < 4 || crc32(all.part(4, all.size)) != all.u32(0)) return false;
    Reader rest{all, 4};
    std::vector<uint8_t> head;
    if (!unzip_at_most(rest.take_bytes(rest.take_size()), head, kMostOfHead)) return false;
    Reader in{bytes_of(head)};
    Memory& memory = packed_->memory;
    for (uint32_t left = in.take_size(); left > 0 && in.left() > 0; left--) packed_->texts.push_back(make_text(in.take_text()));
    for (uint32_t left = in.take_size(); left > 0 && in.left() > 0; left--) {
        Shape* shape = &memory.shapes.empty();
        for (uint32_t names = in.take_size(); names > 0 && in.left() > 0; names--) shape = &memory.shapes.add(*shape, memory.names.number(in.take_text()));
        packed_->shapes.push_back(shape);
    }
    const size_t size = in.take_size();
    while (in.left() > 0) blocks_.push_back(rest.take_bytes(in.take_size()));
    if (size == 0 || size > kMost || blocks_.size() != (size - 1) / kBlock + 1 || rest.left() > 0) return false;
    packed_->size = size;
#if defined(__3DS__)
    if (size > 4 * kBlock) {
        packed_->pages = std::make_shared<Packed::Pages>();
        return true;
    }
#endif
    packed_->bytes.reset(new uint8_t[size]);
    return true;
}

bool PackedReader::work() {
    if (!good_ || next_ == blocks_.size()) return false;
    const size_t begin = next_ * kBlock, size = std::min(kBlock, packed_->size - begin);
    std::vector<uint8_t> values;
    good_ = unzip(blocks_[next_++], values, size);
    if (good_ && packed_->bytes) memcpy(packed_->bytes.get() + begin, values.data(), size);
    return good_;
}

bool PackedReader::finish(Value& value) {
    if (next_ != blocks_.size()) return false;
#if defined(__3DS__)
    if (good_ && packed_->pages) {
        packed_->pages->file = std::move(file_);
        packed_->pages->blocks = std::move(blocks_);
        next_ = 0;
    }
#endif
    if (good_) value = Opener(packed_, 0).take_value();
    return good_;
}

}  // namespace beyond
