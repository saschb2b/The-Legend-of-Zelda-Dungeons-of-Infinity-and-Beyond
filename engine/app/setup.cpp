#include "app/setup.h"

#include <algorithm>
#include <iterator>

#include "system/files.h"

namespace beyond {

namespace {

constexpr std::string_view kNameInZip = "zeldadoi/zeldadoi.port";
constexpr std::string_view kFirstName = "assets/";  // of what lies in zeldadoi.port, which is a ZIP itself
constexpr const char* kAnother = "this is not the version of the original game that is needed, or it was damaged on the way";

// The five stored entries in the ZIP inside gamedata.gz. The checksum of the resulting archive
// covers the headers as well as every byte that the game will see.
struct Entry {
    std::string_view name;
    uint32_t at, size, crc;
};
constexpr Entry kFiles[] = {
    {"assets/audiogroup1.dat", 161, 1202928, 0x32b8de1d},
    {"assets/audiogroup2.dat", 1203177, 9336832, 0x6aea6a48},
    {"assets/data/controller_db/controllerblacklist.csv", 19906196, 2333, 0x7a91ebaf},
    {"assets/data/controller_db/controllertypes.csv", 19908640, 11229, 0x741afd93},
    {"assets/game.droid", 71480806, 8779240, 0xb6ac441e},
};

void put_number(std::vector<uint8_t>& out, uint32_t n, int bytes) {
    for (; bytes > 0; --bytes, n >>= 8) out.push_back(static_cast<uint8_t>(n));
}

// A local header and its entry in the central directory (PKWARE APPNOTE, 4.3.7 and 4.3.12).
std::vector<uint8_t> header(const Entry& file, uint32_t at, std::vector<uint8_t>& list) {
    std::vector<uint8_t> out;
    put_number(out, 0x04034b50, 4);
    put_number(out, 20, 2);
    put_number(out, 0, 4);  // no flags, stored
    put_number(out, 0x00210000, 4);  // 1 January 1980
    put_number(out, file.crc, 4);
    put_number(out, file.size, 4);
    put_number(out, file.size, 4);
    put_number(out, static_cast<uint32_t>(file.name.size()), 2);
    put_number(out, 0, 2);
    put_number(list, 0x02014b50, 4);
    put_number(list, 20, 2);
    list.insert(list.end(), out.begin() + 4, out.end());
    list.insert(list.end(), 10, 0);
    put_number(list, at, 4);
    list.insert(list.end(), file.name.begin(), file.name.end());
    out.insert(out.end(), file.name.begin(), file.name.end());
    return out;
}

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
                if (entry.name == "zeldadoi/gamedata.gz" && entry.size == 39878369 && !gzip_ && !written_) {
                    original_ = kNewer;
                    // In this package the gzip header is ten bytes, the trailer eight (RFC 1952).
                    gzip_ = std::make_unique<UnzipStream>(entry.size - 18);
                } else if (entry.name != kNameInZip) {
                    archive_.skip();
                } else if (gzip_ || entry.size != original_.size) {
                    error = kAnother;
                    return false;
                }
                break;
            }
            case ArchiveStream::kContents:
                if (gzip_) {
                    if (!unpack(archive_.contents(), error)) return false;
                } else if (!write(archive_.contents(), error)) return false;
                break;
            case ArchiveStream::kFileEnd: break;
            case ArchiveStream::kEnd: return true;
            case ArchiveStream::kDamaged:
                error = "the original game cannot be unpacked: " + archive_.error();
                return false;
        }
    }
}

bool Setup::unpack(Bytes bytes, std::string& error) {
    const size_t skip = std::min(skip_, bytes.size);
    skip_ -= skip;
    bytes = bytes.part(skip, bytes.size);
    // Stop after the last file we need. This also bounds the work for a damaged stream.
    while (index_ < std::size(kFiles)) {
        const Bytes part = gzip_->next(bytes);
        if (!part.size) {
            if (!gzip_->damaged()) break;
            error = kAnother;
            return false;
        }
        if (!keep(part, error)) return false;
    }
    return true;
}

bool Setup::keep(Bytes bytes, std::string& error) {
    const size_t begin = expanded_;
    expanded_ += bytes.size;
    while (index_ < std::size(kFiles)) {
        const Entry& entry = kFiles[index_];
        if (expanded_ <= entry.at) break;
        if (begin <= entry.at) {
            const auto start = header(entry, static_cast<uint32_t>(written_), list_);
            if (!write({start.data(), start.size()}, error)) return false;
        }
        const size_t end = entry.at + entry.size;
        const size_t from = std::max<size_t>(begin, entry.at);
        if (!write(bytes.part(from - begin, end - from), error)) return false;
        if (expanded_ < end) break;
        if (++index_ == std::size(kFiles)) {
            const auto size = static_cast<uint32_t>(list_.size());
            put_number(list_, 0x06054b50, 4);
            put_number(list_, 0, 4);
            put_number(list_, std::size(kFiles), 2);
            put_number(list_, std::size(kFiles), 2);
            put_number(list_, size, 4);
            put_number(list_, static_cast<uint32_t>(written_), 4);
            put_number(list_, 0, 2);
            return write({list_.data(), list_.size()}, error);
        }
    }
    return true;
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
