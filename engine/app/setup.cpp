#include "app/setup.h"

#include <algorithm>

#include "system/files.h"

namespace beyond {

namespace {

constexpr std::string_view kNameInZip = "zeldadoi/zeldadoi.port";
constexpr std::string_view kFirstName = "assets/";  // of what lies in zeldadoi.port, which is a ZIP itself
constexpr const char* kAnother = "this is not the version of the original game that is needed, or it was damaged on the way";

}  // namespace

bool Setup::not_written(std::string& error) {
    error = std::string(Files::kPackage) + " cannot be written: " + error;
    cannot_write_ = true;
    return false;
}

bool Setup::start(const std::string& folder, std::string& error) {
    return (make_folder(folder, error) && file_.open(folder + "/" + Files::kPackage, error)) || not_written(error);
}

bool Setup::put(Bytes bytes, std::string& error) {
    received_ += bytes.size;
    if (source_ == Source::kFile) return write(bytes, error);
    for (Bytes rest = bytes;;) {
        switch (archive_.next(rest)) {
            case ArchiveStream::kNothing:
                if (source_ == Source::kUnknown) beginning_.insert(beginning_.end(), bytes.data, bytes.data + bytes.size);
                return true;
            case ArchiveStream::kFile: {
                const ArchiveEntry& entry = archive_.entry();
                if (source_ == Source::kUnknown && entry.name.compare(0, kFirstName.size(), kFirstName) == 0) {
                    source_ = Source::kFile;
                    return write({beginning_.data(), beginning_.size()}, error) && write(bytes, error);
                }
                source_ = Source::kZip;
                if (entry.name != kNameInZip) {
                    archive_.skip();
                } else if (entry.size != original_.size) {
                    error = kAnother;
                    return false;
                }
                break;
            }
            case ArchiveStream::kContents:
                if (!write(archive_.contents(), error)) return false;
                break;
            case ArchiveStream::kFileEnd: break;
            case ArchiveStream::kEnd: return true;
            case ArchiveStream::kDamaged:
                error = "the original game cannot be unpacked: " + archive_.error();
                return false;
        }
    }
}

bool Setup::write(Bytes bytes, std::string& error) {
    if (bytes.size > original_.size - written_) {
        error = kAnother;
        return false;
    }
    written_ += bytes.size;
    checksum_.add(bytes);
    return file_.write(bytes, error) || not_written(error);
}

double Setup::progress() const {
    const uint64_t all = source_ == Source::kZip ? original_.zip_size : original_.size;
    return received_ < all ? static_cast<double>(received_) / static_cast<double>(all) : 1;
}

bool Setup::finish(std::string& error) {
    if (written_ < original_.size) {
        error = "the original game is not complete";
        return false;
    }
    if (checksum_.finish() != original_.checksum) {
        error = kAnother;
        return false;
    }
    return file_.finish(error) || not_written(error);
}

bool install(const std::string& package, const std::string& folder, std::string& error) {
    FileReader file;
    if (!file.open(package)) {
        error = "there is no file " + package;
        return false;
    }
    Setup setup;
    if (!setup.start(folder, error)) return false;
    std::vector<uint8_t> piece(256 * 1024);
    while (setup.received() < file.size()) {
        const size_t count = static_cast<size_t>(std::min<uint64_t>(piece.size(), file.size() - setup.received()));
        if (!file.read(setup.received(), piece.data(), count)) {
            error = package + " cannot be read";
            return false;
        }
        if (!setup.put({piece.data(), count}, error)) return false;
    }
    return setup.finish(error);
}

}  // namespace beyond
