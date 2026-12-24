#include "system/own_program.h"

#include <SDL_platform.h>

#include <cerrno>
#include <filesystem>
#include <system_error>
#if defined(_WIN32)
#include <windows.h>
#else
#include <fcntl.h>
#include <unistd.h>
#endif

namespace beyond {

namespace {

namespace fs = std::filesystem;

[[maybe_unused]] fs::path real(const std::string& path) { return fs::u8path(path); }

#if defined(_WIN32)
fs::path replaced(const std::string& program) { return real(program + ".old"); }
#endif

}  // namespace

std::string program_file() {
#if defined(_WIN32)
    std::wstring path(32768, 0);
    path.resize(GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size())));
    return fs::path(path).u8string();
#elif defined(__linux__) && !defined(__ANDROID__)
    std::error_code problem;
    return fs::read_symlink("/proc/self/exe", problem).u8string();
#else
    return {};
#endif
}

bool replace_program(const std::string& program, const std::string& fresh, std::string& error) {
    std::error_code problem;
#if defined(_WIN32)
    // It can get another name while it runs. Between the two steps there is no program for a moment too short for anything to happen.
    remove_replaced_program(program);
    fs::rename(real(program), replaced(program), problem);
    if (!problem) {
        fs::rename(real(fresh), real(program), problem);
        std::error_code unknown;
        if (problem) fs::rename(replaced(program), real(program), unknown);
    }
#else
    fs::rename(real(fresh), real(program), problem);
#endif
    error = problem.message();
    return !problem;
}

void remove_replaced_program([[maybe_unused]] const std::string& program) {
#if defined(_WIN32)
    std::error_code unknown;
    if (!program.empty()) fs::remove(replaced(program), unknown);
#endif
}

bool start_again(const std::string& program, [[maybe_unused]] char** arguments) {
#if defined(_WIN32)
    std::wstring line = GetCommandLineW();  // the arguments as they were written, with all quotes
    STARTUPINFOW how = {};
    how.cb = sizeof how;
    PROCESS_INFORMATION started = {};
    if (!CreateProcessW(real(program).c_str(), line.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &how, &started)) return false;
    CloseHandle(started.hThread);
    CloseHandle(started.hProcess);
    return true;
#elif defined(__EMSCRIPTEN__)
    return program.empty();
#else
    keep_files_to_ourselves();
    execv(program.c_str(), arguments);
    return false;
#endif
}

void keep_files_to_ourselves() {
#if !defined(_WIN32) && !defined(__EMSCRIPTEN__)
    std::error_code problem;
    for (fs::directory_iterator file("/dev/fd", problem), end; !problem && file != end; file.increment(problem)) {
        const int number = atoi(file->path().filename().c_str());
        if (number > 2) fcntl(number, F_SETFD, FD_CLOEXEC);
    }
#endif
}

}  // namespace beyond
