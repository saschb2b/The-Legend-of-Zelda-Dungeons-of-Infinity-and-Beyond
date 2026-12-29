#include "system/shader_process.h"

#if defined(_WIN64)
#include <windows.h>
#elif defined(__linux__) && !defined(__ANDROID__)
#include <sys/stat.h>
#include <unistd.h>
#endif

namespace beyond {

bool shader_answer([[maybe_unused]] uintptr_t pipe, [[maybe_unused]] uint8_t value) {
#if defined(_WIN64)
    const HANDLE out = reinterpret_cast<HANDLE>(pipe);
    DWORD sent = 0;
    return GetFileType(out) == FILE_TYPE_PIPE && WriteFile(out, &value, 1, &sent, nullptr) && sent == 1;
#elif defined(__linux__) && !defined(__ANDROID__)
    struct stat status = {};
    const int out = static_cast<int>(pipe);
    return out > 2 && static_cast<uintptr_t>(out) == pipe && fstat(out, &status) == 0 && S_ISFIFO(status.st_mode) && write(out, &value, 1) == 1;
#else
    return false;
#endif
}

}  // namespace beyond
