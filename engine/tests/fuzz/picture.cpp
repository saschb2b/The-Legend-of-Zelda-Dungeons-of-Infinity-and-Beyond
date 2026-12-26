// Pictures: core/png.cpp. One half are files as they come. The others are packed here with the right checksums, so that the changes are in their
// sizes, their colours and their rows.
#include "core/png.h"

#include "core/zip.h"
#include "tests/fuzz/input.h"

namespace beyond {

namespace {

void add_big(std::vector<uint8_t>& out, uint32_t number) {
    for (int shift = 24; shift >= 0; shift -= 8) out.push_back(static_cast<uint8_t>(number >> shift));
}

void add_chunk(std::vector<uint8_t>& out, const char* name, Bytes data) {
    add_big(out, static_cast<uint32_t>(data.size));
    const size_t begin = out.size();
    out.insert(out.end(), name, name + 4);
    if (data.size > 0) out.insert(out.end(), data.data, data.data + data.size);
    add_big(out, crc32(view(out).part(begin, out.size())));
}

void try_file(Bytes file) {
    constexpr size_t kMost = 64 << 20;  // bytes. A texture of the game may have more, others are not even asked for (library/sprites.cpp)
    int width = 0, height = 0;
    const bool has_size = read_png_size(file, width, height);
    const size_t size = 4 * static_cast<size_t>(width) * static_cast<size_t>(height);
    Pixels picture, same;
    if (size > kMost || !read_png(file, picture)) return;
    must(has_size && picture.width == width && picture.height == height, "a picture has the size that read_png_size says");
    must(picture.rgba.size() == size, "a picture has all of its pixels");
    must(read_png(view(write_png(picture, Packing::kQuick)), same) && same.rgba == picture.rgba, "a picture stays as it is when it is written and read");
}

}  // namespace

void fuzz_picture(Bytes all) {
    Pieces in(all);
    if (in.byte() % 2 == 0) return try_file(in.rest());
    std::vector<uint8_t> file = {0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n'}, header;
    add_big(header, 1 + in.byte() % 40u);
    add_big(header, 1 + in.byte() % 40u);
    constexpr uint8_t kTypes[] = {0, 2, 3, 4, 6};
    header.insert(header.end(), {8, kTypes[in.byte() % 5], 0, 0, 0});
    add_chunk(file, "IHDR", view(header));
    for (const char* const name : {"PLTE", "tRNS"}) {
        const size_t size = in.byte();
        add_chunk(file, name, in.bytes(size));
    }
    const size_t parts = 1 + in.byte() % 3u;
    const std::vector<uint8_t> packed = zip(in.rest(), Packing::kQuick);
    const size_t part = packed.size() / parts + 1;
    for (size_t i = 0; i < parts; i++) add_chunk(file, "IDAT", view(packed).part(part * i, part));
    add_chunk(file, "IEND", {});
    try_file(view(file));
}

}  // namespace beyond
