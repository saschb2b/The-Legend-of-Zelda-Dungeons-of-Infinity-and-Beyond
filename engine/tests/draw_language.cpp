// In which language shaders go to the system (OpenGL::takes_es_shaders): what the drivers of different systems say about themselves, and what
// their shaders then begin with.
#include <cstdlib>
#include <string>

#include "blind_gl.h"
#include "draw/shader.h"
#include "system_checks.h"

using namespace beyond;

namespace {

const char *version = nullptr, *extensions = nullptr, *maker = nullptr, *chip = nullptr;
std::string sent;

GlText BEYOND_GL_CALL tell(uint32_t what) {
    return reinterpret_cast<GlText>(what == gl::kVersion ? version : what == gl::kExtensions ? extensions : what == gl::kVendor ? maker : what == gl::kRenderer ? chip : nullptr);
}
void BEYOND_GL_CALL take(uint32_t, int count, const char* const* texts, const int*) {
    for (int i = 0; i < count; i++) sent += texts[i];
}

void* find(const char* name) {
    if (std::string_view(name) == "glGetString") return reinterpret_cast<void*>(tell);
    if (std::string_view(name) == "glShaderSource") return reinterpret_cast<void*>(take);
    return blind::find(name);
}

// What a driver like this gets for a shader in which all is that the two languages say differently.
std::string sent_to(const char* its_version, const char* its_extensions, bool fine_colours = false, bool bright = false) {
    version = its_version;
    extensions = its_extensions;
    OpenGL open_gl;
    if (open_gl.load(find)) return "nothing";
    open_gl.fine_colours = fine_colours;
    open_gl.has_bright_canvases = bright;
    sent.clear();
    make_program(open_gl, "for a test", "attribute highp vec2 in_Position;\nvoid main() {}\n", R"(#ifdef GL_OES_standard_derivatives
#extension GL_OES_standard_derivatives : enable
#endif
precision mediump float; precision lowp int;
uniform highp float Precision;
#ifdef GL_OES_standard_derivatives
float wide(float at) { return fwidth(at); }
#endif
)");
    return sent;
}

bool has(const std::string& text, const char* part) { return text.find(part) != text.npos; }

void check_parallel() {
    version = "OpenGL ES 3.2";
    OpenGL driver;
    extensions = "GL_OTHER GL_KHR_parallel_shader_compile GL_LAST";
    check(!driver.load(find) && driver.on_the_side, "the current context offers parallel compiling");
    extensions = "GL_ARB_parallel_shader_compile";
    check(!driver.load(find) && driver.on_the_side, "only the desktop extension");
    extensions = "GL_KHR_parallel_shader_compile_other";
    check(!driver.load(find) && !driver.on_the_side, "a different extension");
    extensions = nullptr;
    check(!driver.load(find) && !driver.on_the_side, "a context with no extensions");
}

void check_embedded(const char* its_version, const char* its_extensions) {
    const std::string text = sent_to(its_version, its_extensions), name = its_version ? its_version : "an OpenGL without a version";
    check(text.rfind("#version 100\n// for a test\nattribute highp vec2 in_Position;", 0) == 0, name + " gets GLSL ES 1.00");
    check(has(text, "#version 100\n// for a test\n#ifdef GL_OES_standard_derivatives\n#extension GL_OES_standard_derivatives : enable\n") && has(text, "\nprecision highp float;\n") &&
          has(text, "precision lowp int;\nuniform highp float Precision;\n#ifdef GL_OES_standard_derivatives\n") && !has(text, "define"), name + ": the text stays as it is");
}

void check_old(const char* its_version, const char* its_extensions) {
    const std::string text = sent_to(its_version, its_extensions, true), name = its_version;
    check(text.rfind("#version 120\n// for a test\n#define lowp\n#define mediump\n#define highp\n", 0) == 0, name + " gets GLSL 1.20");
    check(!has(text, "precision ") && !has(text, "#extension") && !has(text, "GL_OES"), name + ": without what it does not know");
    check(has(text, "#define DERIVATIVES\n") && has(text, "#ifdef DERIVATIVES\nfloat wide(") && has(text, "uniform highp float Precision;"), name + ": all else is there");
}

void check_nouveau() {
    maker = "nouveau";
    const std::string text = sent_to("OpenGL ES 3.2 Mesa 20.1.0-rc3", "GL_OES_standard_derivatives");
    check(text.rfind("#version 100\n// for a test\n#define main all_of_it\nattribute highp vec2 in_Position;\nvoid main() {}\n", 0) == 0 &&
          has(text, "\n#undef main\nvoid main() {\n    all_of_it();\n}\n"), "nouveau gets a main() that nothing can leave early");
    maker = nullptr;
}

// Where something may be drawn for a display with HDR, the second half of a shader keeps its result within bounds (draw_bright.cpp).
void check_bright() {
    for (const char* const driver : {"Mesa", "nouveau"}) {
        maker = driver;
        const std::string text = sent_to("OpenGL ES 3.2 Mesa 25.0.7", nullptr, false, true);
        const size_t second = text.find("#version 100", 1), inside = text.find("#define main all_of_it", second);
        check(second != text.npos && inside != text.npos && text.find("all_of_it", inside + 30) == text.rfind("all_of_it") && text.find("in_bounds(whole.a, 1.0)", inside) != text.npos,
              std::string(driver) + ": for HDR the second half has one main() around its own, which keeps the result within bounds");
        check(text.find("in_bounds") > second, std::string(driver) + ": the first half stays as it is");
    }
    maker = nullptr;
    check(!has(sent_to("OpenGL ES 3.2 Mesa 25.0.7", nullptr), "in_bounds"), "and so does everything without HDR");
}

// With which chips no shader is asked for a switch (switches.cpp). What is drawn there then is in draw_shaders.cpp.
void check_chips() {
    const auto keeps = [](const char* its_name) {
        chip = its_name;
        OpenGL open_gl;
        return !open_gl.load(find) && open_gl.mixes_uniforms;
    };
    for (const char* const one : {"Adreno (TM) 740", "Adreno (TM) 730", "ANGLE (Qualcomm, Adreno (TM) 750, OpenGL ES 3.2)"}) check(keeps(one), std::string(one) + " mixes up the uniforms of a shader");
    for (const char* const one : {"Adreno (TM) 650", "Adreno (TM) 840", "Mali-G715", "Mesa Intel(R) Graphics"}) check(!keeps(one), std::string(one) + " does not");
    check(!keeps(nullptr), "nor does one without a name");
}

char of_es[2], of_normal[2];  // stands for functions that nobody calls here
void BEYOND_GL_CALL one(uint32_t, int* value) { *value = 1; }
void* find_with_programs(const char* name) {
    const std::string_view wanted(name);
    if (wanted == "glGetProgramBinaryOES") return &of_es[0];
    if (wanted == "glProgramBinaryOES") return &of_es[1];
    if (wanted == "glGetProgramBinary") return &of_normal[0];
    if (wanted == "glProgramBinary") return &of_normal[1];
    return wanted == "glGetIntegerv" ? reinterpret_cast<void*>(one) : find(name);
}

// A new context can be of the other kind (Window::make_context). Then nothing is left of what the one before could do.
void check_change() {
    OpenGL open_gl;
    open_gl.fine_colours = true;
    const auto becomes = [&](const char* its_version, const char* its_extensions, bool is_es, bool takes_es_shaders, const char* programs) {
        version = its_version;
        extensions = its_extensions;
        const bool is_good = !open_gl.load(find_with_programs) && open_gl.fine_colours && open_gl.is_es == is_es && open_gl.takes_es_shaders == takes_es_shaders;
        const bool has_these = reinterpret_cast<const void*>(open_gl.GetProgramBinary) == programs &&
                               reinterpret_cast<const void*>(open_gl.ProgramBinary) == (programs ? programs + 1 : nullptr);
        check(is_good && has_these, std::string("the next context is ") + its_version);
    };
    becomes("OpenGL ES 3.2 NVIDIA 570.86", "GL_OES_get_program_binary", true, true, of_es);
    becomes("4.6.0 NVIDIA 570.86", "GL_ARB_ES2_compatibility GL_ARB_get_program_binary", false, true, of_normal);
    becomes("2.1 INTEL-18.8.6", "GL_ARB_framebuffer_object", false, false, nullptr);
    becomes("OpenGL ES 2.0 Mesa 20.3.5", nullptr, true, true, nullptr);
}

}  // namespace

