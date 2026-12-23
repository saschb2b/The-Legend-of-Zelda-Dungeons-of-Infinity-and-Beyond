// Packs and unpacks many kinds of data, also damaged. With a folder that tests/data_compare.py filled it compares with
// Python's zlib: every N.z in it must give N.raw, and what zip makes of N.raw goes to N.out for Python to read.
#include "core/zip.h"

#include <algorithm>

#include "core/base64.h"
#include "tests/files.h"

using namespace beyond;

namespace {

// Data of a kind that packs in its own way.
std::vector<uint8_t> make(int kind, size_t size, Dice& dice) {
    std::vector<uint8_t> data(size);
    const char* const words[] = {"\"name\":", "{\"x\":", "[1.0,", "true", "Link", ",\"items\":", "},", "0.25", "\n  ", "sprite"};
    const size_t distance = 1 + dice.below(size < 40 ? 40 : 40000);
    size_t at = 0;
    while (at < size) {
        if (kind == 0) data[at++] = 0;                                                  // the same byte
        else if (kind == 1) data[at++] = static_cast<uint8_t>(dice.roll());             // nothing to save
        else if (kind == 2) data[at] = at < distance ? static_cast<uint8_t>(dice.roll()) : data[at - distance], ++at;  // repeats
        else if (kind == 3) data[at++] = static_cast<uint8_t>(__builtin_ctz(dice.roll() | 1 << 20));  // some bytes very rare: long codes
        else if (kind == 4) {                                                           // like the save file
            for (const char* word = words[dice.below(10)]; *word && at < size; ++word) data[at++] = static_cast<uint8_t>(*word);
        } else {                                                                        // all of them, piece by piece
            const std::vector<uint8_t> piece = make(static_cast<int>(dice.below(5)), std::min(size - at, 1 + dice.below(70000)), dice);
            std::copy(piece.begin(), piece.end(), data.begin() + static_cast<std::ptrdiff_t>(at));
            at += piece.size();
        }
    }
    return data;
}

void test_both_ways(Failures& failures) {
    Dice dice;
    std::vector<uint8_t> out;
    for (int round = 0; round < 1000; ++round) {
        const int kind = round % 6;
        const size_t size = round < 600 ? static_cast<size_t>(round) : dice.below(round < 960 ? 5000 : 600000);
        const std::vector<uint8_t> raw = make(kind, size, dice);
        const std::string name = "kind " + std::to_string(kind) + " with " + std::to_string(size) + " bytes";
        std::vector<uint8_t> packed = zip(view(raw));
        failures.check(packed.size() <= size + 12 + size / 1000, name + " became larger");
        if (!failures.check(unzip(view(packed), out) && out == raw, name)) continue;
        failures.check(unzip(view(packed), out, size) && out == raw, name + " with its size known");
        failures.check(!unzip(view(packed), out, size + 1) && out.empty(), name + " smaller than expected");
        failures.check(size == 0 || (!unzip(view(packed), out, size - 1) && out.empty()), name + " larger than expected");

        // A part of a stream is never taken for the whole.
        for (int i = 0; i < 4; ++i) {
            failures.check(!unzip({packed.data(), i ? dice.below(packed.size()) : packed.size() - 1}, out), name + " cut off");
        }
        // The checksum finds wrong bytes. Before it has a say, nothing may be written to a wrong place.
        for (int i = 0; i < 6; ++i) {
            std::vector<uint8_t> damaged = packed;
            for (size_t changes = 1 + dice.below(4); changes > 0; --changes) damaged[dice.below(damaged.size())] ^= static_cast<uint8_t>(1 + dice.below(255));
            failures.check(!unzip(view(damaged), out) || out == raw, name + " damaged");
        }
        packed.insert(packed.end(), 5, 0x55);
        failures.check(unzip(view(packed), out) && out == raw, name + " with bytes behind it");
    }
    // Streams of nonsense with a proper beginning.
    for (int round = 0; round < 20000; ++round) {
        std::vector<uint8_t> nonsense = make(1, 2 + dice.below(200), dice);
        nonsense[0] = 0x78;
        nonsense[1] = 0x9C;
        unzip(view(nonsense), out, 100000);
    }
    failures.check(!unzip({}, out), "nothing at all");
}

void test_base64(Failures& failures) {
    const char* const pairs[][2] = {{"", ""}, {"f", "Zg=="}, {"fo", "Zm8="}, {"foo", "Zm9v"}, {"foob", "Zm9vYg=="}, {"fooba", "Zm9vYmE="}, {"foobar", "Zm9vYmFy"}};
    for (const auto& [plain, text] : pairs) {  // RFC 4648, 10
        const std::vector<uint8_t> raw(plain, plain + strlen(plain));
        failures.check(to_base64(view(raw)) == text && from_base64(text) == raw, std::string("base64 of ") + plain);
        failures.check(from_base64(std::string_view(text).substr(0, (raw.size() * 4 + 2) / 3)) == raw, std::string("base64 without = of ") + plain);
    }
    Dice dice;
    for (size_t size = 0; size < 300; ++size) {
        const std::vector<uint8_t> raw = make(1, size, dice);
        std::string text = to_base64(view(raw));
        failures.check(text.size() == (size + 2) / 3 * 4 && from_base64(text) == raw, "base64 of " + std::to_string(size) + " bytes");
        for (size_t at = 76; at < text.size(); at += 78) text.insert(at, "\r\n");
        failures.check(from_base64(text) == raw, "base64 in lines");
    }
}

void compare(const std::string& folder, Failures& failures) {
    std::vector<uint8_t> out;
    int number = 0;
    for (; has_file(folder + "/" + std::to_string(number) + ".raw"); ++number) {
        const std::string name = folder + "/" + std::to_string(number);
        const std::vector<uint8_t> raw = read_file(name + ".raw");
        failures.check(unzip(view(read_file(name + ".z")), out) && out == raw, name + ".z");
        failures.check(write_file(name + ".out", zip(view(raw))), name + ".out");
        const std::string text = to_base64(view(raw));
        failures.check(write_file(name + ".base64", {text.begin(), text.end()}), name + ".base64");
    }
    printf("%d files compared\n", number);
}

}  // namespace

int main(int count, char** arguments) {
    Failures failures;
    if (count > 1 && has_file(std::string(arguments[1]) + "/0.raw")) {
        compare(arguments[1], failures);
    } else {
        test_both_ways(failures);
        test_base64(failures);
    }
    printf("%d failures\n", failures.count);
    return failures.count ? 1 : 0;
}
