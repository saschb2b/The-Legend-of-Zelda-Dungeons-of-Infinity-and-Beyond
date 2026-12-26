// Packs and unpacks many kinds of data, also damaged. With a folder that tests/data_compare.py filled it compares with
// Python's zlib: every N.z in it must give N.raw, and what zip makes of N.raw goes to N.out for Python to read.
#include "core/zip.h"

#include <algorithm>

#include "core/base64.h"
#include "core/unzip_stream.h"
#include "tests/files.h"

using namespace beyond;

namespace {

// Data of a kind that packs in its own way.
std::vector<uint8_t> make(int kind, size_t size, TestDice& dice) {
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

// Unpacks the data in a zlib stream while they arrive in pieces of up to `most` bytes. False if that does not end well.
bool unzip_in_pieces(Bytes stream, size_t most, TestDice& dice, std::vector<uint8_t>& out) {
    out.clear();
    if (stream.size < 6) return false;
    Bytes rest = stream.part(2, stream.size - 6);  // without the zlib header and the checksum
    UnzipStream unpacking(rest.size);
    while (rest.size > 0 && !unpacking.damaged()) {
        const std::vector<uint8_t> piece(rest.data, rest.data + std::min(rest.size, 1 + dice.below(most)));  // so that sanitizers see its end
        rest = rest.part(piece.size(), rest.size);
        Bytes in = view(piece);
        for (Bytes some = unpacking.next(in); some.size > 0; some = unpacking.next(in)) out.insert(out.end(), some.data, some.data + some.size);
        if (in.size > 0 && !unpacking.damaged()) return false;
    }
    return unpacking.ended();
}

void test_both_ways(Failures& failures) {
    TestDice dice, limits;
    std::vector<uint8_t> out;
    for (int round = 0; round < 1000; ++round) {
        const int kind = round % 6;
        const size_t size = round < 600 ? static_cast<size_t>(round) : dice.below(round < 960 ? 5000 : 600000);
        const std::vector<uint8_t> raw = make(kind, size, dice);
        const std::string name = "kind " + std::to_string(kind) + " with " + std::to_string(size) + " bytes";
        std::vector<uint8_t> packed = zip(view(raw));
        failures.check(packed.size() <= size + 12 + size / 1000, name + " became larger");
        if (!failures.check(unzip(view(packed), out) && out == raw, name)) continue;
        const std::vector<uint8_t> quick = zip(view(raw), Packing::kQuick);
        failures.check(quick.size() <= size + 12 + size / 1000 && unzip(view(quick), out) && out == raw, name + " packed quickly");
        failures.check(unzip(view(packed), out, size) && out == raw, name + " with its size known");
        failures.check(!unzip(view(packed), out, size + 1) && out.empty(), name + " smaller than expected");
        failures.check(size == 0 || (!unzip(view(packed), out, size - 1) && out.empty()), name + " larger than expected");
        failures.check(unzip_at_most(view(packed), out, size) && out == raw, name + " with room for all of it");
        const size_t less = size > 0 ? limits.below(size) : 0;
        std::vector<uint8_t> part;
        failures.check(size == 0 || (!unzip_at_most(view(packed), part, less) && part.empty() && part.capacity() < 4 * packed.size() + 2 * less + 1000),
                       name + " with less room");
        for (const size_t most : {size_t{1}, size_t{100}, size_t{1000000}}) {
            if (most > 1 || size < 20000) failures.check(unzip_in_pieces(view(packed), most, dice, out) && out == raw, name + " in pieces");
        }

        // A part of a stream is never taken for the whole.
        for (int i = 0; i < 4; ++i) {
            const size_t rest = i ? dice.below(packed.size()) : packed.size() - 1;
            failures.check(!unzip({packed.data(), rest}, out), name + " cut off");
            failures.check(!unzip_in_pieces({packed.data(), rest}, 500, dice, out), name + " in pieces cut off");
        }
        // The checksum finds wrong bytes. Before it has a say, nothing may be written to a wrong place.
        for (int i = 0; i < 6; ++i) {
            std::vector<uint8_t> damaged = packed;
            for (size_t changes = 1 + dice.below(4); changes > 0; --changes) damaged[dice.below(damaged.size())] ^= static_cast<uint8_t>(1 + dice.below(255));
            failures.check(!unzip(view(damaged), out) || out == raw, name + " damaged");
            unzip_in_pieces(view(damaged), 3000, dice, out);  // without the checksum it cannot find all of them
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
        unzip_in_pieces(view(nonsense), 1 + dice.below(200), dice, out);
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
    TestDice dice;
    for (size_t size = 0; size < 300; ++size) {
        const std::vector<uint8_t> raw = make(1, size, dice);
        std::string text = to_base64(view(raw));
        failures.check(text.size() == (size + 2) / 3 * 4 && from_base64(text) == raw, "base64 of " + std::to_string(size) + " bytes");
        for (size_t at = 76; at < text.size(); at += 78) text.insert(at, "\r\n");
        failures.check(from_base64(text) == raw, "base64 in lines");
    }
}

void compare(const std::string& folder, Failures& failures) {
    TestDice dice;
    std::vector<uint8_t> out;
    int number = 0;
    for (; has_file(folder + "/" + std::to_string(number) + ".raw"); ++number) {
        const std::string name = folder + "/" + std::to_string(number);
        const std::vector<uint8_t> raw = read_file(name + ".raw");
        const std::vector<uint8_t> packed = read_file(name + ".z");
        failures.check(unzip(view(packed), out) && out == raw, name + ".z");
        for (const size_t most : {10, 1000, 100000}) failures.check(unzip_in_pieces(view(packed), most, dice, out) && out == raw, name + ".z in pieces");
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
