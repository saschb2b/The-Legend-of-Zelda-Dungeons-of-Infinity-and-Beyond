// data_r.cache and data_d.cache, which the program keeps for its next start: script/packed.cpp. Whoever makes up such a file also gives it the
// right checksum. So this makes the file, and only what is in it comes from the bytes.
#include <algorithm>

#include "core/zip.h"
#include "script/packed.h"
#include "tests/fuzz/values.h"

namespace beyond {

namespace {

void add_size(std::vector<uint8_t>& out, size_t number) {
    for (; number >= 0x80; number >>= 7) out.push_back(static_cast<uint8_t>(number | 0x80));
    out.push_back(static_cast<uint8_t>(number));
}

void add(std::vector<uint8_t>& out, Bytes more) {
    if (more.size > 0) out.insert(out.end(), more.data, more.data + more.size);
}

void add_text(std::vector<uint8_t>& out, Bytes text) {
    add_size(out, text.size);
    add(out, text);
}

}  // namespace

void fuzz_cache(Bytes all) {
    Pieces in(all);
    std::vector<uint8_t> head;
    const int texts = in.byte() % 8, shapes = in.byte() % 4;
    add_size(head, static_cast<size_t>(texts));
    for (int i = 0; i < texts; i++) {
        const size_t size = in.byte() % 16;
        add_text(head, in.bytes(size));
    }
    add_size(head, static_cast<size_t>(shapes));
    for (int i = 0; i < shapes; i++) {
        const int names = in.byte() % 6;
        add_size(head, static_cast<size_t>(names));
        for (int j = 0; j < names; j++) {
            const size_t size = 1 + in.byte() % 4;
            add_text(head, in.bytes(size));
        }
    }
    const Bytes values = in.bytes(1 << 16);
    const std::vector<uint8_t> block = zip(values, Packing::kQuick);
    add_size(head, values.size);
    add_size(head, block.size());

    head = zip(view(head), Packing::kQuick);
    std::vector<uint8_t> file(4);  // for the checksum
    add_text(file, view(head));
    add(file, view(block));
    const uint32_t checksum = crc32(view(file).part(4, file.size()));
    memcpy(file.data(), &checksum, sizeof checksum);

    Memory memory;
    PackedReader reader(memory, std::move(file), 0);
    while (reader.work()) {
    }
    Value value;
    size_t most = 20000;
    if (reader.finish(value)) look_at(value, most);
}

}  // namespace beyond
