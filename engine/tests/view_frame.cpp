// What the HD-2D view asks of the graphics processor in a dungeon, in all three qualities and beside the flat view: calls of OpenGL,
// changes of the target, pixels and reads of textures. And whether a picture leaves something behind when the view is switched off.
//
//   test_view_frame REFERENCE FOLDER [FLOOR] [WIDTH HEIGHT] [shaders | hardware]
//
// REFERENCE is the folder that docs/TESTS.md describes, the game's saves go to FOLDER. The game goes through the rooms of a floor
// by itself. The pixels are counted by OpenGL, which needs a normal OpenGL and not one for handhelds. With `shaders` every target and
// every shader has a line of its own. The times are those of Mesa's software renderer, and with `hardware` those of this computer's
// graphics processor.
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "draw_context.h"
#include "library_engine.h"

using namespace beyond;

namespace {

constexpr int64_t kFirst = 400, kLast = 800;  // steps in which the game goes from room to room

// --- What a shader reads ---------------------------------------------------------------------------------------------

// How often a shader reads a texture for one pixel, at most: every branch counts, and a loop as often as it runs.
class Reads {
public:
    explicit Reads(const std::string& text) {
        split(text);
        for (size_t i = 0; i + 1 < words_.size(); i++) {
            if (words_[i + 1] != "(") continue;
            size_t at = i + 1;
            while (at < words_.size() && words_[at] != ")") at++;
            if (at + 1 >= words_.size() || words_[at + 1] != "{") continue;
            const size_t first = at + 1;
            int depth = 0;
            for (at = first; at < words_.size(); at++) {
                depth += (words_[at] == "{") - (words_[at] == "}");
                if (depth == 0) break;
            }
            functions_[words_[i]] = count(first, at);
            i = at;
        }
    }
    int of_main() { return functions_["main"]; }

private:
    // Into words, without comments and what is left out by #ifdef.
    void split(const std::string& text) {
        std::map<std::string, std::string> defined = {{"GL_FRAGMENT_PRECISION_HIGH", ""}, {"GL_OES_standard_derivatives", ""}};
        std::vector<bool> used = {true};
        for (size_t at = 0; at < text.size();) {
            const size_t end = std::min(text.find('\n', at), text.size());
            const std::string line = text.substr(at, std::min(text.find("//", at), end) - at);
            at = end + 1;
            char order[20] = "", name[80] = "", value[80] = "";
            if (std::sscanf(line.c_str(), " #%19s %79s %79s", order, name, value) >= 1) {
                const std::string word = order;
                if (word == "ifdef" || word == "ifndef") used.push_back(used.back() && (defined.count(name) > 0) == (word == "ifdef"));
                if (word == "else") used.back() = !used.back() && used[used.size() - 2];
                if (word == "endif") used.pop_back();
                if (word == "define" && used.back()) defined[name] = value;
                continue;
            }
            if (!used.back()) continue;
            for (size_t i = 0; i < line.size();) {
                const auto in_word = [&](size_t place) { return place < line.size() && (std::isalnum(static_cast<unsigned char>(line[place])) || line[place] == '_'); };
                size_t next = i;
                while (in_word(next)) next++;
                next = std::max(next, i + 1);
                const std::string word = line.substr(i, next - i);
                const auto found = defined.find(word);
                if (word != " ") words_.push_back(found != defined.end() ? found->second : word);
                i = next;
            }
        }
    }

    int count(size_t first, size_t last) const {
        std::vector<int> times = {1};
        int reads = 0, next = 1;  // how often the next statement runs
        for (size_t i = first; i < last; i++) {
            const std::string& word = words_[i];
            if (word == "for") {
                // for (int i = A; i < B; i++)
                next = atoi(words_[i + 9 - (words_[i + 2] != "int")].c_str()) - atoi(words_[i + 5 - (words_[i + 2] != "int")].c_str());
                while (words_[i] != ")") i++;
            } else if (word == "{") {
                times.push_back(times.back() * next);
                next = 1;
            } else if (word == "}") {
                times.pop_back();
            } else if (word == ";") {
                next = 1;
            } else if (words_[i + 1] == "(") {
                const auto found = functions_.find(word);
                reads += times.back() * next * (word == "texture2D" ? 1 : found != functions_.end() ? found->second : 0);
            }
        }
        return reads;
    }

