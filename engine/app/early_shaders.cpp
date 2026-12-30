#include "app/early_shaders.h"

#include <algorithm>
#include <cstdio>
#include <string_view>

#include "app/page_letters.h"
#include "core/archive.h"
#include "draw/kept_programs.h"
#include "system/window.h"
#include "view/driver_trial.h"

namespace beyond {

namespace {

void add_pack_shaders(Bytes pack, std::deque<std::string>& texts, Graphics& graphics) {
    std::string unknown;
    Archive archive;
    if (!archive.open(pack, unknown)) return;
    constexpr std::string_view kFolder = "shaders/", kEnd = ".vsh";
    std::vector<std::string> names;
    for (const ArchiveEntry& entry : archive.entries()) {
        const std::string_view file = entry.name;
        if (file.substr(0, kFolder.size()) != kFolder || file.size() < kFolder.size() + kEnd.size() || file.substr(file.size() - kEnd.size()) != kEnd) continue;
        names.emplace_back(file.substr(kFolder.size(), file.size() - kFolder.size() - kEnd.size()));
    }
    std::sort(names.begin(), names.end());
    for (const std::string& found : names) {
        const std::string& name = texts.emplace_back(found);
        const std::string &vertex = texts.emplace_back(read_shader(archive, name, true)), &fragment = texts.emplace_back(read_shader(archive, name, false));
        graphics.add_shader(name, vertex, fragment);
    }
}

}  // namespace

bool EarlyShaders::start(Bytes pack, bool bright) {
    std::string unknown;
    Archive archive;
    if (bright) graphics().expect_bright();
    if (!archive.open(pack, unknown) || !graphics().start(Window::find_function, unknown)) return false;
    add_pack_shaders(pack, texts_, graphics());
    return true;
}

#ifdef __APPLE__
bool EarlyShaders::try_one(int which) {
    constexpr Quality kLow = Quality::kSmallest;
    shaders_.choose(kLow);  // adds the texts, without asking the driver for the other shaders
    const int samples[] = {shaders_[ShaderSet::kGlow], grove_.shaders().front(), shaders_[ShaderSet::kCard], shaders_[ShaderSet::kFloorLight]};
    static_assert(std::size(samples) == DriverTrial::kCount);
    const int shader = samples[which];
    if (!graphics().shader_works(shader)) return false;
    FirstUses picture(graphics());
    picture.work(kLow, FirstUses::kTitle, {shader}, 0);
    picture.stop();
    return picture.done().count == 1;
}
#endif

bool EarlyShaders::gives_none() const {
    constexpr int kSome = 3;  // One of them may be broken.
    return drawing_.graphics.count_prepared().all >= kSome && drawing_.graphics.count_kept() == 0;
}

std::vector<int> EarlyShaders::for_start(Quality quality, bool bright, bool around) {
    shaders_.want_bright(bright);
    if (around && graphics().has_depths()) shaders_.see_around(horizon_.shaders(quality));
    ask_for(quality, false);
    auto all = shaders_.for_first_picture();
    // Normally the first call of ShaderSet::work finds the pages. Here it would also begin to link them in every process.
    for (const int shader : graphics().find_shaders("shd_")) {
        if (std::find(all.begin(), all.end(), shader) == all.end()) all.push_back(shader);
    }
    return all;
}

std::string EarlyShaders::fingerprint(Bytes pack, bool bright) {
    std::deque<std::string> texts;
    Drawing drawing;
    Graphics& graphics = drawing.graphics;
    add_pack_shaders(pack, texts, graphics);
    ShaderSet shaders(graphics, false);
    Heights heights(drawing, shaders, -1);
    Grove grove(graphics, shaders);
    Horizon horizon(drawing, shaders, -1);
    shaders.want_bright(bright);
    uint64_t sum = 14695981039346656037ull;
    const auto mix = [&](uint64_t value) { sum = (sum ^ value) * 1099511628211ull; };
    for (int i = 0; i < kQualities; i++) {
        const auto quality = static_cast<Quality>(i);
        shaders.see_around(horizon.shaders(quality));
        shaders.ask_for(quality, Vista::shaders_of(heights, grove, quality), false);
        for (const int shader : shaders.for_first_picture()) {
            mix(KeptPrograms::key_of(graphics.vertex_text(shader), graphics.fragment_text(shader)));
        }
    }
    for (const int shader : graphics.find_shaders("shd_")) {
        mix(KeptPrograms::key_of(graphics.vertex_text(shader), graphics.fragment_text(shader)));
    }
    char out[24];
    std::snprintf(out, sizeof out, "v2-%016llx", static_cast<unsigned long long>(sum));
    return out;
}

bool EarlyShaders::work(Quality quality, bool title) {
    ask_for(quality, title);
    return shaders_.work();
}

bool EarlyShaders::work_around(Quality quality) {
    if (!graphics().has_depths()) return false;
    shaders_.see_around(horizon_.shaders(quality));
    ask_for(quality, false);
    return shaders_.work();
}

bool EarlyShaders::use(Quality quality, FirstUses::Place place, double seconds) {
    ask_for(quality, place == FirstUses::kTitle);
    return uses_.work(quality, place, shaders_.all_asked_for(), seconds);
}

bool EarlyShaders::use_around(Quality quality, double seconds) {
    if (!graphics().has_depths()) return false;
    shaders_.see_around(horizon_.shaders(quality));
    ask_for(quality, false);
    return uses_.work(quality, FirstUses::kAround, shaders_.all_asked_for(), seconds);
}

}  // namespace beyond
