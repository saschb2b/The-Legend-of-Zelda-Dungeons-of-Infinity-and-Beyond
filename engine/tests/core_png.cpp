// Writes and reads pictures of all sizes, also damaged. With a folder that tests/data_compare.py filled it compares with
// Pillow: every N.png in it must give the pixels in N.rgba, and what write_png makes of them goes to N.out for Python.
#include "core/png.h"
#include "core/png_rows.h"

#include "tests/files.h"

using namespace beyond;

namespace {

// 0: one colour, 1: noise, 2: slow changes, 3: a pattern of tiles.
Pixels make(int kind, int width, int height, bool opaque, TestDice& dice) {
    Pixels picture;
    picture.width = width;
    picture.height = height;
    const uint32_t colour = dice.roll();
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            uint32_t pixel = kind == 0 ? colour : kind == 1 ? dice.roll() : 0;
            if (kind == 2) pixel = static_cast<uint32_t>(x * 3 + y) << 16 | static_cast<uint32_t>(y * 2) << 8 | static_cast<uint32_t>(x + y);
            if (kind == 3) pixel = colour * static_cast<uint32_t>((x & 7) * (y & 7) + 1);
            if (opaque) pixel |= 0xFF000000;
            const uint8_t* bytes = reinterpret_cast<const uint8_t*>(&pixel);
            picture.rgba.insert(picture.rgba.end(), bytes, bytes + 4);
        }
    }
    return picture;
}

#if defined(__3DS__) && defined(BEYOND_SDL_FLAT)
void test_rows(Failures& failures) {
    TestDice dice;
    for (bool opaque : {false, true}) {
        // A 512-square sprite page crosses several unpacking windows. Each window can end inside a row.
        const Pixels picture = make(2, 512, 512, opaque, dice);
        std::vector<uint8_t> file = write_png(picture);
        std::vector<uint8_t> seen;
        const auto append = [](void* out, int y, Bytes row) {
            auto& pixels = *static_cast<std::vector<uint8_t>*>(out);
            if (row.size != 512 * 4 || pixels.size() != static_cast<size_t>(y) * row.size) return false;
            pixels.insert(pixels.end(), row.data, row.data + row.size);
            return true;
        };
        failures.check(read_png_rows(view(file), 512, 512, &seen, append) && seen == picture.rgba, "sprite page in rows");
        seen.clear();
        failures.check(!read_png_rows(view(file), 512, 511, &seen, append) && seen.empty(), "wrong sheet size");
        failures.check(!read_png_rows(view(file), 512, 512, nullptr, [](void*, int y, Bytes) { return y < 16; }), "failed upload");
        file[file.size() - 17] ^= 1;  // Last byte of Adler-32, before the checksum of IDAT and the empty IEND.
        failures.check(!read_png_rows(view(file), 512, 512, &seen, append) && seen == picture.rgba, "wrong final checksum");
    }
}
#endif

void test_both_ways(Failures& failures) {
    TestDice dice;
    for (int round = 0; round < 400; ++round) {
        const int width = 1 + static_cast<int>(dice.below(round < 300 ? 20 : 300)), height = 1 + static_cast<int>(dice.below(round < 300 ? 20 : 200));
        const Pixels picture = make(round % 4, width, height, round % 8 < 4, dice);
        const std::string name = std::to_string(width) + " x " + std::to_string(height) + " of kind " + std::to_string(round % 8);
        const std::vector<uint8_t> file = write_png(picture);
        Pixels read;
        int seen_width = 0, seen_height = 0;
        failures.check(read_png(view(file), read) && read.width == width && read.height == height && read.rgba == picture.rgba, name);
        failures.check(read_png(view(write_png(picture, Packing::kQuick)), read) && read.rgba == picture.rgba, name + " packed quickly");
        failures.check(read_png_size(view(file), seen_width, seen_height) && seen_width == width && seen_height == height, name + ": size");
        for (int i = 0; i < 4; ++i) failures.check(!read_png({file.data(), dice.below(file.size())}, read), name + " cut off");
        for (int i = 0; i < 10; ++i) {
            // Only the names and checksums of chunks may hide a change.
            std::vector<uint8_t> damaged = file;
            damaged[dice.below(i < 5 ? file.size() : 60)] ^= static_cast<uint8_t>(1 + dice.below(255));
            failures.check(!read_png(view(damaged), read) || read.rgba == picture.rgba, name + " damaged");
        }
    }
    Pixels nothing;
    failures.check(write_png(nothing).empty() && !read_png({}, nothing), "nothing at all");
}

