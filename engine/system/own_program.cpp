#include "system/own_program.h"

#include <SDL_platform.h>

#include <algorithm>
#include <cerrno>
#include <cstring>
#include <filesystem>
#include <string_view>
#include <system_error>

// These Homebrew Launchers own the running program. There is no child process or executable replacement.
#if defined(__3DS__) || defined(__WIIU__) || defined(__vita__)
#define BEYOND_NO_SUBPROCESSES
#endif

#if defined(_WIN32) && !defined(BEYOND_XBOX)
#include <windows.h>
#include <tlhelp32.h>
#elif defined(__SWITCH__)
#include <switch.h>
#elif defined(__EMSCRIPTEN__)
#include <emscripten.h>
#elif !defined(_WIN32) && !defined(BEYOND_NO_SUBPROCESSES)
#include <fcntl.h>
#include <signal.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>
#endif

#include "core/bytes.h"
#include "system/clock.h"
#include "system/platform.h"
#include "system/real_files.h"
#include "system/switch.h"

// Whether a program can start another one as Unix does it.
#if !defined(_WIN32) && !defined(__EMSCRIPTEN__) && !defined(__ANDROID__) && !defined(__SWITCH__) && !defined(__IPHONEOS__) && !defined(BEYOND_NO_SUBPROCESSES)
#define BEYOND_STARTS_OTHERS
#endif

#if defined(__linux__) && !defined(__ANDROID__)
extern "C" __attribute__((visibility("hidden"))) const uint8_t __ehdr_start[];  // where the linker lets this program begin in memory
#endif

namespace beyond {

namespace {

namespace fs = std::filesystem;

[[maybe_unused]] fs::path real(const std::string& path) { return fs::u8path(path); }

#if defined(__EMSCRIPTEN__)
// By then the last saves are in the database (system/program.cpp).
EM_JS(void, load_page_at_end, (), {
    Module["onExit"] = () => location.reload();
});
#endif

#if defined(_WIN32) && !defined(BEYOND_XBOX)
fs::path replaced(const std::string& program) { return real(program + ".old"); }

std::wstring this_program() {
    std::wstring path(32768, 0);
    path.resize(GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size())));
    return path;
}

// A folder as Windows writes it when nobody has shortened its names, with no quotes around it and nothing at its end.
std::wstring plain(std::wstring folder) {
    if (!folder.empty() && folder[0] == L'"') folder = folder.substr(1, folder.find(L'"', 1) - 1);
    while (!folder.empty() && (folder.back() == L'\\' || folder.back() == L'/' || folder.back() == 0)) folder.pop_back();
    std::wstring whole(32768, 0);
    whole.resize(GetLongPathNameW(folder.c_str(), whole.data(), static_cast<DWORD>(whole.size())));
    return whole.empty() ? folder : whole;
}

std::wstring text_in(HKEY entry, const wchar_t* name) {
    wchar_t text[1024];
    DWORD size = sizeof text;
    return RegGetValueW(entry, nullptr, name, RRF_RT_REG_SZ, nullptr, text, &size) == ERROR_SUCCESS ? text : L"";
}
#elif defined(__linux__) && !defined(__ANDROID__)
std::string this_program() {
    std::error_code problem;
    return fs::read_symlink("/proc/self/exe", problem).u8string();
}

// Whoever is started with "ld-linux.so PROGRAM" is told that ld-linux.so is the program that runs. Nothing may ever take its place.
bool is_this_program(const std::string& path) {
    uint8_t begin[64];
    FileReader file;
    return file.open(path) && file.read(0, begin, sizeof begin) && memcmp(begin, __ehdr_start, sizeof begin) == 0;
}
#elif defined(__SWITCH__)
constexpr std::string_view kEnd = ".nro", kBefore = "-before.nro";

// Where the version before this one waits, and what says that this one has begun to show whether it works.
std::string before(const std::string& program) { return program.substr(0, program.size() - kEnd.size()) + std::string(kBefore); }
std::string tried(const std::string& program) { return program + ".tried"; }
// The place that such an old version had, empty if this is none.
std::string after(const std::string& program) {
    const size_t rest = program.size() - std::min(program.size(), kBefore.size());
    return program.compare(rest, kBefore.size(), kBefore) == 0 ? program.substr(0, rest) + std::string(kEnd) : std::string();
}

