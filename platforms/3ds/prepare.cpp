#include "prepare.h"

#include <algorithm>
#include <vector>

#include "system/files.h"
#include "system/portmaster.h"

namespace beyond::ctr {

bool Package::put(Bytes bytes, Page page) {
    if (!screen.running()) {
        stopped = true;
        return false;
    }
    if (bytes.size > length - setup.received() || !setup.put(bytes, error)) return false;
    screen.show(page, static_cast<int>(setup.received() * 100 / length));
    return true;
}

Result Package::finish(Result failure) {
    if (setup.received() != length) return failure;
    screen.show(Page::Checking);
    if (setup.finish(error)) return Result::Ready;
    return setup.cannot_write() ? Result::Card : failure;
}

namespace {

Result read_zip(const std::string& folder, FileReader& zip, Display& screen) {
    if (zip.size() != OriginalGame{}.zip_size && zip.size() != kNewer.zip_size) return Result::WrongZip;
    screen.show(Page::Reading);
    Package package(screen, zip.size());
    if (!package.setup.start(folder, package.error)) return Result::Card;
    std::vector<uint8_t> piece(128 * 1024);
    while (package.setup.received() < zip.size()) {
        const auto start = package.setup.received();
        const size_t count = static_cast<size_t>(std::min<uint64_t>(piece.size(), zip.size() - start));
        if (!zip.read(start, piece.data(), count)) return Result::WrongZip;
        if (!package.put({piece.data(), count}, Page::Reading)) {
            if (package.stopped) return Result::Cancelled;
            return package.setup.cannot_write() ? Result::Card : Result::WrongZip;
        }
    }
    return package.finish(Result::WrongZip);
}

Result fetch(const std::string& folder, Display& screen, bool second) {
    screen.show(second ? Page::Mirror : Page::Connecting);
    Package package(screen, second ? kNewer.zip_size : OriginalGame{}.zip_size);
    if (!package.setup.start(folder, package.error)) return Result::Card;
    const auto result = download(package, second ? portmaster::kSecond : portmaster::kAddress);
    if (package.stopped) return Result::Cancelled;
    if (package.setup.cannot_write()) return Result::Card;
    if (result != Result::Ready) return result;
    return package.finish(Result::Offline);
}

}  // namespace

bool prepare(const std::string& folder, Display& screen) {
    // Finish an interrupted two-step rename before looking for the game or discarding a partial write.
    end_renames(folder, false);
    const auto size = file_size(folder + "/" + Files::kPackage);
    if (size == OriginalGame{}.size || size == kNewer.size) return true;
    std::string error;
    if (!make_folder(folder, error)) {
        screen.retry(Page::Card);
        return false;
    }
    // A previous power cut can leave an incomplete file. Never touch the installed file or the player's ZIP.
    remove_file(folder + "/" + Files::kPackage + ".new");
    FileReader zip;
    bool local = zip.open(folder + "/zeldadoi.zip");
    for (;;) {
        Result result;
        if (!screen.running()) return false;
        if (free_space(folder) < OriginalGame{}.size) {
            result = Result::NoSpace;
        } else if (local) {
            result = read_zip(folder, zip, screen);
        } else {
            result = fetch(folder, screen, false);
            if (result == Result::Offline) result = fetch(folder, screen, true);
        }
        switch (result) {
            case Result::Ready: return true;
            case Result::Cancelled: return false;
            case Result::Card: screen.retry(Page::Card); return false;
            case Result::NoSpace: screen.retry(Page::NoSpace); return false;
            case Result::WrongZip:
                if (!screen.retry(Page::WrongZip)) return false;
                local = false;  // A on this screen explicitly chooses the download.
                break;
            case Result::Offline:
            case Result::Clock:
                if (!screen.retry(result == Result::Clock ? Page::Clock : Page::Offline)) return false;
                break;
        }
    }
}

}  // namespace beyond::ctr
