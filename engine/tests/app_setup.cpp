// Makes zeldadoi.port out of what the player's device downloads.
//
//   test_app_setup [FOLDER]                    with a small package of its own, in FOLDER/test_app_setup.tmp
//   test_app_setup package ZIP PORT [FOLDER]   with the real one: PortMaster's zeldadoi.zip, and what `unzip -p` gives as
//                                              zeldadoi/zeldadoi.port. Takes about two minutes
//   test_app_setup slow ZIP PORT [FOLDER]      only once each, to see on a slow disk how long the program stands still
//   test_app_setup both OLD_ZIP NEW_ZIP FOLDER    install each in 64 KiB pieces, counting memory
#include "app/setup.h"

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <new>
#if !defined(_WIN32)
#include <csignal>
#include <sys/resource.h>
#endif

#include "tests/archives.h"
#include "tests/system_checks.h"

using namespace beyond;
namespace fs = std::filesystem;

// Counts the memory that is in use.
static size_t used = 0, most_used = 0;
void* operator new(size_t size) {
    constexpr size_t kBefore = alignof(std::max_align_t);
    void* memory = malloc(size + kBefore);
    if (!memory) abort();
    *static_cast<size_t*>(memory) = size;
    most_used = std::max(most_used, used += size);
    return static_cast<char*>(memory) + kBefore;
}
void* operator new(size_t size, const std::nothrow_t&) noexcept { return operator new(size); }
void operator delete(void* memory) noexcept {
    if (!memory) return;
    void* begin = static_cast<char*>(memory) - alignof(std::max_align_t);
    used -= *static_cast<size_t*>(begin);
    free(begin);
}
void operator delete(void* memory, size_t) noexcept { operator delete(memory); }

namespace {

struct Package {
    std::vector<uint8_t> file, zip;  // zeldadoi.port and the ZIP around it
    std::string checksum;
    OriginalGame original() const { return {file.size(), zip.size(), checksum}; }
};

std::string checksum_of(const std::vector<uint8_t>& bytes) {
    Sha256 sum;
    sum.add(view(bytes));
    return sum.finish();
}

double seconds() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }

struct Tester {
    const Package& package;
    fs::path folder;
    std::string path = (folder / "zeldadoi.port").u8string();
    double longest_put = 0, longest_finish = 0;  // of all calls, in seconds

    // Puts bytes in, from the place that has already come on. `size` gives the size of the next piece.
    template <typename Size>
    bool put(Setup& setup, const std::vector<uint8_t>& bytes, size_t end, Size size, std::string& error) {
        while (setup.received() < end) {
            const size_t at = static_cast<size_t>(setup.received()), count = std::min(end - at, size());
            const double before = setup.progress(), begin = seconds();
            if (!setup.put({bytes.data() + at, count}, error)) return false;
            longest_put = std::max(longest_put, seconds() - begin);
            if (setup.received() != at + count || setup.progress() < before || setup.progress() > 1) return check(false, "received and progress"), false;
        }
        return true;
    }
    bool is_there() const { return read_file(path) == package.file; }
    bool nothing_left() const { return !has_file(path + ".new"); }

    // From the beginning to the end. True if the right file is there.
    bool take(const std::vector<uint8_t>& bytes, size_t piece, std::string& error) {
        Setup setup(package.original());
        const bool all = setup.start(folder.u8string(), error) && put(setup, bytes, bytes.size(), [&] { return piece; }, error);
        const double begin = seconds();
        const bool good = all && setup.finish(error);
        longest_finish = std::max(longest_finish, seconds() - begin);
        if (bytes.size() == package.zip.size() || bytes.size() == package.file.size()) check(!good || setup.progress() == 1, "progress at the end");
        return good && is_there();
    }
    void remove() { fs::remove(path); }

