// Uniform and sampler numbers depend only on their names, never on the order in which an OpenGL driver reports active uniforms.
#include "draw/shader.h"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <string>
#include <utility>
#include <vector>

#include "tests/system_checks.h"

using namespace beyond;

namespace {

struct Reported {
    const char* name;
    int elements;
    uint32_t type;
    int location;
};

struct Driver {
    std::vector<Reported> uniforms;
    std::vector<std::pair<int, int>> sampler_stages;
    uint32_t next_id = 1;
};

Driver* active_driver = nullptr;

uint32_t BEYOND_GL_CALL create_shader(uint32_t) { return active_driver->next_id++; }
void BEYOND_GL_CALL shader_source(uint32_t, int, const char* const*, const int*) {}
void BEYOND_GL_CALL compile_shader(uint32_t) {}
uint32_t BEYOND_GL_CALL create_program() { return active_driver->next_id++; }
void BEYOND_GL_CALL attach_shader(uint32_t, uint32_t) {}
void BEYOND_GL_CALL bind_attrib(uint32_t, uint32_t, const char*) {}
void BEYOND_GL_CALL link_program(uint32_t) {}
void BEYOND_GL_CALL delete_shader(uint32_t) {}
void BEYOND_GL_CALL delete_program(uint32_t) {}
void BEYOND_GL_CALL use_program(uint32_t) {}
void BEYOND_GL_CALL get_shader_iv(uint32_t, uint32_t what, int* value) { *value = what == gl::kCompileStatus ? 1 : 0; }
void BEYOND_GL_CALL get_shader_log(uint32_t, int room, int* length, char* text) {
    if (length) *length = 0;
    if (room > 0) text[0] = '\0';
}
void BEYOND_GL_CALL get_program_log(uint32_t, int room, int* length, char* text) {
    if (length) *length = 0;
    if (room > 0) text[0] = '\0';
}
void BEYOND_GL_CALL get_program_iv(uint32_t, uint32_t what, int* value) {
    if (what == gl::kLinkStatus) *value = 1;
    else if (what == gl::kActiveUniforms) *value = static_cast<int>(active_driver->uniforms.size());
    else *value = 0;
}
void BEYOND_GL_CALL get_active_uniform(uint32_t, uint32_t index, int room, int* length, int* size, uint32_t* type, char* name) {
    const Reported& one = active_driver->uniforms[index];
    const size_t n = std::min(std::strlen(one.name), static_cast<size_t>(std::max(room - 1, 0)));
    std::memcpy(name, one.name, n);
    if (room > 0) name[n] = '\0';
    if (length) *length = static_cast<int>(n);
    if (size) *size = one.elements;
    if (type) *type = one.type;
}
int BEYOND_GL_CALL get_uniform_location(uint32_t, const char* name) {
    for (const Reported& one : active_driver->uniforms) {
        if (std::strcmp(one.name, name) == 0) return one.location;
    }
    return -1;
}
void BEYOND_GL_CALL uniform_1iv(int place, int count, const int* values) {
    if (count == 1) active_driver->sampler_stages.emplace_back(place, values[0]);
}

OpenGL make_gl() {
    OpenGL gl;
    gl.CreateShader = create_shader;
    gl.ShaderSource = shader_source;
    gl.CompileShader = compile_shader;
    gl.CreateProgram = create_program;
    gl.AttachShader = attach_shader;
    gl.BindAttribLocation = bind_attrib;
    gl.LinkProgram = link_program;
    gl.DeleteShader = delete_shader;
    gl.DeleteProgram = delete_program;
    gl.UseProgram = use_program;
    gl.GetShaderiv = get_shader_iv;
    gl.GetShaderInfoLog = get_shader_log;
    gl.GetProgramiv = get_program_iv;
    gl.GetProgramInfoLog = get_program_log;
    gl.GetActiveUniform = get_active_uniform;
    gl.GetUniformLocation = get_uniform_location;
    gl.Uniform1iv = uniform_1iv;
    return gl;
}

void prepare_all(Shader& shader, const OpenGL& gl, Driver& driver) {
    active_driver = &driver;
    KeptPrograms kept;
    while (shader.prepare(gl, kept, true)) {}
    active_driver = nullptr;
}

int stage_sent_to(const Driver& driver, int location) {
    for (const auto& [place, stage] : driver.sampler_stages) {
        if (place == location) return stage;
    }
    return -1;
}

void same_order_across_drivers() {
    Driver driver_a{{
        {"u_otherTex", 1, gl::kSampler2D, 30},
        {"Alpha", 1, gl::kFloat, 2},
        {"Lighting_LightArray_Pos0[0]", 48, gl::kFloat3, 10},
        {"u_palTexture", 1, gl::kSampler2D, 20},
        {"gm_Matrices[0]", 5, gl::kFloat4, 1},
        {"Color_Tint", 1, gl::kFloat4, 5},
        {"PaletteStatus", 1, gl::kBool, 9},
        {"gm_BaseTexture", 1, gl::kSampler2D, 15},
    }, {}, 1};
    Driver driver_b{{
        {"gm_BaseTexture", 1, gl::kSampler2D, 108},
        {"PaletteStatus", 1, gl::kBool, 107},
        {"Color_Tint", 1, gl::kFloat4, 106},
        {"gm_Matrices", 5, gl::kFloat4, 105},
        {"u_palTexture", 1, gl::kSampler2D, 104},
        {"Lighting_LightArray_Pos0", 48, gl::kFloat3, 103},
        {"Alpha", 1, gl::kFloat, 102},
        {"u_otherTex", 1, gl::kSampler2D, 101},
    }, {}, 1};

    const OpenGL gl = make_gl();
    Shader shader_a, shader_b;
    shader_a.name = shader_b.name = "shd_PixelRender";
    shader_a.vertex = shader_b.vertex = "void main() {}";
    shader_a.fragment = shader_b.fragment = "void main() {}";
    prepare_all(shader_a, gl, driver_a);
    prepare_all(shader_b, gl, driver_b);

    check(shader_a.condition == Shader::kReady && shader_b.condition == Shader::kReady, "both drivers prepare the shader");
    for (const char* name : {"Alpha", "Color_Tint", "Lighting_LightArray_Pos0", "PaletteStatus"}) {
        check(shader_a.find_uniform(name) >= 0, std::string("found uniform ") + name);
        check_same(shader_a.find_uniform(name), shader_b.find_uniform(name), std::string("uniform number for ") + name);
    }
    check(shader_a.find_uniform("Alpha") < shader_a.find_uniform("Color_Tint") &&
              shader_a.find_uniform("Color_Tint") < shader_a.find_uniform("Lighting_LightArray_Pos0") &&
              shader_a.find_uniform("Lighting_LightArray_Pos0") < shader_a.find_uniform("PaletteStatus"),
          "uniforms are numbered by name");
    for (const char* name : {"gm_BaseTexture", "u_otherTex", "u_palTexture"}) {
        check_same(shader_a.find_sampler(name), shader_b.find_sampler(name), std::string("sampler stage for ") + name);
    }
    check_same(shader_a.find_sampler("gm_BaseTexture"), 0, "base texture stays on stage 0");
    check_same(shader_a.find_sampler("u_otherTex"), 1, "first extra sampler by name gets stage 1");
    check_same(shader_a.find_sampler("u_palTexture"), 2, "second extra sampler by name gets stage 2");
    check_same(stage_sent_to(driver_a, 30), 1, "driver A binds u_otherTex to stage 1");
    check_same(stage_sent_to(driver_b, 101), 1, "driver B binds u_otherTex to stage 1");
    check_same(stage_sent_to(driver_a, 20), 2, "driver A binds u_palTexture to stage 2");
    check_same(stage_sent_to(driver_b, 104), 2, "driver B binds u_palTexture to stage 2");

    // Rebuilding after a context loss preserves uniform indices and values while picking up the new OpenGL locations.
    const int alpha = shader_a.find_uniform("Alpha");
    const float half = 0.5f;
    shader_a.set(alpha, &half, 1);
    const std::vector<uint32_t> kept_wanted = shader_a.wanted;
    driver_b.sampler_stages.clear();
    shader_a.lose();
    prepare_all(shader_a, gl, driver_b);
    check(shader_a.condition == Shader::kReady, "shader rebuilds after lose()");
    check_same(shader_a.find_uniform("Alpha"), alpha, "uniform number survives lose()");
    check_same(shader_a.uniforms[static_cast<size_t>(alpha)].place, 102, "uniform location updates after lose()");
    check_same(shader_a.matrices, 105, "gm_Matrices location updates after lose()");
    check(shader_a.wanted == kept_wanted, "uniform values survive lose()");
    check_same(stage_sent_to(driver_b, 104), 2, "sampler stage rebinds after lose()");
}

}  // namespace

int main() {
    same_order_across_drivers();
    return result();
}
