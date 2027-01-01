#include "app/pack.h"

#include <memory>

#include "system/real_files.h"

namespace beyond {

void Pack::open(const Options& options) {
    const std::string file = "beyond.pack";
    std::vector<std::string> places = {options.additions};
    if (options.additions.empty()) {
        if (own_pack().size > 0) {
            name_ = "the pack inside the program";
            bytes_ = own_pack();
            size_ = bytes_.size;
            return;
        }
        places = {options.folder + "/" + file, program_folder() + file};
        missing_ = "there is no " + file + " in " + options.folder + " or beside the program, and no --additions";
    } else {
        missing_ = "there is no file " + options.additions;
    }
    for (const std::string& place : places) {
#if defined(__3DS__)
        // Keep the full model and letter archive on storage instead of holding a second copy in main RAM.
        const auto reader = std::make_shared<FileReader>();
        if (!reader->open(place) || reader->size() == 0) continue;
        name_ = place;
        size_ = reader->size();
        read_ = [reader](uint64_t at, uint8_t* to, size_t count) { return reader->read(at, to, count); };
        return;
#else
        if (!read_file(place, file_)) continue;
        name_ = place;
        bytes_ = {file_.data(), file_.size()};
        size_ = bytes_.size;
        return;
#endif
    }
}

}  // namespace beyond