// A picture for a display with HDR. We only write those, so this looks at every byte.
void test_wide(Failures& failures) {
    TestDice dice;
    WidePixels picture{7, 5, {}};
    for (int i = 0; i < 7 * 5 * 3; ++i) picture.rgb.push_back(static_cast<uint16_t>(dice.roll()));
    for (const Packing packing : {Packing::kSmall, Packing::kQuick}) {
        const std::vector<uint8_t> file = write_png(picture, packing);
        std::string names;
        std::vector<uint8_t> packed, values, kind;
        const auto number = [&](size_t at) { return static_cast<size_t>(file[at]) << 24 | static_cast<size_t>(file[at + 1]) << 16 | static_cast<size_t>(file[at + 2]) << 8 | file[at + 3]; };
        for (size_t at = 8; at + 12 <= file.size(); at += number(at) + 12) {
            const std::string name(reinterpret_cast<const char*>(&file[at + 4]), 4);
            const uint8_t* const data = &file[at + 8];
            names += name;
            if (name == "IHDR") failures.check(number(at + 8) == 7 && number(at + 12) == 5 && data[8] == 16 && data[9] == 2, "a wide picture: its size and form");
            if (name == "cICP") kind.assign(data, data + number(at));
            if (name == "IDAT") packed.assign(data, data + number(at));
            failures.check(crc32({&file[at + 4], number(at) + 4}) == number(at + 8 + number(at)), "a wide picture: the checksum of " + name);
        }
        failures.check(names == "IHDRcICPIDATIEND" && kind == std::vector<uint8_t>{9, 16, 0, 1}, "a wide picture: " + names);
        bool good = unzip(view(packed), values) && values.size() == 5 * (1 + 7 * 6);
        for (size_t i = 0; good && i < picture.rgb.size(); ++i) {
            const size_t at = i / 21 + 1 + 2 * i;
            good = (values[at] << 8 | values[at + 1]) == picture.rgb[i] && values[i / 21 * 43] == 0;
        }
        failures.check(good, "a wide picture: its numbers");
        Pixels ordinary;
        failures.check(!read_png(view(file), ordinary), "a wide picture is no ordinary one");
    }
    failures.check(write_png(WidePixels{}).empty() && write_png(WidePixels{2, 2, {1, 2, 3}}).empty(), "a wide picture without all of its numbers");
}

void compare(const std::string& folder, Failures& failures) {
    int number = 0;
    for (; has_file(folder + "/" + std::to_string(number) + ".png"); ++number) {
        const std::string name = folder + "/" + std::to_string(number);
        Pixels picture;
        const bool good = read_png(view(read_file(name + ".png")), picture);
        if (!has_file(name + ".rgba")) {  // a form that we do not read
            failures.check(!good, name + ".png should be refused");
        } else if (failures.check(good && picture.rgba == read_file(name + ".rgba"), name + ".png")) {
            failures.check(write_file(name + ".out", write_png(picture)), name + ".out");
        }
    }
    printf("%d files compared\n", number);
}

}  // namespace

int main(int count, char** arguments) {
    Failures failures;
    if (count > 1 && has_file(std::string(arguments[1]) + "/0.png")) compare(arguments[1], failures);
    else test_both_ways(failures), test_wide(failures);
#if defined(__3DS__) && defined(BEYOND_SDL_FLAT)
    test_rows(failures);
#endif
    printf("%d failures\n", failures.count);
    return failures.count ? 1 : 0;
}
