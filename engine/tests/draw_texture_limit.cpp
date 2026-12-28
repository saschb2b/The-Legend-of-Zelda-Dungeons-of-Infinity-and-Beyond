// The context disappears after the engine's shader is ready. The driver no longer answers queries.
#include <string>
#include <string_view>

#include "blind_gl.h"
#include "draw/graphics.h"
#include "system_checks.h"

using namespace beyond;

namespace {

void BEYOND_GL_CALL no_answer(uint32_t, int*) {}

void* without_limit(const char* name) {
    return std::string_view(name) == "glGetIntegerv" ? reinterpret_cast<void*>(no_answer) : blind::find(name);
}

}  // namespace

int main() {
    Graphics graphics;
    std::string error;
    check(!graphics.start(without_limit, error) && !error.empty(), "no texture limit at the first start");
    graphics.stop();
    error.clear();
    check(graphics.start(blind::find, error), "a working context");
    check(!graphics.renew(without_limit, error) && !error.empty(), "the next context cannot use the old limit");
    graphics.stop();
    return result();
}
