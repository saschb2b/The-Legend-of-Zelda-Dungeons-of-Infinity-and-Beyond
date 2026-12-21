#pragma once

#include <emscripten.h>

namespace browser {
inline bool opening = true;

// One Room_Init draw can interpret millions of instructions, including a
// single call that parses the entire dungeon database. Share a time budget
// across both loops. Suspending the stack preserves the current game step.
inline void yieldDuringStartup(unsigned cost) {
    static unsigned work = 0;
    static double deadline = 0;
    if (!opening) return;
    work += cost;
    if (work < 8192) return;
    work = 0;
    if (emscripten_get_now() < deadline) return;
    emscripten_sleep(0);
    deadline = emscripten_get_now() + 24;
}
}  // namespace browser