// The code begins with a mark and its length. Behind it lie the icon and the words that the menu shows, first of all the name.
bool is_ours(const std::string& program) {
    constexpr std::string_view kName = "Dungeons of Infinity and Beyond";
    uint8_t mark[16], more[0x38], name[kName.size()];
    FileReader file;
    if (!file.open(program) || !file.read(0x10, mark, sizeof mark) || memcmp(mark, "NRO0", 4) != 0) return false;
    const uint64_t code = Bytes{mark, sizeof mark}.u32(8);
    if (!file.read(code, more, sizeof more) || memcmp(more, "ASET", 4) != 0) return false;
    const uint64_t words = static_cast<uint64_t>(Bytes{more, sizeof more}.i64(0x18)), size = static_cast<uint64_t>(Bytes{more, sizeof more}.i64(0x20));
    return code + words + size <= file.size() && file.read(code + words, name, sizeof name) && memcmp(name, kName.data(), kName.size()) == 0;
}
#endif

// Every program that is started from an AppImage hears of it, but only what lies in its folder belongs to it.
std::string find_app_image() {
#if defined(__linux__) && !defined(__ANDROID__)
    std::error_code problem, unknown;
    const std::string image = environment("APPIMAGE"), folder = fs::canonical(real(environment("APPDIR")), problem).u8string() + "/";
    if (!problem && this_program().compare(0, folder.size(), folder) == 0 && fs::is_regular_file(real(image), unknown)) return image;
#endif
    return {};
}

// If it could not be mounted, the next one has to be told as well that it shall unpack itself.
[[maybe_unused]] void tell_to_unpack() {
    if (!app_image().empty() && !is_image_mounted()) set_environment("APPIMAGE_EXTRACT_AND_RUN", "1");
}

}  // namespace

std::string program_file() {
#if defined(_WIN32) && !defined(BEYOND_XBOX)
    return fs::path(this_program()).u8string();
#elif defined(__linux__) && !defined(__ANDROID__)
    if (const std::string image = app_image(); !image.empty()) return image;
    const std::string path = this_program();
    return is_this_program(path) ? path : std::string();
#elif defined(__SWITCH__)
    std::error_code unknown;
    for (const std::string& path : {switch_program(), after(switch_program())}) {
        if (path.size() > kEnd.size() && fs::exists(real(path), unknown)) return path;
    }
    return {};
#else
    return {};
#endif
}

std::string app_image() {
    static const std::string image = find_app_image();  // its folder may be gone before the program (own_pages.h)
    return image;
}

bool is_image_mounted() {
#if defined(__linux__) && !defined(__ANDROID__)
    static const bool mounted = [] {
        struct stat folder, around;
        const std::string place = app_image().empty() ? std::string() : environment("APPDIR");
        return !place.empty() && stat(place.c_str(), &folder) == 0 && stat((place + "/..").c_str(), &around) == 0 && folder.st_dev != around.st_dev;
    }();
    return mounted;
#else
    return false;
#endif
}

std::string app_image_icon() { return app_image().empty() ? std::string() : environment("APPDIR") + "/.DirIcon"; }

void tell_windows([[maybe_unused]] const std::string& version) {
#if defined(_WIN32) && !defined(BEYOND_XBOX)
    CreateMutexW(nullptr, FALSE, L"DungeonsOfInfinityAndBeyond");  // it goes with the program
    HKEY entry;
    const wchar_t* const place = L"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\Dungeons of Infinity and Beyond";
    if (RegOpenKeyExW(HKEY_CURRENT_USER, place, 0, KEY_QUERY_VALUE | KEY_SET_VALUE, &entry) != ERROR_SUCCESS) return;
    const std::wstring installed = plain(text_in(entry, L"InstallLocation")), here = plain(fs::path(this_program()).parent_path().wstring());
    const std::wstring now = real(version).wstring();
    if (CompareStringOrdinal(installed.c_str(), -1, here.c_str(), -1, TRUE) == CSTR_EQUAL && text_in(entry, L"DisplayVersion") != now) {
        RegSetValueExW(entry, L"DisplayVersion", 0, REG_SZ, reinterpret_cast<const BYTE*>(now.c_str()), static_cast<DWORD>((now.size() + 1) * sizeof(wchar_t)));
    }
    RegCloseKey(entry);
#endif
}

