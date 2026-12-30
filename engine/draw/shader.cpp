#include "draw/shader.h"

#include <algorithm>
#include <cstring>

#include "core/log.h"
#include "core/stopwatch.h"

namespace beyond {

namespace {

// The game's shaders run as they stand in the file, with one exception: most of the original's ask for numbers of 16 bits.
// Processors that have such numbers cannot find every pixel of a large surface with them. Our own shaders ask for more. All of them
// leave it to the driver how fine the colours of a texture are, unless it has to be the same everywhere (OpenGL::fine_colours).
std::string adapted(std::string_view original, bool fine_colours) {
    constexpr std::string_view kAsked = "precision mediump float;";
    std::string text(original);
    const size_t at = text.find(kAsked);
    if (at != std::string::npos && text.find("GL_FRAGMENT_PRECISION_HIGH") == std::string::npos) {
        text.replace(at, kAsked.size(), "#ifdef GL_FRAGMENT_PRECISION_HIGH\nprecision highp float;\n#else\nprecision mediump float;\n#endif\n");
    }
    constexpr std::string_view kFine = "precision highp float;";
    const size_t fine = fine_colours ? text.find(kFine) : std::string::npos;
    if (fine != std::string::npos) text.insert(fine + kFine.size(), "\nprecision highp sampler2D;");
    return text;
}

void replace(std::string& text, std::string_view old, std::string_view with) {
    for (size_t at = text.find(old); at != text.npos; at = text.find(old, at + with.size())) text.replace(at, old.size(), with);
}

// The same in GLSL 1.20 (OpenGL::takes_es_shaders). There all numbers are fine, nobody says how fine, and the derivatives always exist.
std::string in_old_language(std::string text) {
    for (const char* const fine : {"lowp", "mediump", "highp"}) {
        for (const char* const type : {"float", "int", "sampler2D"}) replace(text, std::string("precision ") + fine + " " + type + ";", "");
    }
    replace(text, "#extension GL_OES_standard_derivatives : enable", "");
    replace(text, "GL_OES_standard_derivatives", "DERIVATIVES");
    return "#define lowp\n#define mediump\n#define highp\n#define DERIVATIVES\n" + text;
}

// The same with its main() as a function that main() calls, and then something else. When that one ends early, the compiler makes a question of it
// (OpenGL::is_nouveau).
std::string with_main_inside(const std::string& text, const char* before = "", const char* after = "") {
    return "#define main all_of_it\n" + text + "\n#undef main\n" + before + "void main() {\n    all_of_it();\n" + after + "}\n";
}

// A window shows what is no number as black, and what lies beyond 0 or 1 as if it lay there. A canvas for HDR keeps all of it: whatever covers a pixel
// that is no number only in part becomes none either, a blur spreads it, and an alpha beyond them turns what is behind it around (OpenGL::has_bright_canvases).
// So nothing leaves a shader but what a window takes. One with HDR in its text may be brighter than white, or hands on what is, and so do GameMaker's
// filters, which draw a finished picture once more. For them it ends at 4, the light of 21 whites. What is no number is not greater than 0 either.
// It counts as finely as the shader does. With 16 bits it would round what an ordinary canvas gets, like the heights of a figure, by a step now and then.
std::string within_bounds(std::string_view name, const std::string& text) {
    constexpr std::string_view kFilter = "_filter_";
    const bool may_shine = text.find("HDR") != text.npos || name.substr(0, kFilter.size()) == kFilter;
    return with_main_inside(text, "float in_bounds(float part, float most) { return part > 0.0 ? min(part, most) : 0.0; }\n",
                            may_shine ? "    vec4 whole = gl_FragColor;\n"
                                        "    gl_FragColor = vec4(in_bounds(whole.r, 4.0), in_bounds(whole.g, 4.0), in_bounds(whole.b, 4.0), in_bounds(whole.a, 1.0));\n"
                                      : "    vec4 whole = gl_FragColor;\n"
                                        "    gl_FragColor = vec4(in_bounds(whole.r, 1.0), in_bounds(whole.g, 1.0), in_bounds(whole.b, 1.0), in_bounds(whole.a, 1.0));\n");
}

// What the system gets, for every shader of the program. Without a version a normal OpenGL would read it as its own, oldest language. The name is
// for the tools that show what a graphics processor does, and for tests.
std::string complete(const OpenGL& open_gl, uint32_t half, std::string_view name, std::string_view original) {
    std::string text = open_gl.takes_es_shaders ? "#version 100\n// " : "#version 120\n// ";
    std::string rest = adapted(original, open_gl.fine_colours);
    if (half == gl::kFragmentShader && open_gl.has_bright_canvases) rest = within_bounds(name, rest);
    else if (open_gl.is_nouveau) rest = with_main_inside(rest);
    return text.append(name).append("\n").append(open_gl.takes_es_shaders ? rest : in_old_language(rest));
}

// Asking a system for the result makes it wait for that, so nobody asks here.
uint32_t send(const OpenGL& open_gl, uint32_t kind, const std::string& text) {
    const char* texts[] = {text.c_str()};
    const uint32_t shader = open_gl.CreateShader(kind);
    open_gl.ShaderSource(shader, 1, texts, nullptr);
    open_gl.CompileShader(shader);
    return shader;
}

uint32_t join(const OpenGL& open_gl, const uint32_t (&halves)[2]) {
    const uint32_t program = open_gl.CreateProgram();
    for (const uint32_t half : halves) open_gl.AttachShader(program, half);
    open_gl.BindAttribLocation(program, 0, "in_Position");
    open_gl.BindAttribLocation(program, 1, "in_Colour");
    open_gl.BindAttribLocation(program, 2, "in_TextureCoord");
    open_gl.LinkProgram(program);
    return program;
}

// Whether the program works. If it does not, it is gone, and the log says why.
bool check(const OpenGL& open_gl, std::string_view name, uint32_t& program, uint32_t (&halves)[2]) {
    int good = 0;
    open_gl.GetProgramiv(program, gl::kLinkStatus, &good);
    if (!good) {
        const auto tell = [&](const char* reasons) { log_line("shader %.*s: %s", static_cast<int>(name.size()), name.data(), reasons); };
        bool told = false;
        for (const uint32_t half : halves) {
            int is_right = 0;
            open_gl.GetShaderiv(half, gl::kCompileStatus, &is_right);
            char reasons[1000] = "";
            if (!is_right) open_gl.GetShaderInfoLog(half, sizeof reasons, nullptr, reasons);
            if (!is_right && !told) tell(reasons);
            told = told || !is_right;
        }
        char reasons[1000] = "";
        if (!told) open_gl.GetProgramInfoLog(program, sizeof reasons, nullptr, reasons);
        if (!told) tell(reasons);
        open_gl.DeleteProgram(program);
        program = 0;
    }
    // The program keeps what it needs of them.
    for (uint32_t& half : halves) {
        open_gl.DeleteShader(half);
        half = 0;
    }
    return good != 0;
}

// Numbers in one element of a uniform of this type, 0 for types that no shader of the game uses.
int parts_of(uint32_t type) {
    switch (type) {
        case gl::kFloat: case gl::kInt1: case gl::kBool: return 1;
        case gl::kFloat2: case gl::kInt2: case gl::kBool2: return 2;
        case gl::kFloat3: case gl::kInt3: case gl::kBool3: return 3;
        case gl::kFloat4: case gl::kInt4: case gl::kBool4: return 4;
        default: return 0;
    }
}

bool holds_floats(uint32_t type) {
    return type == gl::kFloat || type == gl::kFloat2 || type == gl::kFloat3 || type == gl::kFloat4;
}

}  // namespace

uint32_t make_program(const OpenGL& open_gl, std::string_view name, std::string_view vertex, std::string_view fragment) {
    uint32_t halves[2] = {send(open_gl, gl::kVertexShader, complete(open_gl, gl::kVertexShader, name, vertex)),
                          send(open_gl, gl::kFragmentShader, complete(open_gl, gl::kFragmentShader, name, fragment))};
    uint32_t program = join(open_gl, halves);
    check(open_gl, name, program, halves);
    return program;
}

uint64_t Shader::key_in(const OpenGL& open_gl) const {
    return KeptPrograms::key_of(complete(open_gl, gl::kVertexShader, name, vertex), complete(open_gl, gl::kFragmentShader, name, fragment));
}

bool Shader::prepare(const OpenGL& open_gl, KeptPrograms& kept, bool waits) {
    if (condition == kNew) {
        const std::string texts[2] = {complete(open_gl, gl::kVertexShader, name, vertex), complete(open_gl, gl::kFragmentShader, name, fragment)};
        if (kept.wants_keys()) key = KeptPrograms::key_of(texts[0], texts[1]);
        if (recall(open_gl, kept)) {
            condition = kReady;
            was_kept = true;
            return list_uniforms(open_gl), true;
        }
        halves[0] = send(open_gl, gl::kVertexShader, texts[0]);
        halves[1] = send(open_gl, gl::kFragmentShader, texts[1]);
        condition = kSent;
    } else if (condition == kSent) {
        program = join(open_gl, halves);
        condition = kJoined;
    } else if (condition == kJoined) {
        constexpr int kOften = 1000;  // A system that never says yes has not understood the question.
        int is_translated = 1;
        if (!waits && open_gl.on_the_side && asked++ < kOften) open_gl.GetProgramiv(program, gl::kIsTranslated, &is_translated);
        if (!is_translated) return false;
        condition = check(open_gl, name, program, halves) && list_uniforms(open_gl) ? kReady : kBroken;
        if (condition == kReady) keep(open_gl, kept);
    } else {
        return false;
    }
    return true;
}

// As the driver translated it for an earlier start, or for somebody else. False if it has to do that again.
bool Shader::recall(const OpenGL& open_gl, KeptPrograms& kept) {
    program = kept.find_ready(key);
    if (program) return true;
    const KeptPrograms::Program before = kept.find(key);
    if (before.code.size == 0) return false;
    const double begin = Stopwatch::now();
    program = open_gl.CreateProgram();
    open_gl.ProgramBinary(program, before.format, before.code.data, static_cast<int>(before.code.size));
    int good = 0;
    open_gl.GetProgramiv(program, gl::kLinkStatus, &good);
    if (good) {
        const double end = Stopwatch::now();
        if (const uint32_t other = kept.took_back(end - begin) ? make_program(open_gl, name, vertex, fragment) : 0) {
            kept.compare(Stopwatch::now() - end);
            open_gl.DeleteProgram(other);
        }
        return true;
    }
    open_gl.DeleteProgram(program);
    program = 0;
    kept.forget();
    return false;
}

void Shader::keep(const OpenGL& open_gl, KeptPrograms& kept) const {
    if (!kept.is_open()) return;
    int length = 0;
    open_gl.GetProgramiv(program, gl::kProgramLength, &length);
    std::vector<uint8_t> code(static_cast<size_t>(std::max(length, 0)));
    uint32_t format = 0;
    int given = 0;
    if (length > 0) open_gl.GetProgramBinary(program, length, &given, &format, code.data());
    if (given > 0 && given <= length) kept.add(key, format, {code.data(), static_cast<size_t>(given)});
}

// One that is translated again after lose() has the same ones, and only OpenGL's places may be others.
// Uniforms and samplers are numbered in the order of their names so different drivers assign identical handles.
bool Shader::list_uniforms(const OpenGL& open_gl) {
    const int most = vertex.find("sampler2D") == vertex.npos ? kOfPixels : kStages;
    open_gl.UseProgram(program);
    if (samplers.empty()) samplers.push_back("gm_BaseTexture");
    int count = 0;
    open_gl.GetProgramiv(program, gl::kActiveUniforms, &count);
    struct Active {
        Uniform uniform;
        uint32_t type = 0;
    };
    std::vector<Active> active;
    active.reserve(static_cast<size_t>(std::max(count, 0)));
    for (int i = 0; i < count; i++) {
        char text[256] = "";
        Active one;
        open_gl.GetActiveUniform(program, static_cast<uint32_t>(i), sizeof text, nullptr, &one.uniform.elements, &one.type, text);
        one.uniform.name = text;
        one.uniform.place = open_gl.GetUniformLocation(program, text);
        if (const size_t bracket = one.uniform.name.find('['); bracket != std::string::npos) one.uniform.name.resize(bracket);
        active.push_back(std::move(one));
    }
    std::stable_sort(active.begin(), active.end(), [](const Active& a, const Active& b) { return a.uniform.name < b.uniform.name; });
    for (Active& one : active) {
        Uniform& uniform = one.uniform;
        const uint32_t type = one.type;
        if (uniform.name == "gm_Matrices") {
            matrices = uniform.place;
        } else if (uniform.name == "ToScreen") {
            to_screen = uniform.place;
        } else if (type == gl::kSampler2D) {
            int stage = find_sampler(uniform.name);
            if (stage < 0) {
                stage = static_cast<int>(samplers.size());
                if (stage == most) {
                    log_line("shader %.*s: more than %d textures", static_cast<int>(name.size()), name.data(), most);
                    open_gl.DeleteProgram(program);
                    program = 0;
                    return false;
                }
                samplers.push_back(uniform.name);
            }
            open_gl.Uniform1iv(uniform.place, 1, &stage);
        } else if (const int number = find_uniform(uniform.name); number >= 0) {
            uniforms[static_cast<size_t>(number)].place = uniform.place;
        } else if (parts_of(type) > 0) {
            uniform.parts = parts_of(type);
            uniform.whole = !holds_floats(type);
            uniform.first = wanted.size();
            wanted.resize(wanted.size() + uniform.count());
            uniforms.push_back(std::move(uniform));
        }
    }
    sent.assign(wanted.size(), 0);  // OpenGL also begins with zeros
    touched.reserve(uniforms.size());
    constexpr size_t kAnswers = 127;
    answers.assign(kAnswers, {});
    return true;
}

void Shader::lose() {
    condition = kNew;
    ways.clear();
    was_kept = false;
    program = halves[0] = halves[1] = 0;
    asked = 0;
    sent_in = matrices_sent = 0;
}

void Shader::share_with(const Shader& from) {
    shared.clear();
    for (const Uniform& uniform : uniforms) {
        const int number = from.find_uniform(uniform.name);
        const bool same = number >= 0 && from.uniforms[static_cast<size_t>(number)].count() == uniform.count();
        shared.push_back(same ? number : -1);
    }
    for (size_t stage = 0; stage < samplers.size(); stage++) shared_stages[stage] = from.find_sampler(samplers[stage]);
}

int Shader::find_uniform(std::string_view uniform) const {
    if (answers.empty()) return -1;
    Answer& answer = answers[reinterpret_cast<uintptr_t>(uniform.data()) % answers.size()];
    if (answer.name == uniform) return answer.number;
    answer = {std::string(uniform), -1};
    for (size_t i = 0; i < uniforms.size() && answer.number < 0; i++) {
        if (uniforms[i].name == uniform) answer.number = static_cast<int>(i);
    }
    return answer.number;
}

int Shader::find_sampler(std::string_view sampler) const {
    for (size_t i = 0; i < samplers.size(); i++) {
        if (samplers[i] == sampler) return static_cast<int>(i);
    }
    return -1;
}

// Where a uniform's numbers go, and not more of them than it has. nullptr for a uniform that does not exist.
uint32_t* Shader::touch(int uniform, size_t& count) {
    if (uniform < 0 || static_cast<size_t>(uniform) >= uniforms.size()) return nullptr;
    Uniform& one = uniforms[static_cast<size_t>(uniform)];
    if (!one.touched) touched.push_back(uniform);
    one.touched = true;
    count = std::min(count, one.count());
    return wanted.data() + one.first;
}

void Shader::clear() {
    for (size_t i = 0; i < uniforms.size(); i++) {
        size_t count = uniforms[i].count();
        uint32_t* const to = touch(static_cast<int>(i), count);
        std::fill(to, to + count, 0u);
    }
}

void Shader::set(int uniform, const float* values, size_t count) {
    uint32_t* to = touch(uniform, count);
    if (!to) return;
    if (uniforms[static_cast<size_t>(uniform)].whole) {
        for (size_t i = 0; i < count; i++) to[i] = static_cast<uint32_t>(static_cast<int32_t>(values[i]));
    } else {
        std::memcpy(to, values, count * sizeof *to);
    }
}

void Shader::set(int uniform, const int* values, size_t count) {
    uint32_t* to = touch(uniform, count);
    if (!to) return;
    for (size_t i = 0; i < count; i++) {
        const float real = static_cast<float>(values[i]);
        std::memcpy(to + i, uniforms[static_cast<size_t>(uniform)].whole ? static_cast<const void*>(values + i) : &real, sizeof *to);
    }
}

}  // namespace beyond
