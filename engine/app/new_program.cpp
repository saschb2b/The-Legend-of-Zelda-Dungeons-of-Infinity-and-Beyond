#include "app/new_program.h"

namespace beyond {

namespace {

constexpr const char* kAnother = "What came is not the right file. Please try again.";

}  // namespace

bool NewProgram::not_written(std::string& error) const {
    error = "The new version cannot be stored in " + folder_ + ": " + error + ".";
    return false;
}

bool NewProgram::has_space(uint64_t size, std::string& error) const {
    constexpr uint64_t kSpare = 1024 * 1024;
    if (free_space(folder_) >= size + kSpare) return true;
    error = "There is not enough space for the new version in " + folder_ + ".";
    return false;
}

bool NewProgram::start(const ReleaseFile& package, const std::string& name, const std::string& place, std::string& error) {
    package_ = package;
    name_ = name;
    folder_ = place.substr(0, place.find_last_of("/\\"));
    found_ = name.empty();
    if (found_ && !has_space(package.size, error)) return false;
    return file_.open(place, error) || not_written(error);
}

bool NewProgram::put(Bytes bytes, std::string& error) {
    received_ += bytes.size;
    if (received_ > package_.size) {
        error = kAnother;
        return false;
    }
    checksum_.add(bytes);
    if (name_.empty()) return file_.write(bytes, error) || not_written(error);
    return ended_ || unpack(bytes, error);
}

bool NewProgram::unpack(Bytes bytes, std::string& error) {
    for (;;) {
        switch (archive_.next(bytes)) {
            case ArchiveStream::kNothing: return true;
            case ArchiveStream::kFile:
                wanted_ = !found_ && archive_.entry().name == name_;
                if (!wanted_) archive_.skip();
                else if (!has_space(archive_.entry().size, error)) return false;
                break;
            case ArchiveStream::kContents:
                if (!file_.write(archive_.contents(), error)) return not_written(error);
                break;
            case ArchiveStream::kFileEnd: found_ = true; break;
            case ArchiveStream::kEnd: ended_ = true; return true;
            case ArchiveStream::kDamaged: error = kAnother; return false;
        }
    }
}

bool NewProgram::finish(std::string& error) {
    if (received_ != package_.size || checksum_.finish() != package_.checksum) {
        error = kAnother;
        return false;
    }
    if (!found_) {
        error = "This version has no program for this device.";
        return false;
    }
    return file_.finish(error) || not_written(error);
}

}  // namespace beyond
