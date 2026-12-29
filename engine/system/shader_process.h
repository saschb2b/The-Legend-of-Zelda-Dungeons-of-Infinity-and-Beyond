// The game starts copies of itself before it opens OpenGL. The only answers are a few bytes on a private pipe (app/shader_work.h).
#pragma once

#include <cstdint>

namespace beyond {

bool shader_answer(uintptr_t pipe, uint8_t value);

}  // namespace beyond
