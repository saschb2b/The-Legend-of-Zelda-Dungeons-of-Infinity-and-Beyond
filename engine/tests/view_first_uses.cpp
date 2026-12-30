// The list of the ways in which the view's shaders draw (view/first_uses.h): every name in it is that of a shader, and each use is one drawing that leaves
// nothing behind. What is missing there is no mistake, so this only says how much it is.
#include <algorithm>
#include <set>
#include <string>
#include <vector>

#include "draw/drawing.h"
#include "draw_context.h"
#include "system_checks.h"
#include "view/first_uses.h"
#include "view/grove.h"
#include "view/heights.h"
#include "view/horizon.h"
#include "view/shader_set.h"
#include "view/vista.h"

using namespace beyond;

namespace {

struct Shaders {
    explicit Shaders(Drawing& drawing) : set(drawing.graphics, false), heights(drawing, set, -1), grove(drawing.graphics, set), horizon(drawing, set, -1) {}
    ShaderSet set;
    Heights heights;
    Grove grove;
    Horizon horizon;

    std::vector<int> of(Quality quality, bool around = false) {
        if (around) set.see_around(horizon.shaders(quality));
        set.choose(quality);
        set.ask_for(quality, Vista::shaders_of(heights, grove, quality));
        return set.all_asked_for();
    }
};

void test_names(Drawing& drawing) {
    // Some of the view's are made of the shader with which the game draws its own things. Nobody draws with them here.
    drawing.graphics.add_shader("shd_PixelRender", "void main() {}", "void main() {}");
    Shaders shaders(drawing);
    const std::vector<std::string_view> listed = FirstUses::names();
    std::set<std::string_view> known;
    for (int quality = 0; quality < kQualities; quality++) {
        std::string missing;
        int count = 0, all = 0;
        for (const int shader : shaders.of(static_cast<Quality>(quality), true)) {
            const std::string_view name = drawing.graphics.shader_name(shader);
            known.insert(name);
            all++;
            if (std::find(listed.begin(), listed.end(), name) != listed.end()) continue;
            count++;
            missing.append(missing.empty() ? " " : ", ").append(name);
        }
        printf("quality %d: %d of %d shaders are not in the list:%s\n", quality + 1, count, all, missing.c_str());
    }
    shaders.set.want_bright(true);
    for (const int shader : shaders.of(Quality::kBest)) known.insert(drawing.graphics.shader_name(shader));
    // Those of our pages lie in the pack, and are not here.
    for (const std::string_view name : listed) {
        check(known.count(name) || name.substr(0, 4) == "shd_", "there is no shader \"" + std::string(name) + "\" any more");
    }
}

// The window may make textures while the other context works, but never submits a duplicate program.
void test_title_queue(Drawing& drawing) {
    Shaders shaders(drawing);
    ShaderSet& set = shaders.set;
    const Quality quality = Quality::kFull;
    set.ask_for(quality, Vista::shaders_of(shaders.heights, shaders.grove, quality), true);
    const auto title = set.for_first_picture();
    const auto rooms = set.for_rooms();
    check(!title.empty() && !rooms.empty(), "the title and the rooms each have work");
    for (const int shader : rooms) {
        check(std::find(title.begin(), title.end(), shader) == title.end(), "the rooms can wait");
    }
    const int before = test::calls["CompileShader"];
    check(set.work(0.5) && set.share() >= 0.5 && !set.ready(quality), "the light moves while the title waits");
    check(test::calls["CompileShader"] == before, "the window leaves compilation to the other context");
    set.work();
    check(test::calls["CompileShader"] > before, "without the worker the window takes over");
}

int drawings() { return test::calls["DrawArrays"] + test::calls["DrawElements"]; }

// Mesa translates a shader once more for each way in which it draws, and needs a second for a large one. These are small, and draw in most of the ways.
const std::set<std::string_view> kSmall = {"shape", "touch", "figure", "rain", "soft down", "glow of a moment", "light of a screen", "shadow of a lamp (box)",
                                           "relief (floor, dry)", "bank of clouds, small", "mirrored walls", "marks on the floor", "shade on the skins"};

void test_drawing(Drawing& drawing, Quality quality) {
    Graphics& graphics = drawing.graphics;
    Shaders shaders(drawing);
    std::vector<int> small;
    for (const int shader : shaders.of(quality)) {
        if (kSmall.count(graphics.shader_name(shader))) small.push_back(shader);
    }
    test::forget_calls();
    for (const int shader : small) {
        while (graphics.send_ahead(shader)) {}
    }
    check(test::calls["LinkProgram"] == static_cast<int>(small.size()) && test::calls["GetProgramiv"] == 0,
          "all programs reach the driver before the first question");
    for (const int shader : small) {
        while (!graphics.is_prepared(shader)) graphics.prepare_shader(shader);
    }
    graphics.submit();
    const size_t blocks = graphics.count_blocks(), surfaces = graphics.count_surfaces(), late = graphics.late_shaders().size();
    const bool blends = graphics.blending();
    graphics.note_first_drawings(true);
    FirstUses uses(graphics);
    int seen = 0;
    for (const FirstUses::Place place : {FirstUses::kTitle, FirstUses::kForest, FirstUses::kRooms}) {
        int portions = 0;
        const int before = uses.done().count;
        test::forget_calls();
        while (uses.work(quality, place, small, 0)) portions++;
        const int count = uses.done().count - before;
        check(drawings() == count, std::to_string(count) + " uses are " + std::to_string(drawings()) + " drawings");
        check(portions == std::max(count - 1, 0), "without time each of them is a portion: " + std::to_string(portions));
        check(!uses.work(quality, place, small, 1) && uses.done().count == before + count, "and nothing is left after that");
        seen += count;
    }
    check(small.size() > 8 && seen > static_cast<int>(small.size()), std::to_string(small.size()) + " shaders draw in " + std::to_string(seen) + " ways");
    check(graphics.first_drawings().size() == small.size(), "each shader is named just once, however many ways it draws");
    graphics.clear_first_drawings();
    uses.work(quality, FirstUses::kTitle, small, 1000);
    check(graphics.first_drawings().empty(), "a later picture does not claim their first uses");
    check(uses.done().count > seen, "somebody else may begin anew");
    uses.work(quality, FirstUses::kTitle, small, 1000, true);
    const auto& changed = graphics.first_drawings();
    check(std::find(changed.begin(), changed.end(), "soft down") != changed.end(), "a second format is another first use");
    check(std::find(changed.begin(), changed.end(), "touch") == changed.end(), "the shadows keep their format");
    graphics.clear_first_drawings();
    uses.work(quality, FirstUses::kTitle, small, 1000, false);
    check(graphics.first_drawings().empty(), "coming back to the first format is no first use");
    uses.stop();
    check(graphics.count_blocks() == blocks && graphics.count_surfaces() == surfaces, "nothing of it is left");
    check(graphics.target() == 0 && graphics.blending() == blends && graphics.shader() == -1, "everything is set as before");
    check(graphics.late_shaders().size() == late, "every shader was there");
    const auto error = reinterpret_cast<unsigned (*)()>(test::find_function("glGetError"));
    check(error && error() == 0, "OpenGL takes all of it");
    const FirstUses::Done& done = uses.done();
    printf("quality %d: %d drawings in %.2f seconds, the longest %.3f\n", static_cast<int>(quality) + 1, done.count, done.seconds, done.longest);
}

}  // namespace

int main() {
    if (!test::open_context(64, 64)) return 1;
    const auto with_graphics = [](auto&& test) {
        Drawing drawing;
        std::string error;
        check(drawing.graphics.start(test::find, error), "graphics: " + error);
        test(drawing);
        drawing.graphics.stop();
    };
    with_graphics(test_names);
    with_graphics(test_title_queue);
    with_graphics([](Drawing& drawing) { test_drawing(drawing, Quality::kSmallest); });
    with_graphics([](Drawing& drawing) { test_drawing(drawing, Quality::kFull); });
    test::close_context();
    return result();
}
