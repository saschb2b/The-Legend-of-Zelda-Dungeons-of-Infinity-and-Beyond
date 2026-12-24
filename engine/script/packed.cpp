#include "script/packed.h"

#include <cmath>
#include <cstring>
#include <iterator>
#include <utility>

#include "script/array.h"
#include "script/struct.h"

namespace beyond {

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

// Reads values from a place on.
class Opener {
public:
    Opener(const std::shared_ptr<const Packed>& packed, size_t place) : packed_(packed), at_(packed->bytes.data() + place) {}

    void fill(Container& container) {
        const uint8_t code = *at_++;
        const uint32_t count = take_size();
        take_size();
        if (code == kArray) return take_values(static_cast<Array&>(container).values, count);
        Struct& structure = static_cast<Struct&>(container);
        structure.shape = &shape(count);
        structure.shape_number = structure.shape->number();
        take_values(structure.values, structure.shape->size());
    }

    Value take_value() {
        const uint8_t* const start = at_;
        const uint8_t code = *at_++;
        switch (code) {
            case kUndefined: return {};
            case kFalse: return false;
            case kTrue: return true;
            case kWhole16: return take<int16_t>();
            case kWhole32: return take<int32_t>();
            case kReal: return take<double>();
            case kText: return packed_->texts[take_size()];
            case kArray:
            case kStruct: break;
            default: return code - kSmall;
        }
        take_size();
        const uint32_t size = take_size();
        if (size > kSmallContainer) {
            at_ += size;
            return packed_->memory.make_packed(code == kArray ? Kind::kArray : Kind::kStruct, packed_, static_cast<size_t>(start - packed_->bytes.data()));
        }
        at_ = start;
        if (code == kArray) return make(packed_->memory.make_array());
        return make(packed_->memory.make_struct());
    }

private:
    template <typename T>
    T take() {
        T number;
        memcpy(&number, at_, sizeof number);
        at_ += sizeof number;
        return number;
    }
    uint32_t take_size() {
        uint32_t size = 0;
        for (int shift = 0;; shift += 7) {
            const uint32_t byte = *at_++;
            size |= (byte & 0x7F) << shift;
            if (byte < 0x80) return size;
        }
    }
    void take_values(std::vector<Value>& values, size_t count) {
        values.reserve(count);
        while (values.size() < count) values.push_back(take_value());
    }
    template <typename T>
    Value make(Ref<T> container) {
        fill(*container);
        return container;
    }
    Shape& shape(uint32_t place) {
        Shape& shape = *packed_->shapes[place];
        return shape.is_single() ? packed_->memory.shapes.separate(shape) : shape;
    }

    const std::shared_ptr<const Packed>& packed_;
    const uint8_t* at_;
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

}  // namespace

Packed::~Packed() {
    for (Shape* shape : shapes) memory.shapes.leave(*shape);
}

void fill(Container& container, const std::shared_ptr<const Packed>& packed, size_t place) { Opener(packed, place).fill(container); }

void Packer::make_room(size_t size) {
    room_ = (size_ + size) * 2 + 1000;
    std::unique_ptr<uint8_t[]> larger(new uint8_t[room_]);
    if (size_ > 0) memcpy(larger.get(), bytes_.get(), size_);
    bytes_ = std::move(larger);
}

void Packer::add_undefined() { *more(1) = kUndefined; }
void Packer::add_bool(bool truth) { *more(1) = truth ? kTrue : kFalse; }

template <typename T>
void Packer::add_plain(uint8_t code, T number) {
    uint8_t* const at = more(1 + sizeof number);
    *at = code;
    memcpy(at + 1, &number, sizeof number);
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

// First the texts, then for each shape its names, then how many bytes the values have, and these as they are.
std::vector<uint8_t> write_packed(const Value& value, const Memory& memory) {
    std::vector<uint8_t> bytes;
    const std::shared_ptr<const Packed> packed = memory.find_packed(value);
    if (!packed) return bytes;
    const auto add_size = [&](size_t size) {
        uint8_t written[5];
        bytes.insert(bytes.end(), written, write_size(written, static_cast<uint32_t>(size)));
    };
    const auto add_text = [&](std::string_view text) {
        add_size(text.size());
        bytes.insert(bytes.end(), text.begin(), text.end());
    };
    add_size(packed->texts.size());
    for (const Ref<Text>& text : packed->texts) add_text(*text);
    add_size(packed->shapes.size());
    for (const Shape* shape : packed->shapes) {
        add_size(shape->size());
        for (size_t place = 0; place < shape->size(); place++) add_text(memory.names.text(shape->name(place)));
    }
    add_size(packed->bytes.size());
    bytes.insert(bytes.end(), packed->bytes.begin(), packed->bytes.end());
    return bytes;
}

bool read_packed(Memory& memory, Bytes bytes, Value& value) {
    size_t at = 0;
    const auto take_size = [&] {
        uint32_t size = 0;
        for (int shift = 0; shift < 32; shift += 7) {
            const uint32_t byte = bytes.u8(at++);  // 0 behind the end
            size |= (byte & 0x7F) << shift;
            if (byte < 0x80) break;
        }
        return size;
    };
    const auto take_text = [&]() -> std::string_view {
        const size_t size = take_size();
        const Bytes text = bytes.part(at, size);
        at += size;
        return {reinterpret_cast<const char*>(text.data), text.size};
    };
    const auto packed = std::make_shared<Packed>(memory);
    for (uint32_t left = take_size(); left > 0 && at < bytes.size; left--) packed->texts.push_back(make_text(take_text()));
    for (uint32_t left = take_size(); left > 0 && at < bytes.size; left--) {
        Shape* shape = &memory.shapes.empty();
        for (uint32_t names = take_size(); names > 0 && at < bytes.size; names--) shape = &memory.shapes.add(*shape, memory.names.number(take_text()));
        packed->shapes.push_back(shape);
    }
    const uint32_t size = take_size();
    if (size == 0 || at > bytes.size || size != bytes.size - at) return false;
    packed->bytes.assign(bytes.data + at, bytes.data + bytes.size);
    value = Opener(packed, 0).take_value();
    return true;
}

Value Packer::open() {
    packed_->bytes.assign(bytes_.get(), bytes_.get() + size_);
    bytes_.reset();
    size_ = room_ = 0;
    return Opener(packed_, 0).take_value();
}

}  // namespace beyond
