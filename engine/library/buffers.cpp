// Buffers: bytes that scripts write and read piece by piece, as files, packed or as base64 text. buffer_get_surface is elsewhere.
#include <algorithm>
#include <cstring>

#include "core/base64.h"
#include "core/log.h"
#include "core/zip.h"
#include "library/engine.h"
#include "library/hash.h"
#include "library/library.h"

namespace beyond {

namespace {

// The kinds of pieces, with GameMaker's numbers. There is one more, buffer_f16 with the number 7, which no script uses.
enum Type { kU8 = 1, kS8 = 2, kU16 = 3, kS16 = 4, kU32 = 5, kS32 = 6, kF32 = 8, kF64 = 9, kBool = 10, kString = 11, kU64 = 12, kText = 13 };

constexpr int kLargest = 1 << 30;  // bytes in a buffer

// How many bytes a number takes. 0 for texts and for what is no type.
size_t size_of(int type) {
    switch (type) {
        case kU8: case kS8: case kBool: return 1;
        case kU16: case kS16: return 2;
        case kU32: case kS32: case kF32: return 4;
        case kU64: case kF64: return 8;
        default: return 0;
    }
}

// The place where the next piece of this size begins: a multiple of the alignment, and in a buffer of the kind buffer_wrap the
// start if it does not fit before the end.
size_t next_place(const Buffer& buffer, size_t size) {
    const size_t step = static_cast<size_t>(buffer.alignment), place = (buffer.place + step - 1) / step * step;
    return buffer.kind == Buffer::kWrap && place + size > buffer.size() ? 0 : place;
}

// The piece at a place, and how many bytes it takes. Behind the end there are only zeros and empty texts.
Value piece_at(Call& call, const Buffer& buffer, size_t place, int type, size_t& size) {
    const Bytes bytes = buffer.view();
    size = size_of(type);
    switch (type) {
        case kU8: return Value::int32(bytes.u8(place));
        case kS8: return Value::int32(static_cast<int8_t>(bytes.u8(place)));
        case kU16: return Value::int32(bytes.u16(place));
        case kS16: return Value::int32(bytes.i16(place));
        case kS32: return Value::int32(bytes.i32(place));
        case kBool: return Value::int32(bytes.u8(place) != 0);
        case kU32: return Value::int64(bytes.u32(place));
        case kU64: return Value::int64(bytes.i64(place));
        case kF32: return bytes.f32(place);
        case kF64: return bytes.f64(place);
        case kString:
        case kText: {
            // Both end at a 0. Only a string counts it as its own.
            const Bytes rest = bytes.part(place, bytes.size);
            const void* const zero = rest.size > 0 ? memchr(rest.data, 0, rest.size) : nullptr;
            const size_t length = zero ? static_cast<size_t>(static_cast<const uint8_t*>(zero) - rest.data) : rest.size;
            size = zero && type == kString ? length + 1 : length;
            if (buffer.file && length == buffer.file->size) return Ref<Text>(buffer.file);
            return std::string_view(reinterpret_cast<const char*>(rest.data), length);
        }
        default: return call.fail("there is no type %d", type);
    }
}

// The part of a buffer that two arguments name, from a place on and with a size.
Bytes part(Call& call, const Buffer& buffer, int i) {
    return buffer.view().part(static_cast<size_t>(std::max(call.whole(i), 0)), static_cast<size_t>(std::max(call.whole(i + 1), 0)));
}

Value new_buffer(Call& call, std::vector<uint8_t> bytes) {
    Buffer buffer;
    buffer.kind = Buffer::kGrow, buffer.used = bytes.size(), buffer.bytes = std::move(bytes);
    return call.engine().data.buffers.add(std::move(buffer));
}

Value buffer_create(Call& call) {
    const int size = call.whole(0);
    if (size < 0 || size > kLargest) return call.fail("a buffer of %d bytes", size);
    Buffer buffer;
    buffer.kind = call.whole(1), buffer.alignment = std::max(call.whole(2), 1);
    buffer.bytes.resize(static_cast<size_t>(size));
    return call.engine().data.buffers.add(std::move(buffer));
}
Value buffer_delete(Call& call) {
    if (find_buffer(call, 0)) call.engine().data.buffers.remove(call.whole(0));
    return {};
}
Value buffer_exists(Call& call) { return call.engine().data.buffers.find(call.whole(0)) != nullptr; }
Value buffer_get_size(Call& call) {
    const Buffer* const buffer = find_buffer(call, 0);
    return buffer ? buffer->size() : 0;
}

Value buffer_tell(Call& call) {
    const Buffer* const buffer = find_buffer(call, 0);
    return buffer ? buffer->place : 0;
}
// Gives the new place. It cannot leave the buffer.
Value buffer_seek(Call& call) {
    Buffer* const buffer = find_buffer(call, 0);
    if (!buffer) return {};
    const int64_t size = static_cast<int64_t>(buffer->size());
    int64_t place = call.whole(2);
    switch (call.whole(1)) {  // buffer_seek_start is 0
        case 1: place += static_cast<int64_t>(buffer->place); break;  // buffer_seek_relative
        case 2: place += size; break;                                 // buffer_seek_end
        default: break;
    }
    if (buffer->kind == Buffer::kWrap && size > 0) place = (place % size + size) % size;
    buffer->place = static_cast<size_t>(std::clamp<int64_t>(place, 0, size));
    return buffer->place;
}

Value buffer_read(Call& call) {
    Buffer* const buffer = find_buffer(call, 0);
    if (!buffer) return {};
    const int type = call.whole(1);
    const size_t place = next_place(*buffer, size_of(type));
    size_t size;
    Value piece = piece_at(call, *buffer, place, type, size);
    buffer->place = std::min(place + size, buffer->size());
    return piece;
}
Value buffer_peek(Call& call) {
    const Buffer* const buffer = find_buffer(call, 0);
    const int place = call.whole(1);
    if (!buffer || place < 0 || static_cast<size_t>(place) >= buffer->size()) return {};
    size_t size;
    return piece_at(call, *buffer, static_cast<size_t>(place), call.whole(2), size);
}

// Whole numbers that are too large lose their upper bytes. Gives 0, or -2 (buffer_error_out_of_space) if there is no room.
Value buffer_write(Call& call) {
    Buffer* const buffer = find_buffer(call, 0);
    if (!buffer) return {};
    const int type = call.whole(1);
    uint8_t number[8];
    Bytes piece = {number, size_of(type)};
    if (type == kF32) {
        const float real = call.single(2);
        memcpy(number, &real, sizeof real);
    } else if (type == kF64) {
        const double real = call.real(2);
        memcpy(number, &real, sizeof real);
    } else if (piece.size > 0) {
        const int64_t whole = type == kBool ? call.yes(2) : call.int64(2);
        memcpy(number, &whole, sizeof whole);
    } else if (type == kString || type == kText) {
        const Text& text = call.text(2);
        piece = {reinterpret_cast<const uint8_t*>(text.data()), text.size + (type == kString ? size_t{1} : 0)};  // with the 0 behind it
    } else {
        return call.fail("there is no type %d", type);
    }
    if (call.failed()) return {};

    const size_t place = next_place(*buffer, piece.size);
    if (buffer->kind != Buffer::kGrow && place + piece.size > buffer->size()) return -2;
    buffer->put(place, piece);
    buffer->place = place + piece.size;
    return 0;
}

// --- Whole buffers ---------------------------------------------------------------------------------------------------

Value buffer_md5(Call& call) {
    const Buffer* const buffer = find_buffer(call, 0);
    return buffer ? Value(md5(part(call, *buffer, 1))) : Value();
}
Value buffer_base64_encode(Call& call) {
    const Buffer* const buffer = find_buffer(call, 0);
    return buffer ? Value(to_base64(part(call, *buffer, 1))) : Value();
}
Value buffer_base64_decode(Call& call) { return new_buffer(call, from_base64(call.text(0))); }

Value buffer_compress(Call& call) {
    const Buffer* const buffer = find_buffer(call, 0);
    return buffer ? new_buffer(call, zip(part(call, *buffer, 1))) : Value();
}
// -1 if it is not packed, damaged or larger than any save: a file of some kilobytes can ask for gigabytes, and players pass on their saves.
Value buffer_decompress(Call& call) {
    constexpr size_t kMost = 64 << 20;  // bytes
    const Buffer* const buffer = find_buffer(call, 0);
    std::vector<uint8_t> bytes;
    return buffer && unzip_at_most(buffer->view(), bytes, kMost) ? new_buffer(call, std::move(bytes)) : Value(-1);
}

// The file gets what was written into the buffer, not the room behind it.
Value buffer_save(Call& call) {
    const Buffer* const buffer = find_buffer(call, 0);
    const std::string_view name = call.text(1);
    std::string error;
    if (buffer && !call.engine().files.write(name, buffer->view().part(0, buffer->used), error)) {
        log_line("%.*s cannot be written: %s", static_cast<int>(name.size()), name.data(), error.c_str());
    }
    return {};
}
// -1 without such a file. The game's level data has 47 MB, which the game reads as one text. So it is a text from the beginning.
Value buffer_load(Call& call) {
    const Files& files = call.engine().files;
    size_t size = 0;
    if (!files.find_size(call.text(0), size) || size > kLargest) return -1;
    char* bytes = nullptr;
    Buffer buffer;
    buffer.kind = Buffer::kGrow, buffer.used = size, buffer.file = begin_text(size, bytes);
    if (!files.read(call.text(0), reinterpret_cast<uint8_t*>(bytes), size)) return -1;
    buffer.ends_with_zero = size > 0 && bytes[size - 1] == 0;
    if (buffer.ends_with_zero) buffer.file->size--;
    finish_text(*buffer.file);
    return call.engine().data.buffers.add(std::move(buffer));
}

const Function buffer_functions[] = {
    {"buffer_create", 3, 3, buffer_create},
    {"buffer_delete", 1, 1, buffer_delete},
    {"buffer_exists", 1, 1, buffer_exists},
    {"buffer_get_size", 1, 1, buffer_get_size},
    {"buffer_tell", 1, 1, buffer_tell},
    {"buffer_seek", 3, 3, buffer_seek},
    {"buffer_read", 2, 2, buffer_read},
    {"buffer_peek", 3, 3, buffer_peek},
    {"buffer_write", 3, 3, buffer_write},
    {"buffer_md5", 3, 3, buffer_md5},
    {"buffer_base64_encode", 3, 3, buffer_base64_encode},
    {"buffer_base64_decode", 1, 1, buffer_base64_decode},
    {"buffer_compress", 3, 3, buffer_compress},
    {"buffer_decompress", 1, 1, buffer_decompress},
    {"buffer_save", 2, 2, buffer_save},
    {"buffer_load", 1, 1, buffer_load},
};

}  // namespace

void add_buffer_functions(Scripts& scripts) { scripts.add(buffer_functions); }

}  // namespace beyond
