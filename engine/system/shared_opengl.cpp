#include "system/shared_opengl.h"

#include <SDL.h>

#include <cstddef>
#include <cstring>
#include <type_traits>

namespace beyond {

namespace {

// Whether a list of names with spaces between them has this one.
bool has_word(const char* list, const char* word) {
    const size_t length = std::strlen(word);
    for (const char* found = list ? std::strstr(list, word) : nullptr; found; found = std::strstr(found + length, word)) {
        if ((found == list || found[-1] == ' ') && (found[length] == ' ' || found[length] == 0)) return true;
    }
    return false;
}

}  // namespace

bool SharedOpenGl::load() {
    bool complete = true;
    const auto find = [&](auto& function, const char* name) {
        function = reinterpret_cast<std::remove_reference_t<decltype(function)>>(SDL_GL_GetProcAddress(name));
        complete = complete && function;
    };
#define BEYOND_FIND(name) find(name, "gl" #name)
    BEYOND_FIND(GetString);
    BEYOND_FIND(GetError);
    BEYOND_FIND(GetIntegerv);
    BEYOND_FIND(GetUnsignedBytevEXT);
    BEYOND_FIND(GetUnsignedBytei_vEXT);
    BEYOND_FIND(Flush);
    BEYOND_FIND(Finish);
    BEYOND_FIND(GenTextures);
    BEYOND_FIND(DeleteTextures);
    BEYOND_FIND(BindTexture);
    BEYOND_FIND(TexParameteri);
    BEYOND_FIND(TexStorageMem2DEXT);
    BEYOND_FIND(CreateMemoryObjectsEXT);
    BEYOND_FIND(DeleteMemoryObjectsEXT);
    BEYOND_FIND(MemoryObjectParameterivEXT);
    BEYOND_FIND(ImportMemoryFdEXT);
    BEYOND_FIND(GenSemaphoresEXT);
    BEYOND_FIND(DeleteSemaphoresEXT);
    BEYOND_FIND(ImportSemaphoreFdEXT);
    BEYOND_FIND(WaitSemaphoreEXT);
    BEYOND_FIND(SignalSemaphoreEXT);
#undef BEYOND_FIND
    // Some systems give an address for every name, so the list of what is there decides.
    const char* const extensions = GetString ? reinterpret_cast<const char*>(GetString(shared_gl::kExtensions)) : nullptr;
    return complete && has_word(extensions, "GL_EXT_memory_object_fd") && has_word(extensions, "GL_EXT_semaphore_fd");
}

}  // namespace beyond