    void check_pieces(std::initializer_list<size_t> sizes) {
        for (const std::vector<uint8_t>* source : {&package.zip, &package.file}) {
            for (const size_t size : sizes) {
                remove();
                std::string error;
                longest_put = longest_finish = 0;
                const double begin = seconds();
                const bool good = take(*source, size, error);
                const double took = seconds() - begin;
                check(good && nothing_left(), "pieces of " + std::to_string(size) + " bytes: " + error);
                printf("      %s, %7zu bytes at a time: %.2f seconds. The longest put() took %.1f ms, finish() %.1f ms\n",
                       source == &package.zip ? "the ZIP " : "the file", size, took, longest_put * 1000, longest_finish * 1000);
            }
        }
    }

    // How much memory a Setup takes at most.
    void check_memory() {
        for (const std::vector<uint8_t>* source : {&package.zip, &package.file}) {
            std::string error;
            const size_t before = most_used = used;
            {
                Setup setup(package.original());
                check(setup.start(folder.u8string(), error) && put(setup, *source, source->size(), [] { return size_t{100000}; }, error) &&
                      setup.finish(error), "memory: " + error);
            }
            const size_t took = most_used - before + sizeof(Setup);
            check(took < 1000000, "a setup takes " + std::to_string(took) + " bytes");
            printf("      a setup takes %zu bytes of memory at most\n", took);
        }
    }

    // Broken off somewhere: an older file stays, nothing else does. The same Setup can go on from there.
    void check_broken(int rounds) {
        TestDice dice;
        const std::vector<uint8_t> older = bytes_of("an older file");
        for (int round = 0; round < rounds; round++) {
            const std::vector<uint8_t>& source = round % 2 ? package.file : package.zip;
            const size_t end = dice.below(source.size() - 1), size = 1 + dice.below(1 << dice.below(21));
            const std::string what = "broken off after " + std::to_string(end) + " bytes";
            const auto pieces = [&] { return size < 100 ? 1 + dice.below(2 * size) : size; };
            std::string error;
            write_file(path, older);
            {
                Setup setup(package.original());
                check(setup.start(folder.u8string(), error) && put(setup, source, end, [&] { return std::max<size_t>(size, 50); }, error), what + ": " + error);
                check(!nothing_left(), what + ": it is written under another name");
            }
            check(read_file(path) == older && nothing_left(), what + ": nothing is left");
            if (round % 5 != 0) continue;
            Setup setup(package.original());
            check(setup.start(folder.u8string(), error) && put(setup, source, end, [&] { return std::max<size_t>(size, 50); }, error), what);
            const bool all = &source == &package.zip && end >= view(source).u32(source.size() - 6);  // only the list of files is missing
            check(all || !setup.finish(error), what + ": it is not taken for complete");
            check(all || (put(setup, source, source.size(), pieces, error) && setup.finish(error) && is_there()), what + ": it goes on: " + error);
        }
    }

    // One byte is wrong. Either somebody notices, or it did not matter.
    void check_changed(int rounds) {
        TestDice dice;
        int noticed = 0;
        for (int round = 0; round < rounds; round++) {
            std::vector<uint8_t>& source = const_cast<std::vector<uint8_t>&>(round % 2 ? package.file : package.zip);
            const size_t at = round < 80 ? static_cast<size_t>(round / 2) : dice.below(source.size());  // also each one of the first header
            const uint8_t change = static_cast<uint8_t>(1 + dice.below(255));
            const std::vector<uint8_t> older = bytes_of("an older file");
            write_file(path, older);
            source[at] ^= change;
            std::string error;
            Setup setup(package.original());
            const bool good = setup.start(folder.u8string(), error) && put(setup, source, source.size(), [] { return size_t{200000}; }, error) && setup.finish(error);
            source[at] ^= change;
            const std::string what = "a wrong byte at " + std::to_string(at);
            check(good ? is_there() : !error.empty() && read_file(path) == older, what + " is not noticed");
            check(good || error.find('\n') == error.npos, what + ": " + error);
            noticed += !good;
        }
        check(nothing_left(), "nothing is left");
        printf("      %d packages with a wrong byte, %d of them refused\n", rounds, noticed);
    }

#if !defined(_WIN32)
    // The disk gets full.
    void check_full() {
        signal(SIGXFSZ, SIG_IGN);
        rlimit before{};
        getrlimit(RLIMIT_FSIZE, &before);
        write_file(path, package.file);
        for (const double part : {0.0, 0.3, 0.99999}) {
            rlimit small = before;
            small.rlim_cur = static_cast<rlim_t>(static_cast<double>(package.file.size()) * part);
            if (setrlimit(RLIMIT_FSIZE, &small) != 0) {
                printf("      this system has no limit for files, so a full disk was not tried\n");
                return;
            }
            std::string error;
            Setup setup(package.original());
            const bool good = setup.start(folder.u8string(), error) && put(setup, package.zip, package.zip.size(), [] { return size_t{100000}; }, error) && setup.finish(error);
            setrlimit(RLIMIT_FSIZE, &before);
            check(!good && error.find("cannot be written") != error.npos, "a full disk: " + error);
            check(is_there() && nothing_left(), "the older file is as it was, and nothing is left");
            if (part == 0.3) printf("      %s\n", error.c_str());
        }
    }
#endif
};

