#include "app/pack.h"

#include "system/real_files.h"

namespace beyond {

void Pack::open(const Options& options) {
    const std::string file = "beyond.pack";
    std::vector<std::string> places = {options.additions};
    if (options.additions.empty()) {
        if (own_pack().size > 0) {
            name_ = "the pack inside the program";
            bytes_ = own_pack();
            return;
        }
        places = {options.folder + "/" + file, program_folder() + file};
        missing_ = "there is no " + file + " in " + options.folder + " or beside the program, and no --additions";
    } else {
        missing_ = "there is no file " + options.additions;
    }
    for (const std::string& place : places) {
        if (!read_file(place, file_)) continue;
        name_ = place;
        bytes_ = {file_.data(), file_.size()};
        return;
    }
}

}  // namespace beyond
