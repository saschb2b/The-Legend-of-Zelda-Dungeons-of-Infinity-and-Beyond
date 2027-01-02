// Use the game's actual setup writer with isolated SD folders and a local stand-in for the network.
#include "../../platforms/3ds/prepare.h"

#include <algorithm>
#include <cassert>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string_view>

#include "system/portmaster.h"

namespace fs = std::filesystem;
using namespace beyond;
using namespace beyond::ctr;

namespace {
enum class Reply { Partial, Clock, Stop, Short, File };
struct Screen final : Display {
    int calls = 0, tries = 0, retries = 0, percent = 0;
    Page page = Page::Opening;
    Reply reply = Reply::Partial;
    bool stop = false;
    std::string source;

    void show(Page next, int part) override {
        assert(part >= 0 && part <= 100);
        page = next;
        percent = part;
    }
    bool running() override { return !stop; }
    bool retry(Page reason) override {
        page = reason;
        return ++tries <= retries;
    }
};

void create(const fs::path& file, uint64_t length) {
    std::ofstream out(file, std::ios::binary);
    out.put('x');
    out.close();
    fs::resize_file(file, length);
}
}  // namespace

Result beyond::ctr::download(Package& package, const char* url) {
    auto& screen = static_cast<Screen&>(package.screen);
    const bool mirror = ++screen.calls % 2 == 0;
    assert(std::string_view(url) == (mirror ? portmaster::kSecond : portmaster::kAddress));
    assert(package.length == (mirror ? kNewer.zip_size : OriginalGame{}.zip_size));
    assert(screen.page == (mirror ? Page::Mirror : Page::Connecting));
    assert(package.setup.received() == 0);
    if (screen.reply == Reply::Clock) return Result::Clock;
    if (screen.reply == Reply::File) {
        FileReader source;
        assert(source.open(screen.source) && source.size() == package.length);
        std::vector<uint8_t> block(16384);
        while (package.setup.received() < source.size()) {
            const auto offset = package.setup.received();
            const auto count = static_cast<size_t>(std::min<uint64_t>(block.size(), source.size() - offset));
            assert(source.read(offset, block.data(), count));
            assert(package.put({block.data(), count}, Page::Downloading));
        }
        assert(screen.percent == 100);
        return Result::Ready;
    }
    const uint8_t bytes[] = {'P', 'K', 3, 4};
    if (screen.reply == Reply::Short) {
        assert(package.put({bytes, sizeof(bytes)}, Page::Downloading));
        return Result::Ready;
    }
    screen.stop = screen.reply == Reply::Stop;
    assert(package.put({bytes, sizeof(bytes)}, Page::Downloading) == !screen.stop);
    return Result::Offline;
}

int main(int argc, char** argv) {
    if (argc != 2 && argc != 3) return 1;
    const fs::path parent(argv[1]);
    if (!fs::create_directory(parent)) return 1;
    const auto card = parent / "beyond";
    const auto port = card / "zeldadoi.port", zip = card / "zeldadoi.zip";
    const auto launch = [&](Screen& screen) {
        const bool ok = prepare(card.string(), screen);
        assert(!fs::exists(port.string() + ".new"));
        return ok;
    };

    Screen limit;
    Package small(limit, 3);
    const uint8_t bytes[] = {'P', 'K', 3, 4};
    assert(!small.put({bytes, sizeof(bytes)}, Page::Downloading));
    assert(small.setup.received() == 0);

    Screen empty;
    empty.retries = 1;
    assert(!launch(empty) && empty.calls == 4 && empty.page == Page::Offline);
    assert(!fs::exists(port) && !fs::exists(zip));
    for (auto reply : {Reply::Stop, Reply::Clock, Reply::Short}) {
        Screen attempt;
        attempt.reply = reply;
        create(port, 7);
        assert(!launch(attempt) && fs::file_size(port) == 7);
        if (reply == Reply::Stop) assert(attempt.calls == 1 && attempt.tries == 0);
        if (reply == Reply::Clock) assert(attempt.calls == 1 && attempt.page == Page::Clock);
        if (reply == Reply::Short) assert(attempt.calls == 2 && attempt.page == Page::Offline);
    }
    create(zip, 12);
    Screen bad;
    assert(!launch(bad) && bad.page == Page::WrongZip && bad.calls == 0);
    Screen fallback;
    fallback.retries = 1;
    assert(!launch(fallback) && fallback.calls == 2 && fs::file_size(zip) == 12);
    for (auto size : {OriginalGame{}.size, kNewer.size}) {
        create(port, size);
        Screen installed;
        assert(launch(installed) && installed.calls == 0 && installed.tries == 0);
        fs::rename(port, port.string() + ".before");
        assert(launch(installed) && installed.calls == 0 && fs::file_size(port) == size);
    }
    if (argc == 3) {
        fs::remove(port);
        fs::remove(zip);
        Screen online;
        online.source = argv[2];
        online.reply = Reply::File;
        assert(launch(online) && online.calls == 1 && online.page == Page::Checking && fs::file_size(port) == OriginalGame{}.size);
        assert(launch(online) && online.calls == 1);
    }
    fs::remove_all(parent);
    std::cout << "New 3DS setup, retries, cancellation and offline launch passed\n";
}