std::vector<uint8_t> noise(size_t size, uint32_t seed) {
    TestDice dice{seed};
    std::vector<uint8_t> bytes(size);
    for (uint8_t& byte : bytes) byte = static_cast<uint8_t>(dice.below(3) ? 'a' + dice.below(8) : dice.roll());
    return bytes;
}

Package small_package() {
    Package package;
    package.file = make_archive({{"assets/", {}}, {"assets/game.droid", noise(500000, 7)}, {"assets/data/", {}}, {"assets/data/x", noise(70001, 9)}});
    package.zip = make_archive({{"Zelda Dungeons of Infinity.sh", noise(3000, 1), true}, {"zeldadoi/licenses/", {}}, {"zeldadoi/player", noise(90000, 2), true},
                                {"zeldadoi/plain", noise(5000, 3)}, {"zeldadoi/zeldadoi.port", package.file, true}});
    package.checksum = checksum_of(package.file);
    return package;
}

// What is not the package at all.
void check_others(const fs::path& folder) {
    const Package package = small_package();
    Tester tester{package, folder};
    std::string error;
    const auto refused = [&](const std::vector<uint8_t>& bytes, const char* reason, const std::string& what) {
        for (const size_t piece : {size_t{1}, size_t{1000}, bytes.size() + 1}) {
            tester.remove();
            error.clear();
            check(!tester.take(bytes, piece, error) && error.find(reason) != error.npos, what + ": " + error);
            check(!has_file(tester.path) && tester.nothing_left(), what + " leaves nothing");
        }
    };
    refused({}, "not complete", "nothing");
    refused(bytes_of("<html><body>404 Not Found</body></html>"), "not a ZIP file", "a page of a website");
    refused(make_archive({{"a", bytes_of("a")}, {"zeldadoi.port", package.file, true}}), "not complete", "a ZIP without the file");
    refused(make_archive({}), "not complete", "an empty ZIP");
    std::vector<uint8_t> other = package.file;
    other[100] ^= 1;
    refused(make_archive({{"zeldadoi/zeldadoi.port", other, true}}), "version", "another file of the same size");
    refused(other, "version", "the same not packed");
    other.push_back(0);
    refused(make_archive({{"zeldadoi/zeldadoi.port", other, true}}), "version", "a larger file");
    refused(other, "version", "the same not packed");
    std::vector<uint8_t> twice = package.file;
    twice.insert(twice.end(), package.file.begin(), package.file.end());
    refused(twice, "version", "the file twice");
    refused(make_archive({{"assets/x", bytes_of("x")}}), "not complete", "a small file of the same kind");

    check(tester.take(make_archive({{"zeldadoi/zeldadoi.port", package.file}}), 5000, error), "the first and only entry, not packed: " + error);
    check(tester.take(make_archive({{"zeldadoi/zeldadoi.port", package.file, true}, {"behind", noise(9000, 4), true}}), 5000, error), "with another file behind it: " + error);

    Setup setup(package.original());
    write_file((folder / "file").u8string(), {});
    check(!setup.start((folder / "file/below").u8string(), error) && error.find("cannot be written") != error.npos, "a folder that cannot be made");
    printf("      %s\n", error.c_str());
    check(!install((folder / "nothing").u8string(), folder.u8string(), error) && error.find("there is no file") == 0, "no package to install");
    write_file((folder / "small.zip").u8string(), package.zip);
    check(!install((folder / "small.zip").u8string(), folder.u8string(), error) && error.find("version") != error.npos, "install takes only the real one: " + error);
}

