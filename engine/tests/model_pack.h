// Use the same model reader in the small tests without opening a game.
#pragma once

#include "tests/files.h"
#include "view/model_files.h"

namespace beyond {

inline void open_models() {
    ModelFiles::start([](const std::string& path, std::vector<uint8_t>& out) {
        out = read_file(std::string(BEYOND_CHECKOUT) + "/game/" + path);
        return !out.empty();
    });
}

}  // namespace beyond
