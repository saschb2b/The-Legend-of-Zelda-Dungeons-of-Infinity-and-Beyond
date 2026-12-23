// An effect of a layer: one of the game's filters with its settings. Drawing::make_effect makes one, Drawing::apply uses it.
#pragma once

#include <cstdint>
#include <string_view>
#include <vector>

namespace beyond {

struct Effect {
    static constexpr int kMostNumbers = 4;

    struct Setting {
        std::string_view name;               // of the shader's uniform
        float numbers[kMostNumbers] = {};
        int count = 0;
        bool timed = false;                  // the numbers are for one second and grow with the time
        int sprite = -1;                     // for a setting that is a texture
        uint32_t sampling = 0;               // Graphics::kFiltered and kRepeated
    };

    int shader = -1;                         // -1: the game has no such filter, so nothing happens
    std::vector<Setting> settings;

    // fx_set_parameter. A name that the filter does not have is ignored.
    void set(std::string_view name, const float* numbers, int count);
};

}  // namespace beyond
