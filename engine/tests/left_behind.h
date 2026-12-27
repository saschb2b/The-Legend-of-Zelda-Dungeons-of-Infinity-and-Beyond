// Whether a shader of the view lives from what somebody else has left there. Nothing says so when it was never given a canvas or a number: it reads the one of whoever was drawn
// before, and the light of a thing hangs on that.
#pragma once

#include <array>
#include <cstdint>
#include <cstring>
#include <iterator>
#include <map>
#include <string>
#include <type_traits>
#include <vector>

#include "draw/graphics.h"
#include "draw_context.h"
#include "view/shader_tools.h"

namespace test {

// What shaders call by one of these names is the same canvas for all of them in a picture. It looks at every drawing, so its functions of OpenGL take the place of the real ones.
// The canvas of the shadows counts for whatever stands in a room, whose shaders have KeptHere. The one of glows only asks for it, and only gets it, where a carpet of light lies.
class CanvasesByName {
public:
    static void* find(const char* name) {  // instead of test::find
        void* const real = test::find(name);
        const auto is = [&](const char* other) { return std::strcmp(name, other) == 0; };
        const auto stands_for = [&](auto& kept, auto* own) { return kept = reinterpret_cast<std::remove_reference_t<decltype(kept)>>(real), reinterpret_cast<void*>(own); };
        if (is("glUseProgram")) return known.clear(), stands_for(real_use, use);
        if (is("glLinkProgram")) return stands_for(real_link, link);
        if (is("glActiveTexture")) return stands_for(real_stage, stage);
        if (is("glBindTexture")) return stands_for(real_bind, bind);
        if (is("glDrawElements")) return stands_for(real_draw, draw);
        return real;
    }
    static void begin() { seen.clear(); }                  // a picture
    static inline std::map<std::string, int> wrong;        // which names stood for two canvases, and how often

private:
    static constexpr const char* kNames[] = {"Shadow", "Noise", "Grain", "Leaves", "Bark"};
    static constexpr size_t kShadow = 0;
    static constexpr uint32_t kFirstStage = 0x84C0, kActiveUniforms = 0x8B86, kSampler = 0x8B5E;
    struct Read {
        size_t name;
        size_t stage;
    };
    static void use(uint32_t number) { real_use(program = number); }
    static void link(uint32_t number) { known.erase(number), real_link(number); }
    static void stage(uint32_t number) { real_stage(number), present = number - kFirstStage; }
    static void bind(uint32_t target, uint32_t texture) {
        if (present < bound.size()) bound[present] = texture;
        real_bind(target, texture);
    }
    static void draw(uint32_t mode, int count, uint32_t type, const void* first) {
        for (const Read& read : reads_of(program)) {
            const auto [one, is_new] = seen.try_emplace(read.name, bound[read.stage]);
            if (!is_new && one->second != bound[read.stage]) wrong[kNames[read.name]]++;
        }
        real_draw(mode, count, type, first);
    }
    static const std::vector<Read>& reads_of(uint32_t number) {
        const auto found = known.find(number);
        if (found != known.end()) return found->second;
        std::vector<Read>& reads = known[number];
        const auto ask = [](const char* name) { return find_function(name); };
        const auto get_program = reinterpret_cast<void (*)(uint32_t, uint32_t, int*)>(ask("glGetProgramiv"));
        const auto get_uniform = reinterpret_cast<void (*)(uint32_t, uint32_t, int, int*, int*, uint32_t*, char*)>(ask("glGetActiveUniform"));
        const auto get_place = reinterpret_cast<int (*)(uint32_t, const char*)>(ask("glGetUniformLocation"));
        const auto get_value = reinterpret_cast<void (*)(uint32_t, int, int*)>(ask("glGetUniformiv"));
        int count = 0;
        if (number) get_program(number, kActiveUniforms, &count);
        for (int i = 0; i < count; i++) {
            char name[64] = {};
            int length = 0, size = 0, value = 0;
            uint32_t type = 0;
            get_uniform(number, static_cast<uint32_t>(i), sizeof name, &length, &size, &type, name);
            if (type != kSampler) continue;
            get_value(number, get_place(number, name), &value);
            for (size_t which = 0; which < std::size(kNames); which++) {
                if (std::strcmp(kNames[which], name) == 0 && (which != kShadow || get_place(number, "KeptHere") >= 0)) reads.push_back({which, static_cast<size_t>(value)});
            }
        }
        return reads;
    }
    static inline void (*real_use)(uint32_t) = nullptr;
    static inline void (*real_link)(uint32_t) = nullptr;
    static inline void (*real_stage)(uint32_t) = nullptr;
    static inline void (*real_bind)(uint32_t, uint32_t) = nullptr;
    static inline void (*real_draw)(uint32_t, int, uint32_t, const void*) = nullptr;
    static inline std::map<uint32_t, std::vector<Read>> known;  // by program
    static inline std::map<size_t, uint32_t> seen;
    static inline std::array<uint32_t, 32> bound{};
    static inline uint32_t program = 0, present = 0;
};

// Gives the shaders of bodies and of what grows numbers that belong nowhere, as if something in the deepest shade had been drawn last.
inline void leave_shade_behind(beyond::Graphics& graphics) {
    using beyond::put;
    const int before = graphics.shader();
    for (const char* const name : {"body", "plant", "meadow"}) {
        const int shader = graphics.find_shader(name);
        if (shader < 0) continue;
        graphics.set_shader(shader);
        put(graphics, "OnFloor", {0.01f, 0.01f, 0, 0});
        put(graphics, "Floor", 40.0f);
        put(graphics, "Fall", {0.3f, 0.7f});
        put(graphics, "OnStill", {0.01f, 0.01f, 0.0001f, 0.0001f});
        put(graphics, "KeptHere", 1.0f);
        put(graphics, "Shaded", {1, 1});
    }
    graphics.set_shader(before);
}

}  // namespace test
