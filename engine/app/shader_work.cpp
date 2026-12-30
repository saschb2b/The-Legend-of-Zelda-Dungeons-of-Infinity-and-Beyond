#include "app/shader_work.h"

#include <algorithm>
#include <charconv>
#include <string_view>

#include "app/early_shaders.h"
#include "app/pack.h"
#include "draw/gl.h"
#include "system/platform.h"
#include "system/program.h"
#include "system/shader_process.h"
#include "system/window.h"
#include "view/chip_test.h"

namespace beyond {

namespace {

struct Task {
    uintptr_t pipe = 0, queue = 0;
    int quality = 0, bright = 0;
    Size window = {};
};

template <class Number>
bool number(std::string_view word, Number& to) {
    const char* const end = word.data() + word.size();
    const auto read = std::from_chars(word.data(), end, to);
    return read.ec == std::errc{} && read.ptr == end;
}

bool read_task(int count, char** args, Task& task) {
    return count == 9 && number(args[2], task.pipe) && task.pipe && number(args[3], task.queue) && task.queue &&
           number(args[4], task.quality) && task.quality >= 0 && task.quality <= kQualities &&
           number(args[5], task.bright) && (task.bright == 0 || task.bright == 1) &&
           number(args[6], task.window.width) && number(args[7], task.window.height) &&
           task.window.width > 0 && task.window.height > 0 && task.window.width <= 65536 && task.window.height <= 65536;
}

// On a laptop the display may be on the Radeon while another chip draws the game.
bool draws_on_radeon() {
    if (environment("BEYOND_TEST_PRELUDE") == "1") return true;
    const auto text = reinterpret_cast<decltype(OpenGL::GetString)>(Window::find_function("glGetString"));
    const auto vendor = text ? reinterpret_cast<const char*>(text(gl::kVendor)) : nullptr;
    return vendor && (std::string_view(vendor) == "ATI Technologies Inc." || std::string_view(vendor) == "AMD");
}

struct Piece {
    int shader;
    size_t cost;
};

// Everybody sees the same list. Whoever finishes a shader takes the next one.
std::vector<Piece> order(EarlyShaders& early, const Task& task, Quality quality) {
    Graphics& graphics = early.graphics();
    std::vector<Piece> pieces;
    for (const int shader : early.for_start(quality, task.bright != 0, true)) {
        const size_t cost = graphics.vertex_text(shader).size() + graphics.fragment_text(shader).size();
        pieces.push_back({shader, cost});
    }
    const auto first = [&](const Piece& piece) {
        const std::string_view name = graphics.shader_name(piece.shader);
        return name == "relief inside" || name == "body inside";
    };
    std::stable_sort(pieces.begin(), pieces.end(), [&](const Piece& a, const Piece& b) {
        return first(a) != first(b) ? first(a) : a.cost > b.cost;
    });
    return pieces;
}

// These parts of pages also draw directly into the game window or keep the alpha of the page beneath them.
// Their back buffer is an ordinary window in SDR and a half-float surface in HDR.
void draw_page(Graphics& graphics, int shader, bool bright) {
    const std::string_view name = graphics.shader_name(shader);
    const bool letters = name == "shd_NovaLetters";
    const bool keeps_alpha = letters || name == "shd_NovaSerif" || name == "shd_NovaShade";
    const bool lens = name == "far lens";
    const bool both = name == "shd_NovaGlyph" || name == "shd_NovaSprite";
    if (!letters && !both && !(bright ? keeps_alpha || name == "shd_NovaSoft" || name == "shd_NovaStage" : lens)) return;
    const auto before = graphics.settings();
    graphics.set_shader(shader);
    graphics.set_blending(!lens);
    graphics.set_blend_factors(5, 6, 5, 6);
    graphics.set_colour_writes(true, true, true, !keeps_alpha);
    const auto draw = [&](int surface) {
        if (surface) graphics.set_target(surface);
        std::fill_n(graphics.quads(1, graphics.plain().texture), 4, Vertex{});
        if (surface) graphics.reset_target();
        uint8_t pixel[4];
        graphics.read(surface, {0, 0, 1, 1}, pixel);
        if (surface) graphics.remove_texture(surface);
    };
    if (letters) draw(graphics.add_surface(16, 16));
    if (bright) {
        const int surface = graphics.add_surface(16, 16);
        graphics.set_bright(surface, true);
        draw(surface);
    } else if (!letters) draw(0);
    graphics.set_settings(before);
}

bool make(EarlyShaders& early, Task task) {
    ShaderQueue queue;
    if (!queue.join(task.queue)) return false;
    Graphics& graphics = early.graphics();
    graphics.set_window(16, 16);
    if (!task.quality) {
        ChipTest test;
        if (!test.start(graphics)) return false;
        while (!test.is_known()) test.work(0.025, task.window);
        task.quality = static_cast<int>(test.best_for(task.window)) + 1;
        test.stop();
    }
    if (!shader_answer(task.pipe, static_cast<uint8_t>(task.quality))) return false;
    const auto quality = static_cast<Quality>(task.quality - 1);
    const auto pieces = order(early, task, quality);
    const uint16_t total = static_cast<uint16_t>(std::min<size_t>(pieces.size(), 65535));
    if (!shader_answer(task.pipe, static_cast<uint8_t>(total & 0xff)) || !shader_answer(task.pipe, static_cast<uint8_t>(total >> 8))) return false;
    size_t done = 0, all = 0;
    for (const Piece& piece : pieces) all += piece.cost;
    if (!all) return false;
    FirstUses surface(graphics), window(graphics, true);
    for (unsigned index = queue.next(); index < pieces.size(); index = queue.next()) {
        const Piece& piece = pieces[index];
        if (!graphics.shader_works(piece.shader)) return false;
        const std::vector<int> one = {piece.shader};
        for (const auto place : {FirstUses::kTitle, FirstUses::kForest, FirstUses::kRooms, FirstUses::kAround}) {
            while (surface.work(quality, place, one, 0.025, task.bright != 0)) {}
            // Under HDR both use a half-float surface. In SDR the helper also has the actual back buffer.
            if (!task.bright) while (window.work(quality, place, one, 0.025)) {}
        }
        draw_page(graphics, piece.shader, task.bright != 0);
        done += piece.cost;
        if (!shader_answer(task.pipe, static_cast<uint8_t>(kFirstPercent + done * 100 / all))) return false;
    }
    window.stop();
    surface.stop();
    return shader_answer(task.pipe, kFinished);
}

}  // namespace

int prepare_shaders(int count, char** arguments) {
    Task task;
    if (!read_task(count, arguments, task) || !shader_answer(task.pipe, 0)) return 1;
    begin_program();
    Options options;
    options.additions = arguments[8];
    Pack pack;
    pack.open(options);
    if (!pack.bytes().size) return 1;
    WindowSettings settings;
    settings.hidden = true;
    settings.full_screen = false;
    settings.width = settings.height = 16;
    settings.hdr.wanted = task.bright != 0;
    Window window;
    std::string error;
    if (!window.open(settings, error)) return 1;
    window.set_waiting(false);
    EarlyShaders early;
    const bool ready = draws_on_radeon() && early.start(pack.bytes(), task.bright != 0);
    const bool made = ready && make(early, task);
    if (ready) early.stop();
    window.close();
    end_program();
    return made ? 0 : 1;
}

}  // namespace beyond
