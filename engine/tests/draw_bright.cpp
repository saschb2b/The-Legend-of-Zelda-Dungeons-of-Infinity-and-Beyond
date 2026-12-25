// A canvas for HDR keeps what a window would make black or white, so no shader may give it that (shader.cpp): what is no number, what is endless or
// below 0, and an alpha beyond 0 or 1. Drawn by Mesa's software renderer, which counts with 16 bits where a shader allows it, as many chips do.
#include <cmath>
#include <string>
#include <vector>

#include "draw/graphics.h"
#include "draw_context.h"
#include "system_checks.h"

using namespace beyond;

namespace {

constexpr int kSide = 8;
constexpr uint32_t kBefore = 0xff808080;  // what lies on the canvas

constexpr std::string_view kVertexShader = R"(
attribute vec2 in_Position;
uniform mat4 gm_Matrices[5];
void main() { gl_Position = gm_Matrices[4] * vec4(in_Position, 0.0, 1.0); }
)";

// `One` is 1, and no compiler knows that.
std::string shader(const std::string& body) { return "precision highp float;\nuniform float One;\nvoid main() {\n" + body + "\n}\n"; }

struct Case {
    const char* what;
    const char* part;            // of the light, or of the opacity
    float is, is_where_it_shines;
};
constexpr Case kCases[] = {
    {"half of white", "0.5 * One", 0.5f, 0.5f},
    {"nothing", "0.0 * One", 0, 0},
    {"twice as bright as white", "2.0 * One", 1, 2},
    {"brighter than anything", "900.0 * One", 1, 4},
    {"less than nothing", "-3.0 * One", 0, 0},
    {"divided by nothing", "One / (One - 1.0)", 1, 4},
    {"nothing divided by nothing", "(One - 1.0) / (One - 1.0)", 0, 0},
    {"the root of less than nothing", "sqrt(-One)", 0, 0},
    {"a power of less than nothing", "pow(-One, 0.7 * One)", 0, 0},
    {"the sine of a place that is too large for 16 bits", "floor(0.5 * abs(sin(dot(gl_FragCoord.xy + 1000.0, vec2(12.9898, 78.233)))))", 0, 0},
};

struct Rig {
    Graphics graphics;
    OpenGL gl;  // the same once more, to read numbers
    int canvas = 0, ordinary = 0, shaders = 0;
    bool ready = false;

    Rig() {
        std::string error;
        graphics.expect_bright();
        check(graphics.start(test::find, error), "drawing: " + error);
        check(!gl.load(test::find), "all functions are there");
        if (failures) return;
        graphics.set_window(kSide, kSide);
        canvas = graphics.add_surface(kSide, kSide);
        graphics.set_bright(canvas, true);
        ready = graphics.is_bright(canvas);
        check(ready, "a canvas on which light is brighter than white");
        ordinary = graphics.add_surface(kSide, kSide);
    }
    ~Rig() { graphics.stop(); }

    // The first pixel after this shader has drawn on all of the canvas.
    std::vector<float> drawn(const std::string& name, const std::string& text, bool blending) {
        std::vector<float> pixel(4);
        draw(canvas, name, text, blending);
        gl.BindFramebuffer(gl::kFramebuffer, graphics.open_gl_framebuffer(canvas));
        gl.ReadPixels(0, 0, 1, 1, gl::kRgba, gl::kFloat, pixel.data());
        graphics.resume();
        return pixel;
    }

    // The same on an ordinary canvas: its red, from 0 to 255.
    int red_of(const std::string& name, const std::string& text) {
        uint8_t pixel[4] = {};
        draw(ordinary, name, text, false);
        gl.BindFramebuffer(gl::kFramebuffer, graphics.open_gl_framebuffer(ordinary));
        gl.ReadPixels(0, 0, 1, 1, gl::kRgba, gl::kByte, pixel);
        graphics.resume();
        return pixel[0];
    }

private:
    void draw(int target, const std::string& name, const std::string& text, bool blending) {
        const int number = shaders++;
        graphics.add_shader(name, kVertexShader, text);
        check(graphics.shader_works(number), "the shader for " + name);
        graphics.set_target(target);
        graphics.clear(kBefore);
        graphics.set_blending(blending);
        graphics.set_blend_mode(0);
        const float one = 1;
        graphics.set_shader(number);
        graphics.set_uniform(graphics.find_uniform(number, "One"), &one, 1);
        Vertex* const corners = graphics.quads(1, graphics.plain().texture);
        constexpr float kCorners[4][2] = {{0, 0}, {kSide, 0}, {kSide, kSide}, {0, kSide}};
        for (int i = 0; i < 4; i++) corners[i] = {kCorners[i][0], kCorners[i][1], 0xffffffff, 0, 0};
        graphics.set_shader(-1);
        graphics.reset_target();
        graphics.submit();
        graphics.suspend();
    }
};

// No number is near any other, so it fails here.
void check_near(float is, float wanted, const std::string& what) {
    check(std::fabs(is - wanted) < 0.003f, what + ": " + std::to_string(is) + " instead of " + std::to_string(wanted));
}

void check_one(Rig& rig, const Case& one, const std::string& name, const std::string& comment, bool shines) {
    const std::string part = one.part, what = name + ", " + one.what;
    const std::vector<float> light = rig.drawn(name, comment + shader("gl_FragColor = vec4(" + part + ", 0.25, " + part + ", 1.0);"), false);
    check_near(light[0], shines ? one.is_where_it_shines : one.is, what);
    check_near(light[1], 0.25f, what + ", the colour beside it");
    check_near(light[2], light[0], what + ", another one");
    // Opaque is the most, also for what shines. White is laid over grey here.
    const std::vector<float> covered = rig.drawn(name, comment + shader("gl_FragColor = vec4(One, One, One, " + part + ");"), true);
    const float grey = 128 / 255.0f;
    check_near(covered[0], grey + (1 - grey) * one.is, what + ", as an opacity");
    check(covered[3] >= 0 && covered[3] <= 1.004f, what + ", and the canvas stays opaque at most: " + std::to_string(covered[3]));
}

void check_early(Rig& rig) {
    const std::vector<float> pixel = rig.drawn("early", shader("gl_FragColor = vec4(9.0 * One);\nif (One > 0.5) return;\ngl_FragColor = vec4(0.0);"), false);
    check_near(pixel[0], 1, "a shader that ends early is kept within bounds, too");
    check_near(pixel[3], 1, "and its opacity");
}

// Everything else is drawn as without HDR, to the last bit. This one is so close to half a step that it would be 100 if somebody made 16 bits of it.
void check_fine(Rig& rig) {
    for (const char* const name : {"shd_paints", "_filter_of_the_game"}) {
        const int red = rig.red_of(name, shader("gl_FragColor = vec4(0.394157 * One);"));
        check(red == 101, std::string(name) + " is rounded once: " + std::to_string(red) + " instead of 101");
    }
}

}  // namespace

int main() {
    if (!test::open_context(kSide, kSide)) return 1;
    {
        Rig rig;
        for (const Case& one : kCases) {
            if (!rig.ready) break;
            check_one(rig, one, "shd_paints", "", false);
            check_one(rig, one, "shd_shines", "// brighter than white with HDR\n", true);
            check_one(rig, one, "_filter_of_the_game", "", true);
        }
        if (rig.ready) check_early(rig);
        if (rig.ready) check_fine(rig);
    }
    test::close_context();
    return result();
}