bool replace_program(const std::string& program, const std::string& fresh, std::string& error) {
    std::error_code problem;
#if defined(BEYOND_XBOX) || defined(BEYOND_NO_SUBPROCESSES)
    (void)program;
    (void)fresh;
    problem = std::make_error_code(std::errc::operation_not_supported);
#elif defined(_WIN32)
    // It can get another name while it runs. Between the two steps there is no program for a moment too short for anything to happen. ReplaceFile
    // takes the same two, and the new program would get the old one's sign that it comes from the internet: Windows would warn after each update.
    remove_replaced_program(program);
    fs::rename(real(program), replaced(program), problem);
    if (!problem) {
        fs::rename(real(fresh), real(program), problem);
        std::error_code unknown;
        if (problem) fs::rename(replaced(program), real(program), unknown);
    }
#elif defined(__SWITCH__)
    // At no moment there is none that the menu could open.
    std::error_code unknown;
    fs::remove(real(tried(program)), unknown);
    fs::remove(real(before(program)), unknown);
    fs::rename(real(program), real(before(program)), problem);
    if (!problem) fs::rename(real(fresh), real(program), problem);
    if (problem) fs::rename(real(before(program)), real(program), unknown);
#else
    fs::rename(real(fresh), real(program), problem);
#endif
    error = problem.message();
    return !problem;
}

void wait_for_previous_program() {
#if defined(_WIN32) && !defined(BEYOND_XBOX)
    const std::wstring here = this_program(), old = here + L".old";
    if (here.empty() || GetFileAttributesW(old.c_str()) == INVALID_FILE_ATTRIBUTES) return;
    // Older versions pass no handle to start_again. Find the parent and make sure it is this very installation.
    const HANDLE list = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (list == INVALID_HANDLE_VALUE) return;
    PROCESSENTRY32W entry{};
    entry.dwSize = sizeof entry;
    DWORD parent = 0;
    for (BOOL more = Process32FirstW(list, &entry); more; more = Process32NextW(list, &entry)) {
        if (entry.th32ProcessID == GetCurrentProcessId()) {
            parent = entry.th32ParentProcessID;
            break;
        }
    }
    CloseHandle(list);
    if (!parent) return;
    const HANDLE process = OpenProcess(SYNCHRONIZE | PROCESS_QUERY_LIMITED_INFORMATION, FALSE, parent);
    if (!process) return;
    std::wstring path(32768, 0);
    DWORD length = static_cast<DWORD>(path.size());
    FILETIME theirs, ours, exit, kernel, user;
    if (QueryFullProcessImageNameW(process, 0, path.data(), &length) && GetProcessTimes(process, &theirs, &exit, &kernel, &user) &&
        GetProcessTimes(GetCurrentProcess(), &ours, &exit, &kernel, &user) && CompareFileTime(&theirs, &ours) <= 0) {
        path.resize(length);
        // The system can still know the original name even though replace_program has moved it aside.
        if (lstrcmpiW(path.c_str(), here.c_str()) == 0 || lstrcmpiW(path.c_str(), old.c_str()) == 0) WaitForSingleObject(process, 3000);
    }
    CloseHandle(process);
#endif
}

void remove_replaced_program([[maybe_unused]] const std::string& program) {
#if defined(_WIN32) && !defined(BEYOND_XBOX)
    std::error_code unknown;
    if (!program.empty()) fs::remove(replaced(program), unknown);
#endif
}

