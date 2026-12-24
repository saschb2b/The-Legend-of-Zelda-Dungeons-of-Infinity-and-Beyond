// Reads archives that are made here, whole and in pieces, also hostile and damaged ones. With a folder that tests/data_compare.py
// filled it reads every N.zip in it and writes what it found to N.out for Python to compare.
#include "core/archive.h"

#include <algorithm>

#include "core/sha256.h"
#include "core/zip.h"
#include "tests/archives.h"
#include "tests/files.h"

using namespace beyond;

namespace {

std::string sha256(Bytes in) {
    Sha256 sum;
    sum.add(in);
    return sum.finish();
}

void test_checksums(Failures& failures) {
    const auto is = [&](std::string_view text, const char* wanted) {
        failures.check(sha256(view(bytes_of(text))) == wanted, "SHA-256 of " + std::string(text.substr(0, 20)));
    };
    // From the examples that go with FIPS 180-4.
    is("", "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
    is("abc", "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    is("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq", "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1");
    is(std::string(1000000, 'a'), "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0");
    failures.check(crc32(view(bytes_of("123456789"))) == 0xCBF43926 && crc32({}) == 0, "CRC-32");

    TestDice dice;
    std::vector<uint8_t> data(3000);
    for (uint8_t& byte : data) byte = static_cast<uint8_t>(dice.roll());
    for (int round = 0; round < 500; ++round) {
        const Bytes all = {data.data(), dice.below(data.size())};
        Sha256 sum;
        uint32_t crc = 0;
        for (size_t at = 0; at < all.size;) {
            const Bytes piece = all.part(at, 1 + dice.below(200));
            sum.add(piece);
            crc = crc32(piece, crc);
            at += piece.size;
        }
        uint32_t slow = 0xFFFFFFFF;
        for (size_t i = 0; i < all.size; ++i) {
            slow ^= all.data[i];
            for (int bit = 0; bit < 8; ++bit) slow = slow >> 1 ^ (slow & 1 ? 0xEDB88320 : 0);
        }
        failures.check(sum.finish() == sha256(all) && crc == crc32(all) && crc == ~slow, "checksums of pieces of " + std::to_string(all.size) + " bytes");
    }
}

// --- Reading them ----------------------------------------------------------------------------------------------------------------

struct Result {
    std::vector<std::pair<std::string, std::vector<uint8_t>>> files;
    std::string error;
};

Result read_whole(const std::vector<uint8_t>& archive) {
    Result result;
    Archive reader;
    bool inside = true;
    const Archive::Read read = [&](uint64_t at, uint8_t* to, size_t count) {
        const bool good = view(archive).has(static_cast<size_t>(at), count);
        inside = inside && good;
        if (good && count) memcpy(to, archive.data() + at, count);
        return good;
    };
    if (!reader.open(archive.size(), read, result.error)) return result;
    for (const ArchiveEntry& entry : reader.entries()) {
        std::vector<uint8_t> contents;
        if (reader.find(entry.name) != &entry) result.error = "find does not find it";
        const bool good = reader.read(entry, contents, result.error);
        std::vector<uint8_t> same(good ? contents.size() : std::min<size_t>(entry.size, archive.size()));
        std::string error;
        if (same.size() == entry.size && (reader.read(entry, same.data(), error) != good || (good ? contents != same : error != result.error))) {
            result.error = "both ways of reading differ";
        }
        if (!good) return result;
        result.files.emplace_back(entry.name, contents);
    }
    if (!inside) result.error = "it asks for bytes outside";
    if (reader.find("nothing") || reader.find("")) result.error = "find finds what is not there";
    return result;
}

Result read_in_pieces(const std::vector<uint8_t>& archive, size_t most, TestDice& dice, bool skips = false) {
    Result result;
    ArchiveStream stream;
    for (size_t at = 0; at < archive.size();) {
        const Bytes piece = view(archive).part(at, 1 + dice.below(most));
        const std::vector<uint8_t> copy(piece.data, piece.data + piece.size);  // so that sanitizers see its end
        at += piece.size;
        Bytes in = view(copy);
        while (true) {
            const ArchiveStream::Found found = stream.next(in);
            if (found == ArchiveStream::kNothing) break;
            if (found == ArchiveStream::kEnd) return result;
            if (found == ArchiveStream::kDamaged) {
                result.error = stream.error().empty() ? "no reason" : stream.error();
                return result;
            }
            if (found == ArchiveStream::kFile) {
                result.files.emplace_back(stream.entry().name, std::vector<uint8_t>());
                if (skips && result.files.size() % 2 == 0) stream.skip();
            }
            if (found == ArchiveStream::kContents) add(result.files.back().second, {stream.contents().data, stream.contents().data + stream.contents().size});
        }
        if (in.size > 0) result.error = "something is left over";
    }
    result.error = "it has no end";
    return result;
}

std::vector<ArchivedFile> some_files(TestDice& dice, size_t largest) {
    std::vector<ArchivedFile> files;
    const size_t count = dice.below(6);
    for (size_t i = 0; i < count; ++i) {
        ArchivedFile file;
        file.name = "folder " + std::to_string(i % 2) + "/file " + std::to_string(i);
        file.packed = dice.below(2) == 0;
        file.contents.resize(dice.below(3) ? dice.below(largest) : 0);
        const size_t kinds = 1 + dice.below(255);
        for (uint8_t& byte : file.contents) byte = static_cast<uint8_t>(dice.below(kinds));
        if (dice.below(8) == 0) file = {"folder " + std::to_string(i) + "/", {}, false};
        files.push_back(file);
    }
    return files;
}

bool same(const Result& result, const std::vector<ArchivedFile>& files) {
    return result.error.empty() && result.files.size() == files.size() &&
           std::equal(files.begin(), files.end(), result.files.begin(), [](const ArchivedFile& a, const auto& b) { return a.name == b.first && a.contents == b.second; });
}

void test_good(Failures& failures) {
    TestDice dice;
    for (int round = 0; round < 600; ++round) {
        const std::vector<ArchivedFile> files = some_files(dice, round % 20 ? 3000 : 300000);
        const std::string comment = round % 3 ? "" : std::string(dice.below(round % 30 ? 100 : 65536), 'P');
        const std::vector<uint8_t> archive = make_archive(files, comment, dice.below(3) ? 0 : dice.below(100));
        const std::string name = "archive " + std::to_string(round);
        const Result whole = read_whole(archive);
        failures.check(same(whole, files), name + ": " + whole.error);
        for (const size_t most : {size_t{1}, size_t{300}, archive.size()}) {
            const Result pieces = read_in_pieces(archive, most, dice);
            failures.check(same(pieces, files), name + " in pieces up to " + std::to_string(most) + ": " + pieces.error);
        }
        Result skipped = read_in_pieces(archive, 1000, dice, true);
        for (size_t i = 1; i < skipped.files.size(); i += 2) {
            failures.check(skipped.files[i].second.empty(), name + ": something of a skipped file");
            skipped.files[i].second = files[i].contents;
        }
        failures.check(same(skipped, files), name + " with files skipped: " + skipped.error);
    }
}

void test_hostile(Failures& failures) {
    TestDice dice;
    // Both readers have to refuse it, and to say why.
    const auto refuse = [&](const std::vector<ArchivedFile>& files, const char* reason, bool only_list = false) {
        const std::vector<uint8_t> archive = make_archive(files);
        const std::string whole = read_whole(archive).error, pieces = read_in_pieces(archive, 50, dice).error;
        failures.check(whole.find(reason) != whole.npos, std::string("not \"") + reason + "\" but \"" + whole + "\"");
        if (!only_list) failures.check(pieces.find(reason) != pieces.npos, std::string("in pieces not \"") + reason + "\" but \"" + pieces + "\"");
    };
    const std::vector<uint8_t> contents = bytes_of("something something something");
    for (const std::string name : {"", "/", "/etc/x", "../x", "a/../x", "a/..", "..", ".", "./x", "a//x", "a/./x", "a\\x", "..\\x", "C:/x", "C:x", "x:stream", "a\nb", "a//"}) {
        refuse({{name, contents}}, "a file with the name");
    }
    refuse({{std::string("a\0b", 3), contents}}, "\"a?b\"");
    refuse({{std::string(3000, 'a') + "\\", contents}}, "aaa…\"");
    const auto broken = [&](bool packed, auto change) {
        ArchivedFile file = {"x", contents, packed};
        change(file);
        return std::vector<ArchivedFile>{{"before", contents, true}, file, {"after", contents}};
    };
    refuse(broken(true, [](ArchivedFile& file) { file.flags = 1; }), "password");
    refuse(broken(true, [](ArchivedFile& file) { file.method = 1; }), "unknown way");
    refuse(broken(false, [](ArchivedFile& file) { file.method = 12; }), "unknown way");
    for (const bool packed : {true, false}) {
        refuse(broken(packed, [](ArchivedFile& file) { file.checksum = 1; }), "\"x\" is damaged");
        refuse(broken(packed, [](ArchivedFile& file) { file.size = file.packed_size = 1000000; }), "\"x\" does not lie inside", true);
    }
    for (const int size : {-1, 1, 5000}) {
        refuse(broken(true, [&](ArchivedFile& file) { file.size = size; }), "\"x\" is damaged");
        refuse(broken(false, [&](ArchivedFile& file) { file.size = size; }), "wrong size");
    }
    refuse(broken(true, [](ArchivedFile& file) { file.size = 1 << 30; }), "wrong size");
    refuse(broken(true, [](ArchivedFile& file) { file.size = -1 - static_cast<int>(file.contents.size()); }), "too large");
    refuse(broken(true, [](ArchivedFile& file) { file.packed_size = -1; }), "\"x\" is damaged");
    refuse(broken(true, [](ArchivedFile& file) { file.packed_size = 1; }), "\"x\" is damaged");
    refuse(broken(true, [](ArchivedFile& file) { file.at = 1; }), "\"x\" is damaged", true);
    refuse(broken(true, [](ArchivedFile& file) { file.at = -1000000; }), "does not lie inside", true);
    refuse({{"x", contents}, {"y", contents}, {"x", contents}}, "two files with the name \"x\"", true);

    // Sizes that only stand behind a file: the list has them, so only the other reader has to refuse it.
    const std::vector<uint8_t> behind = make_archive(broken(true, [](ArchivedFile& file) { file.flags = 8; }));
    failures.check(read_whole(behind).error.empty(), "sizes behind the file");
    failures.check(read_in_pieces(behind, 50, dice).error.find("only stands behind it") != std::string::npos, "sizes behind the file in pieces");

    for (const std::vector<uint8_t>& nothing : {std::vector<uint8_t>(), bytes_of("no archive"), std::vector<uint8_t>(100000, 'P'), std::vector<uint8_t>(22, 0)}) {
        failures.check(read_whole(nothing).error.find("not a ZIP file") != std::string::npos, "nothing: " + read_whole(nothing).error);
        if (!nothing.empty()) failures.check(read_in_pieces(nothing, 50, dice).error == "this is not a ZIP file", "nothing in pieces");
    }
    // Something that cannot be read.
    Archive archive;
    std::string error;
    failures.check(!archive.open(1000, [](uint64_t, uint8_t*, size_t) { return false; }, error) && error == "it cannot be read", error);
}

// Whatever is changed: no crash, no endless loop, and a file that is read is the right one or lies in a skipped part.
void test_damaged(Failures& failures, int rounds) {
    TestDice dice;
    int whole_good = 0, pieces_good = 0;
    for (int round = 0; round < rounds; ++round) {
        const std::vector<ArchivedFile> files = some_files(dice, 400);
        std::vector<uint8_t> archive = make_archive(files);
        if (round % 4 == 0) {
            archive.resize(dice.below(archive.size()));
        } else {
            for (size_t changes = 1 + dice.below(3); changes > 0; --changes) {
                // Mostly in the headers, where they do the most.
                const size_t at = dice.below(2) ? dice.below(archive.size()) : archive.size() - 1 - dice.below(std::min<size_t>(archive.size(), 100));
                archive[at] = dice.below(2) ? static_cast<uint8_t>(dice.roll()) : static_cast<uint8_t>(archive[at] ^ 1 << dice.below(8));
            }
        }
        for (const bool whole : {true, false}) {
            const Result result = whole ? read_whole(archive) : read_in_pieces(archive, 200, dice);
            if (!result.error.empty()) continue;
            (whole ? whole_good : pieces_good)++;
            for (const auto& [name, contents] : result.files) {
                const auto is_it = [&, &contents = contents](const ArchivedFile& file) { return file.contents == contents; };
                failures.check(contents.empty() || std::any_of(files.begin(), files.end(), is_it), "round " + std::to_string(round) + ": wrong contents");
            }
        }
    }
    printf("%d damaged archives, without an error: %d as a whole and %d in pieces\n", rounds, whole_good, pieces_good);
}

void compare(const std::string& folder, Failures& failures) {
    TestDice dice;
    int number = 0;
    for (; has_file(folder + "/" + std::to_string(number) + ".zip"); ++number) {
        const std::string name = folder + "/" + std::to_string(number);
        const std::vector<uint8_t> archive = read_file(name + ".zip");
        const Result whole = read_whole(archive), pieces = read_in_pieces(archive, 1 + dice.below(100000), dice);
        failures.check(whole.error == pieces.error && whole.files == pieces.files, name + ".zip: " + whole.error + " or " + pieces.error);
        std::string text = whole.error;
        for (const auto& [file, contents] : whole.files) text += sha256(view(contents)) + " " + file + "\n";
        failures.check(write_file(name + ".out", bytes_of(text)), name + ".out");
    }
    printf("%d files compared\n", number);
}

}  // namespace

// test_core_archive [ROUNDS]     damages so many archives, 20000 if left out
// test_core_archive FOLDER
int main(int count, char** arguments) {
    Failures failures;
    if (count > 1 && has_file(std::string(arguments[1]) + "/0.zip")) {
        compare(arguments[1], failures);
    } else {
        test_checksums(failures);
        test_good(failures);
        test_hostile(failures);
        test_damaged(failures, count > 1 ? atoi(arguments[1]) : 20000);
    }
    printf("%d failures\n", failures.count);
    return failures.count ? 1 : 0;
}
