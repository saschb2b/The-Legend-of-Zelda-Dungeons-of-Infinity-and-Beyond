#include "app/early_shaders.h"

#include <string_view>

#include "app/page_letters.h"
#include "core/archive.h"
#include "system/window.h"

namespace beyond {

bool EarlyShaders::start(Bytes pack, bool bright) {
    std::string unknown;
    Archive archive;
    if (bright) graphics().expect_bright();
    if (!archive.open(pack, unknown) || !graphics().start(Window::find_function, unknown)) return false;
    constexpr std::string_view kFolder = "shaders/", kEnd = ".vsh";
    for (const ArchiveEntry& entry : archive.entries()) {
        const std::string_view file = entry.name;
        if (file.substr(0, kFolder.size()) != kFolder || file.size() < kFolder.size() + kEnd.size() || file.substr(file.size() - kEnd.size()) != kEnd) continue;
        const std::string& name = texts_.emplace_back(file.substr(kFolder.size(), file.size() - kFolder.size() - kEnd.size()));
        const std::string &vertex = texts_.emplace_back(read_shader(archive, name, true)), &fragment = texts_.emplace_back(read_shader(archive, name, false));
        graphics().add_shader(name, vertex, fragment);
    }
    return true;
}

bool EarlyShaders::gives_none() const {
    constexpr int kSome = 3;  // One of them may be broken.
    return drawing_.graphics.count_prepared().all >= kSome && drawing_.graphics.count_kept() == 0;
}

bool EarlyShaders::work(Quality quality, bool title) {
    ask_for(quality, title);
    return shaders_.work();
}

bool EarlyShaders::use(Quality quality, FirstUses::Place place, double seconds) {
    ask_for(quality, place == FirstUses::kTitle);
    return uses_.work(quality, place, shaders_.all_asked_for(), seconds);
}

}  // namespace beyond