bool start_again(const std::string& program, [[maybe_unused]] char** arguments) {
#if defined(BEYOND_XBOX) || defined(BEYOND_NO_SUBPROCESSES)
    (void)program;
    return false;
#elif defined(_WIN32)
    std::wstring line = GetCommandLineW();  // the arguments as they were written, with all quotes
    STARTUPINFOW how = {};
    how.cb = sizeof how;
    PROCESS_INFORMATION started = {};
    if (!CreateProcessW(real(program).c_str(), line.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &how, &started)) return false;
    CloseHandle(started.hThread);
    CloseHandle(started.hProcess);
    return true;
#elif defined(__SWITCH__)
    return envHasNextLoad() && R_SUCCEEDED(envSetNextLoad(program.c_str(), ("\"" + program + "\"").c_str()));  // when this one has ended
#elif defined(__EMSCRIPTEN__)
    load_page_at_end();
    return program.empty();
#else
    tell_to_unpack();
    keep_files_to_ourselves();
    execv(program.c_str(), arguments);
    return false;
#endif
}

#if defined(__SWITCH__)

bool goes_back() {
    const std::string program = program_file();
    std::error_code problem;
    std::string error;
    if (program.empty()) return false;
    if (const std::string its_place = after(program); !its_place.empty()) {  // the player has opened the old one, or the power went just then
        fs::remove(real(its_place), problem);
        fs::rename(real(program), real(its_place), problem);
        return false;
    }
    if (!fs::exists(real(before(program)), problem)) return false;
    if (!fs::exists(real(tried(program)), problem)) {
        write_file(tried(program), {}, error);
        return false;
    }
    fs::remove(real(tried(program)), problem);
    fs::remove(real(program), problem);
    fs::rename(real(before(program)), real(program), problem);
    return !problem && start_again(program, nullptr);
}

void ends_well() {
    if (const std::string program = program_file(); !program.empty()) remove_file(tried(program));
}

void has_proved() {
    ends_well();
    if (const std::string program = program_file(); !program.empty()) remove_file(before(program));
}

#else

bool goes_back() { return false; }
void ends_well() {}
void has_proved() {}

#endif

void Trial::start([[maybe_unused]] const std::string& program) {
    constexpr double kLongest = 20;  // seconds. A virus scanner may look at it first
    stop();
    good_ = false;
    until_ = Clock::now() + kLongest;
#if defined(_WIN32) && !defined(BEYOND_XBOX)
    std::wstring line = L"\"" + real(program).wstring() + L"\" --version";
    STARTUPINFOW how = {};
    how.cb = sizeof how;
    PROCESS_INFORMATION started = {};
    if (!CreateProcessW(real(program).c_str(), line.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &how, &started)) return;
    CloseHandle(started.hThread);
    process_ = reinterpret_cast<intptr_t>(started.hProcess);
#elif defined(__SWITCH__)
    good_ = is_ours(program);
#elif defined(BEYOND_STARTS_OTHERS)
    std::error_code unknown;  // some disks do not know such permissions, and there every file may run
    fs::permissions(real(program), fs::perms::owner_exec | fs::perms::group_exec | fs::perms::others_exec, fs::perm_options::add, unknown);
    tell_to_unpack();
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
#if defined(_WIN32) && !defined(BEYOND_XBOX)
    DWORD code = 1;
    ended = WaitForSingleObject(reinterpret_cast<HANDLE>(process_), 0) == WAIT_OBJECT_0;
    if (ended) {
        good_ = GetExitCodeProcess(reinterpret_cast<HANDLE>(process_), &code) && code == 0;
        CloseHandle(reinterpret_cast<HANDLE>(process_));
    }
#elif defined(BEYOND_STARTS_OTHERS)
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
#if defined(_WIN32) && !defined(BEYOND_XBOX)
    TerminateProcess(reinterpret_cast<HANDLE>(process_), 1);
    CloseHandle(reinterpret_cast<HANDLE>(process_));
#elif defined(BEYOND_STARTS_OTHERS)
    kill(static_cast<pid_t>(process_), SIGKILL);
    waitpid(static_cast<pid_t>(process_), nullptr, 0);
#endif
    process_ = 0;
}

void keep_files_to_ourselves() {
#if !defined(_WIN32) && !defined(__EMSCRIPTEN__) && !defined(__SWITCH__) && !defined(BEYOND_NO_SUBPROCESSES)
    std::error_code problem;
    for (fs::directory_iterator file("/dev/fd", problem), end; !problem && file != end; file.increment(problem)) {
        const int number = atoi(file->path().filename().c_str());
        if (number > 2) fcntl(number, F_SETFD, FD_CLOEXEC);
    }
#endif
}

}  // namespace beyond