// Keep neither the source nor the result in memory, even in the test.
void from_disk(const char* path, const fs::path& folder, OriginalGame wanted) {
    FileReader source;
    if (!source.open(path)) return check(false, "cannot open the package");
    std::string error;
    const size_t before = most_used = used;
    Setup setup;
    if (!setup.start(folder.u8string(), error)) return check(false, error);
    std::vector<uint8_t> piece(65536);
    while (setup.received() < source.size()) {
        const auto size = static_cast<size_t>(std::min<uint64_t>(piece.size(), source.size() - setup.received()));
        if (!source.read(setup.received(), piece.data(), size)) return check(false, "short read");
        if (!setup.put({piece.data(), size}, error)) return check(false, error);
    }
    const size_t took = most_used - before + sizeof(Setup);
    check(took < 1000000, "under one MB during installation");
    check(setup.expected() == wanted.zip_size && setup.progress() == 1, "the right package");
    if (!setup.finish(error)) return check(false, error);
    check(file_size((folder / "zeldadoi.port").u8string()) == wanted.size, "the right file");
    printf("      %llu bytes installed, peak %zu bytes with the input buffer\n", static_cast<unsigned long long>(wanted.size), took);
}

}  // namespace

int main(int count, char** arguments) {
    if (count == 5 && strcmp(arguments[1], "both") == 0) {
        const fs::path folder = fs::path(arguments[4]) / "test_app_setup.tmp";
        from_disk(arguments[2], folder, {});
        from_disk(arguments[3], folder, kNewer);
        fs::remove_all(folder);
        return result();
    }
    const bool slow = count > 3 && strcmp(arguments[1], "slow") == 0, real = slow || (count > 3 && strcmp(arguments[1], "package") == 0);
    const fs::path root = fs::path(count > (real ? 4 : 1) ? arguments[count - 1] : ".") / "test_app_setup.tmp";
    std::error_code ignored;
    fs::remove_all(root, ignored);
    fs::create_directories(root);
    Package package;
    if (real) {
        package.zip = read_file(arguments[2]);
        package.file = read_file(arguments[3]);
        package.checksum = OriginalGame().checksum;
        check(package.zip.size() == OriginalGame().zip_size && package.file.size() == OriginalGame().size && checksum_of(package.file) == package.checksum,
              "the sizes and the checksum that the program knows");
        std::string error;
        if (slow) {
            Tester{package, root}.check_pieces({65536});
            fs::remove_all(root, ignored);
            return result();
        }
        check(install(arguments[2], (root / "zip").u8string(), error) && read_file((root / "zip/zeldadoi.port").u8string()) == package.file, "install the ZIP: " + error);
        check(install(arguments[3], (root / "file").u8string(), error) && read_file((root / "file/zeldadoi.port").u8string()) == package.file, "install the file: " + error);
    } else {
        package = small_package();
        check_others(root / "others");
    }
    Tester tester{package, root};
    if (real) tester.check_pieces({1, 1000, 65536, 1 << 20});
    else tester.check_pieces({1, 2, 3, 7, 29, 30, 31, 100, 1000, 65536, 1 << 20});
    tester.check_memory();
    tester.check_broken(real ? 50 : 200);
    tester.check_changed(real ? 60 : 500);
#if !defined(_WIN32)
    tester.check_full();
#endif
    fs::remove_all(root, ignored);
    return result();
}
