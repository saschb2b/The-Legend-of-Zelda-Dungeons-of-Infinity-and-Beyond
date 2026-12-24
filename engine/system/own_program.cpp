#include "system/own_program.h"

#include <SDL_platform.h>

#include <algorithm>
#include <cerrno>
#include <cstring>
#include <filesystem>
#include <system_error>
#if defined(_WIN32)
#include <windows.h>
#else
#include <fcntl.h>
#include <signal.h>
#include <sys/wait.h>
#include <unistd.h>
#endif

#include "system/clock.h"
#include "system/real_files.h"

#if defined(__linux__) && !defined(__ANDROID__)
extern "C" __attribute__((visibility("hidden"))) const uint8_t __ehdr_start[];  // where the linker lets this program begin in memory
#endif

namespace beyond {

namespace {

namespace fs = std::filesystem;

[[maybe_unused]] fs::path real(const std::string& path) { return fs::u8path(path); }

#if defined(_WIN32)
fs::path replaced(const std::string& program) { return real(program + ".old"); }
#elif defined(__linux__) && !defined(__ANDROID__)
// Whoever is started with "ld-linux.so PROGRAM" is told that ld-linux.so is the program that runs. Nothing may ever take its place.
bool is_this_program(const std::string& path) {
    uint8_t begin[64];
    FileReader file;
    return file.open(path) && file.read(0, begin, sizeof begin) && memcmp(begin, __ehdr_start, sizeof begin) == 0;
}
#endif

}  // namespace

std::string program_file() {
#if defined(_WIN32)
    std::wstring path(32768, 0);
    path.resize(GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size())));
    return fs::path(path).u8string();
#elif defined(__linux__) && !defined(__ANDROID__)
    std::error_code problem;
    const std::string path = fs::read_symlink("/proc/self/exe", problem).u8string();
    return is_this_program(path) ? path : std::string();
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

void Trial::start([[maybe_unused]] const std::string& program) {
    constexpr double kLongest = 20;  // seconds. A virus scanner may look at it first
    stop();
    good_ = false;
    until_ = Clock::now() + kLongest;
#if defined(_WIN32)
    std::wstring line = L"\"" + real(program).wstring() + L"\" --version";
    STARTUPINFOW how = {};
    how.cb = sizeof how;
    PROCESS_INFORMATION started = {};
    if (!CreateProcessW(real(program).c_str(), line.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &how, &started)) return;
    CloseHandle(started.hThread);
    process_ = reinterpret_cast<intptr_t>(started.hProcess);
#elif !defined(__EMSCRIPTEN__) && !defined(__ANDROID__)
    std::error_code unknown;  // some disks do not know such permissions, and there every file may run
    fs::permissions(real(program), fs::perms::owner_exec | fs::perms::group_exec | fs::perms::others_exec, fs::perm_options::add, unknown);
    keep_files_to_ourselves();
    const int nothing = open("/dev/null", O_RDWR);
    const pid_t child = fork();
    if (child == 0) {
        for (const int file : {0, 1, 2}) dup2(nothing, file);
        execl(program.c_str(), program.c_str(), "--version", nullptr);
        _exit(127);
    }
    if (nothing >= 0) close(nothing);
    process_ = std::max<pid_t>(child, 0);
#endif
}

bool Trial::runs() {
    if (process_ == 0) return false;
    bool ended = false;
#if defined(_WIN32)
    DWORD code = 1;
    ended = WaitForSingleObject(reinterpret_cast<HANDLE>(process_), 0) == WAIT_OBJECT_0;
    if (ended) {
        good_ = GetExitCodeProcess(reinterpret_cast<HANDLE>(process_), &code) && code == 0;
        CloseHandle(reinterpret_cast<HANDLE>(process_));
    }
#elif !defined(__EMSCRIPTEN__) && !defined(__ANDROID__)
    int status = 0;
    ended = waitpid(static_cast<pid_t>(process_), &status, WNOHANG) != 0;
    good_ = ended && WIFEXITED(status) && WEXITSTATUS(status) == 0;
#endif
    if (ended) process_ = 0;
    else if (Clock::now() > until_) stop();
    return process_ != 0;
}

void Trial::stop() {
    if (process_ == 0) return;
#if defined(_WIN32)
    TerminateProcess(reinterpret_cast<HANDLE>(process_), 1);
    CloseHandle(reinterpret_cast<HANDLE>(process_));
#elif !defined(__EMSCRIPTEN__) && !defined(__ANDROID__)
    kill(static_cast<pid_t>(process_), SIGKILL);
    waitpid(static_cast<pid_t>(process_), nullptr, 0);
#endif
    process_ = 0;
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
