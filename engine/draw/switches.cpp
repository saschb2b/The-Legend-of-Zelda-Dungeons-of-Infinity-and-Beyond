// The part of Graphics for a driver that mixes up the uniforms of a shader (OpenGL::mixes_uniforms). Nothing is drawn there with a shader that has a
// switch, a `uniform bool`: for each setting of them comes one with the same text in which they are settled as true or false. So whatever the driver
// does, the floor's shader has nothing in it that could give it the colour of an enemy.
#include <algorithm>
#include <string>

#include "draw/graphics.h"

namespace beyond {

namespace {

std::string line_of(const std::string& name) { return "uniform bool " + name + ";"; }

}  // namespace

// With more of them there would be too many shaders. Only that of an old screen (shd_CRT) has more, and nobody changes them within a picture.
void Graphics::find_switches(Shader& shader) {
    constexpr size_t kMost = 2;
    shader.switches.clear();
    for (size_t i = 0; i < shader.uniforms.size(); i++) {
        if (shader.fragment.find(line_of(shader.uniforms[i].name)) != shader.fragment.npos) shader.switches.push_back(static_cast<int>(i));
    }
    if (shader.switches.size() > kMost) shader.switches.clear();
}

// The first switch is the lowest bit of a setting's number.
void Graphics::settle(int number) {
    std::vector<int> settled;
    for (size_t setting = 0; setting < size_t{1} << shaders_[index(number)].switches.size(); setting++) {
        const Shader& from = shaders_[index(number)];  // only until the next one is added
        std::string name(from.name), text(from.fragment);
        for (size_t i = 0; i < from.switches.size(); i++) {
            const std::string& one = from.uniforms[index(from.switches[i])].name;
            const std::string line = line_of(one);
            const bool is_on = setting >> i & 1;
            text.replace(text.find(line), line.size(), "\n#define " + one + (is_on ? " true\n" : " false\n"));
            name.append(is_on ? " with " : " without ").append(one);
        }
        const std::string_view vertex = from.vertex, its_name = settled_texts_.emplace_back(std::move(name)), its_text = settled_texts_.emplace_back(std::move(text));
        settled.push_back(add_variant(number, its_name, vertex, its_text));
    }
    shaders_[index(number)].settled = std::move(settled);
}

bool Graphics::are_settled(int shader) const {
    const Shader& one = shaders_[index(shader)];
    if (one.switches.empty()) return true;
    return !one.settled.empty() && std::all_of(one.settled.begin(), one.settled.end(), [&](int settled) { return shaders_[index(settled)].is_done(); });
}

// The next part of those that are not there yet.
bool Graphics::prepare_settled(int shader) {
    if (shaders_[index(shader)].settled.empty()) settle(shader);
    const std::vector<int>& settled = shaders_[index(shader)].settled;
    return std::any_of(settled.begin(), settled.end(), [&](int one) { return prepare_shader(one); });
}

// Only what is sent now. What a recording has noted keeps the shader that its scripts know.
void Graphics::use_settled() {
    for (Command& command : commands_) {
        State& state = command.state;
        if (command.kind == Command::kClear || state.shader < 0 || shaders_[index(state.shader)].switches.empty()) continue;
        if (shaders_[index(state.shader)].settled.empty()) settle(state.shader);
        const Shader& shader = shaders_[index(state.shader)];
        size_t setting = 0;
        for (size_t i = 0; i < shader.switches.size(); i++) {
            const uint32_t place = uniform_places_[state.uniforms + index(shader.switches[i])];
            if (uniform_values_[place] != 0) setting |= size_t{1} << i;
        }
        exchange_shader(state, shader.settled[setting]);
    }
}

// All that is smaller than a vector of four, the larger ones first: after such a vector or a matrix it may not be what it was. The driver may leave out
// what it believes to have already, so each of them hears something else before.
void Graphics::send_small(const Shader& shader) {
    constexpr uint32_t kOne = 0x3f800000;  // as a float
    for (int parts = 3; parts > 0; parts--) {
        for (const Shader::Uniform& uniform : shader.uniforms) {
            if (uniform.parts != parts || uniform.elements > 1) continue;
            const uint32_t* const values = shader.sent.data() + uniform.first;
            uint32_t others[3] = {};
            for (int i = 0; i < parts; i++) others[i] = values[i] ? 0 : uniform.whole ? 1 : kOne;
            send_uniform(uniform, others);
            send_uniform(uniform, values);
        }
    }
}

}  // namespace beyond