int main() {
    unsetenv("BEYOND_OPENGL");
    unsetenv("BEYOND_CHIP");
    check_parallel();
    check_embedded("OpenGL ES 2.0 Mesa 20.3.5", "GL_OES_standard_derivatives");
    check_embedded("OpenGL ES 3.2 v1.r38p1-01eac0.1a2b", nullptr);
    check_embedded("OpenGL ES 2.0 (WebGL 1.0 (OpenGL ES 2.0 Chromium))", "GL_OES_standard_derivatives GL_KHR_parallel_shader_compile");
    check_embedded("4.6 (Compatibility Profile) Mesa 25.0.7", "GL_ARB_multitexture GL_ARB_ES2_compatibility GL_ARB_ES3_compatibility");
    check_embedded(nullptr, nullptr);
    check_old("2.1 Metal - 88", "GL_ARB_color_buffer_float GL_ARB_framebuffer_object GL_EXT_framebuffer_object");
    check_old("2.1 INTEL-18.8.6", "GL_ARB_framebuffer_object");
    check_old("3.1.0 - Build 9.17.10.4459", nullptr);
    check_change();
    setenv("BEYOND_OPENGL", "old", 1);
    check_old("4.6 (Compatibility Profile) Mesa 25.0.7", "GL_ARB_multitexture GL_ARB_ES2_compatibility GL_ARB_ES3_compatibility");
    check_embedded("OpenGL ES 2.0 Mesa 20.3.5", "GL_OES_standard_derivatives");
    check_nouveau();
    check_bright();
    check_chips();
    return result();
}
