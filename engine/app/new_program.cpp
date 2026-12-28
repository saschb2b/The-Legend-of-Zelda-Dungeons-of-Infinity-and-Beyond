#include "app/new_program.h"

#include "language/keys.h"

namespace beyond {

bool NewProgram::written(bool well, const std::string& reason, Sentence& error) const {
    if (!well) error = {text::menus_updates_says_cannot_store, {{value::folder, folder_}, {value::reason, reason}}};
    return well;
}

bool NewProgram::has_space(uint64_t size, Sentence& error) const {
    constexpr uint64_t kSpare = 1024 * 1024;
    if (free_space(folder_) >= size + kSpare) return true;
    error = {text::menus_updates_says_no_space, {{value::folder, folder_}}};
    return false;
}

bool NewProgram::start(const ReleaseFile& package, const std::string& name, const std::string& place, Sentence& error) {
    package_ = package;
    name_ = name;
    folder_ = place.substr(0, place.find_last_of("/\\"));
    found_ = name.empty();
    if (found_ && !has_space(package.size, error)) return false;
    std::string reason;
    const bool well = file_.open(place, reason);
    return written(well, reason, error);
}

bool NewProgram::put(Bytes bytes, Sentence& error) {
    received_ += bytes.size;
    if (received_ > package_.size) {
        error = {text::menus_updates_says_wrong_file};
        return false;
    }
    checksum_.add(bytes);
    if (!name_.empty()) return ended_ || unpack(bytes, error);
    std::string reason;
    const bool well = file_.write(bytes, reason);
    return written(well, reason, error);
}

bool NewProgram::unpack(Bytes bytes, Sentence& error) {
    std::string reason;
    for (;;) {
        switch (archive_.next(bytes)) {
            case ArchiveStream::kNothing: return true;
            case ArchiveStream::kFile:
                wanted_ = !found_ && archive_.entry().name == name_;
                if (!wanted_) archive_.skip();
                else if (!has_space(archive_.entry().size, error)) return false;
                break;
            case ArchiveStream::kContents:
                if (!file_.write(archive_.contents(), reason)) return written(false, reason, error);
                break;
            case ArchiveStream::kFileEnd: found_ = true; break;
            case ArchiveStream::kEnd: ended_ = true; return true;
            case ArchiveStream::kDamaged: error = {text::menus_updates_says_wrong_file}; return false;
        }
    }
}

bool NewProgram::finish(Sentence& error) {
    if (received_ != package_.size || checksum_.finish() != package_.checksum) {
        error = {text::menus_updates_says_wrong_file};
        return false;
    }
    if (!found_) {
        error = {text::menus_updates_says_no_program};
        return false;
    }
    std::string reason;
    const bool well = file_.finish(reason);
    return written(well, reason, error);
}

}  // namespace beyond