    std::vector<std::string> words_;
    std::map<std::string, int> functions_;
};

// --- What OpenGL is asked for ----------------------------------------------------------------------------------------

struct Used {
    std::string name;
    int reads = 0;
};
std::map<uint32_t, Used> shaders, programs;

// Counts what is drawn between begin() and end(), for each framebuffer and program.
struct Counter {
    struct Work {
        int draws = 0, clears = 0, entered = 0, entered_again = 0;
        std::map<uint32_t, uint64_t> pixels;  // by program
    };
    std::map<uint32_t, Work> work;            // by framebuffer
    uint32_t framebuffer = 0, program = 0;
    bool counting = false, fresh = false;
    struct Asked {
        uint32_t query, framebuffer, program;
    };
    std::vector<Asked> asked;
} counter;

using Generate = void (*)(int, uint32_t*);
using BeginQuery = void (*)(uint32_t, uint32_t);
using EndQuery = void (*)(uint32_t);
using QueryResult = void (*)(uint32_t, uint32_t, uint64_t*);
Generate generate_queries, delete_queries;
BeginQuery begin_query;
EndQuery end_query;
QueryResult query_result;

OpenGL real;

template <typename Draw>
void count_draw(Draw&& draw) {
    if (!counter.counting) return draw();
    Counter::Work& work = counter.work[counter.framebuffer];
    if (counter.fresh) {
        counter.fresh = false;
        work.entered++;
        // Without a clearing first, the graphics processor of a handheld has to load the picture again.
        work.entered_again += work.entered > 1;
    }
    work.draws++;
    uint32_t query;
    generate_queries(1, &query);
    begin_query(0x8914, query);  // GL_SAMPLES_PASSED
    draw();
    end_query(0x8914);
    counter.asked.push_back({query, counter.framebuffer, counter.program});
}

void draw_elements(uint32_t mode, int count, uint32_t type, const void* first) {
    count_draw([&] { real.DrawElements(mode, count, type, first); });
}
void draw_arrays(uint32_t mode, int first, int count) {
    count_draw([&] { real.DrawArrays(mode, first, count); });
}
void clear(uint32_t mask) {
    if (counter.counting) {
        counter.work[counter.framebuffer].clears++;
        if (counter.fresh) counter.work[counter.framebuffer].entered++;
        counter.fresh = false;
    }
    real.Clear(mask);
}
void bind_framebuffer(uint32_t target, uint32_t framebuffer) {
    counter.fresh = counter.fresh || framebuffer != counter.framebuffer;
    counter.framebuffer = framebuffer;
    real.BindFramebuffer(target, framebuffer);
}
void use_program(uint32_t program) {
    counter.program = program;
    real.UseProgram(program);
}
void shader_source(uint32_t shader, int count, const char* const* texts, const int* lengths) {
    const std::string text = texts[0];
    const size_t name = text.find("// ") + 3;  // draw/shader.cpp puts it there
    shaders[shader] = {text.substr(name, text.find('\n', name) - name), Reads(text).of_main()};
    real.ShaderSource(shader, count, texts, lengths);
}
void attach_shader(uint32_t program, uint32_t shader) {
    programs[program] = shaders[shader];  // the last one is the fragment shader
    real.AttachShader(program, shader);
}

void* find(const char* name) {
    void* const found = test::find(name);
#define TAKE_PLACE(function, own) \
    if (std::strcmp(name, "gl" #function) == 0) { \
        real.function = reinterpret_cast<decltype(real.function)>(found); \
        const decltype(real.function) taken = own; \
        return reinterpret_cast<void*>(taken); \
    }
    TAKE_PLACE(DrawElements, draw_elements)
    TAKE_PLACE(DrawArrays, draw_arrays)
    TAKE_PLACE(Clear, clear)
    TAKE_PLACE(BindFramebuffer, bind_framebuffer)
    TAKE_PLACE(UseProgram, use_program)
    TAKE_PLACE(ShaderSource, shader_source)
    TAKE_PLACE(AttachShader, attach_shader)
#undef TAKE_PLACE
    return found;
}

// --- The game --------------------------------------------------------------------------------------------------------

constexpr const char* kViews[] = {"flat", "smallest", "light", "full"};

struct Tour : TestEngine {
    bool start(const std::string& reference, const std::string& folder, const std::string& floor, int width, int height);
    bool step(int64_t number);
    void draw() { engine->picture.draw(clock.microseconds()); }
    void set_view(int view);
    uint64_t measure_time();
    void measure(int view, int width, int height, bool each_shader);
};

bool Tour::start(const std::string& reference, const std::string& folder, const std::string& floor, int width, int height) {
    if (!open(reference, folder, "pictures.droid")) return false;
    const std::string commands = "200 tour " + floor + "\n318 seed 7\n319 enter\n";
    std::string error;
    if (!files.write("nova-stage.txt", {reinterpret_cast<const uint8_t*>(commands.data()), commands.size()}, error) ||
        !drawing.start(engine->game, find, error, true)) {
        return printf("%s\n", error.c_str()), false;
    }
    input.controllers.add_script({{5, 12, 11}, {40, 1, 44}, {100, 1, 104}, {165, 1, 169}});
    input.start(false);
    engine->picture.start(width, height);
    engine->world.start();
    return true;
}

bool Tour::step(int64_t number) {
    input.begin_step(number);
    clock.begin_step(0);
    return engine->world.step();
}

// 0 for the flat one, otherwise the quality.
void Tour::set_view(int view) {
    engine->scripts.globals().set("NovaHDView", view > 0 ? 1 : 0);
    engine->scripts.globals().set("NovaHDQuality", view);
}

// How long the graphics processor works on a picture. A few come before, because it gets faster while it has much to do.
uint64_t Tour::measure_time() {
    constexpr int kPictures = 12;
    uint64_t times[kPictures];
    for (uint64_t& time : times) {
        uint32_t query;
        generate_queries(1, &query);
        begin_query(0x88BF, query);  // GL_TIME_ELAPSED
        draw();
        end_query(0x88BF);
        query_result(query, 0x8866, &time);  // GL_QUERY_RESULT
        delete_queries(1, &query);
    }
    std::sort(times, times + kPictures);
    return times[kPictures / 3];
}

void Tour::measure(int view, int width, int height, bool each_shader) {
    set_view(view);
    std::map<uint32_t, Counter::Work> all;
    int pictures = 0, calls = 0;
    uint64_t nanoseconds = 0;
    for (int64_t number = kFirst; number < kLast; number++) {
        if (!step(number)) continue;
        const bool counts = number % 20 == 10;  // asking for the pixels takes long
        test::draw_nothing = !counts && (number + 9) % 20 < 16;
        if (number % 20 == 9) nanoseconds += measure_time();
        test::forget_calls();
        counter.counting = counts;
        counter.fresh = true;
        counter.work.clear();
        draw();
        test::draw_nothing = false;
        if (!counts) continue;
        counter.counting = false;
        calls += test::total_calls();
        pictures++;
        for (Counter::Asked& asked : counter.asked) {
            uint64_t pixels = 0;
            query_result(asked.query, 0x8866, &pixels);  // GL_QUERY_RESULT
            counter.work[asked.framebuffer].pixels[asked.program] += pixels;
            delete_queries(1, &asked.query);
        }
        counter.asked.clear();
        for (const auto& [framebuffer, work] : counter.work) {
            Counter::Work& sum = all[framebuffer];
            sum.draws += work.draws, sum.clears += work.clears, sum.entered += work.entered, sum.entered_again += work.entered_again;
            for (const auto& [program, pixels] : work.pixels) sum.pixels[program] += pixels;
        }
    }
    const double each = 1.0 / std::max(pictures, 1), screen = static_cast<double>(width) * height;
    Counter::Work sum;
    double filled = 0, read = 0;
    for (const auto& [framebuffer, work] : all) {
        if (each_shader) {
            printf("  target %u of the %s view: entered %.1f, again %.1f, %.1f draws, %.1f clears\n", framebuffer, kViews[view], work.entered * each,
                   work.entered_again * each, work.draws * each, work.clears * each);
        }
        for (const auto& [program, count] : work.pixels) {
            const double screens = static_cast<double>(count) * each / screen;
            const Used& used = programs[program];
            if (each_shader) printf("    %-24s %6.3f screens, %2d reads\n", used.name.c_str(), screens, used.reads);
            filled += screens;
            read += screens * used.reads;
        }
        sum.draws += work.draws, sum.entered += work.entered, sum.entered_again += work.entered_again;
    }
    printf("%-9s %4.0f calls, %4.1f targets, %3.1f again, %5.1f draws, %5.2f screens filled, %5.1f reads for a pixel of the screen, %.3f ms\n",
           kViews[view], calls * each, sum.entered * each, sum.entered_again * each, sum.draws * each, filled, read, static_cast<double>(nanoseconds) * each / 1e6);
}

}  // namespace

int main(int count, char** arguments) {
    if (count < 3) return printf("test_view_frame REFERENCE FOLDER [FLOOR] [WIDTH HEIGHT] [shaders | hardware]\n"), 0;
    const int width = count > 5 ? atoi(arguments[4]) : 640, height = count > 5 ? atoi(arguments[5]) : 480;
    const std::string extra = count > 6 ? arguments[6] : "";
    if (!test::open_context(width, height, true, extra != "hardware")) return 1;
    generate_queries = reinterpret_cast<Generate>(test::find_function("glGenQueries"));
    delete_queries = reinterpret_cast<Generate>(test::find_function("glDeleteQueries"));
    begin_query = reinterpret_cast<BeginQuery>(test::find_function("glBeginQuery"));
    end_query = reinterpret_cast<EndQuery>(test::find_function("glEndQuery"));
    query_result = reinterpret_cast<QueryResult>(test::find_function("glGetQueryObjectui64v"));
    for (int view = 0; view < 4; view++) {
        Tour tour;
        if (!tour.start(arguments[1], arguments[2], count > 3 ? arguments[3] : "1", width, height)) return 1;
        for (int64_t number = 0; number < kFirst; number++) {
            test::draw_nothing = number < kFirst - 5;
            if (tour.step(number)) tour.draw();
        }
        tour.measure(view, width, height, extra == "shaders");
        const Graphics& graphics = tour.drawing.graphics;
        tour.set_view(0);
        tour.draw();
        const size_t surfaces = graphics.count_surfaces(), blocks = graphics.count_blocks();
        for (const int again : {view, 0}) {
            tour.set_view(again);
            tour.draw();
        }
        check(graphics.count_surfaces() == surfaces && graphics.count_blocks() == blocks, std::string(kViews[view]) + " leaves something behind");
        check(!tour.engine->world.ended() && tour.drawing.graphics.target_count() == 0, "the game goes on");
        tour.engine->world.stop();
        tour.engine->picture.stop();
        tour.engine.reset();
        tour.drawing.stop();
        tour.input.stop();
    }
    test::close_context();
    return result();
}
