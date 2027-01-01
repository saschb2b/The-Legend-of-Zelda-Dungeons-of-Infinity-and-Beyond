#include "system/real_files.h"

#include <SDL.h>

#include <algorithm>
#include <cerrno>
#include <filesystem>
#include <system_error>
#if defined(_WIN32)
#include <io.h>
#include <windows.h>
#else
#include <fcntl.h>
#if !defined(__SWITCH__) && !defined(__WIIU__) && !defined(__3DS__) && !defined(__vita__)
#include <sys/file.h>
#endif
#include <unistd.h>
#endif

#include "system/own_program.h"
#include "system/switch.h"

namespace beyond {

namespace {

namespace fs = std::filesystem;

#if defined(__3DS__)
constexpr size_t kBlock = 16 * 1024;
#else
constexpr size_t kBlock = 512 * 1024;
#endif
constexpr const char *kBefore = ".before", *kNew = ".new";

std::string last_error() { return std::error_code(errno, std::generic_category()).message(); }

// Whether everything that was written to a file has reached the disk.
bool reach_disk(FILE* file) {
    if (fflush(file) != 0) return false;
#if defined(_WIN32)
    return _commit(_fileno(file)) == 0;
#else
    return fsync(fileno(file)) == 0 || errno == EINVAL;  // some file systems cannot do it
#endif
}

// Whether everything that was written to a file is on its way to the disk, ahead of the name that it gets next. Windows and macOS keep to that order
// only for those who wait, so there it is the same.
bool set_off(FILE* file) {
#if defined(_WIN32) || defined(__APPLE__) || defined(__vita__)
    return reach_disk(file);
#else
    if (fflush(file) != 0) return false;
#if defined(__linux__) && !defined(__ANDROID__)
    sync_file_range(fileno(file), 0, 0, SYNC_FILE_RANGE_WRITE);
#endif
    return true;
#endif
}

}  // namespace

std::string program_folder() {
#if defined(__WIIU__)
    return {};
#elif defined(__SWITCH__)
    const std::string file = switch_program();
    return file.substr(0, file.rfind('/') + 1);
#else
    if (const std::string image = app_image(); !image.empty()) return image.substr(0, image.rfind('/') + 1);
    char* path = SDL_GetBasePath();
    std::string result = path ? path : "";
    SDL_free(path);
    return result;
#endif
}

bool make_folder(const std::string& path, std::string& error) {
    std::error_code problem, unknown;
    fs::create_directories(fs::u8path(path), problem);
    if (fs::is_directory(fs::u8path(path), unknown)) return true;
    error = problem ? problem.message() : "it is a file";
    return false;
}

uint64_t free_space(const std::string& folder) {
    std::error_code problem;
    const fs::space_info space = fs::space(fs::u8path(folder), problem);
    return problem ? UINT64_MAX : space.available;
}

uint64_t file_size(const std::string& path) {
    std::error_code problem;
    const uint64_t size = fs::file_size(fs::u8path(path), problem);
    return problem ? 0 : size;
}

void remove_file(const std::string& path) {
    std::error_code unknown;
    fs::remove(fs::u8path(path), unknown);
}

bool rename_file(const std::string& from, const std::string& to, std::string& error) {
    if (kRenamesInSteps) return rename_in_steps(from, to, error);
    const fs::path source = fs::u8path(from), target = fs::u8path(to);
    std::error_code problem;
    fs::rename(source, target, problem);
#if defined(_WIN32)
    // Whoever looks for viruses opens a file as soon as it is written, and nothing gets another name as long as somebody has it open.
    constexpr int kTries = 15;
    constexpr Uint32 kPause = 20;  // milliseconds
    std::error_code unknown;
    for (int i = 0; problem && i < kTries && fs::exists(source, unknown); i++) {
        SDL_Delay(kPause);
        problem.clear();
        fs::rename(source, target, problem);
    }
#endif
    if (problem) error = problem.message();
    return !problem;
}

bool rename_in_steps(const std::string& from, const std::string& to, std::string& error) {
    const fs::path source = fs::u8path(from), target = fs::u8path(to), before = fs::u8path(to + kBefore);
    std::error_code problem, unknown;
    if (!fs::exists(source, unknown)) {
        error = std::make_error_code(std::errc::no_such_file_or_directory).message();
        return false;
    }
    const bool is_taken = fs::exists(target, unknown);
    if (is_taken) {
        fs::remove(before, unknown);
        fs::rename(target, before, problem);
    }
    if (!problem) {
        fs::rename(source, target, problem);
        if (is_taken && problem) fs::rename(before, target, unknown);
        if (is_taken && !problem) fs::remove(before, unknown);
    }
    if (problem) error = problem.message();
    return !problem;
}

void end_renames(const std::string& folder, bool below) {
    std::error_code problem, unknown;
    std::vector<fs::path> found;
    for (fs::recursive_directory_iterator entry(fs::u8path(folder), problem), end; !problem && entry != end; entry.increment(problem)) {
        if (!below) entry.disable_recursion_pending();
        if (entry->path().extension() == kBefore) found.push_back(entry->path());
    }
    for (const fs::path& before : found) {
        fs::path target = before, fresh;
        target.replace_extension();
        fresh = target;
        fresh += kNew;
        // Without the target it was the moment between the two steps. A new file that a FileWriter has written is complete then.
        if (!fs::exists(target, unknown)) fs::rename(fs::exists(fresh, unknown) ? fresh : before, target, unknown);
        if (fs::exists(target, unknown)) fs::remove(before, unknown);
    }
}

std::string last_name(const std::filesystem::path& path) {
#if defined(_WIN32)
    const std::wstring name = path.filename().wstring();
    std::string text(name.size() * 3, '\0');
    text.resize(static_cast<size_t>(WideCharToMultiByte(CP_UTF8, 0, name.data(), static_cast<int>(name.size()), text.data(), static_cast<int>(text.size()), nullptr, nullptr)));
    return text;
#else
    return path.filename().u8string();
#endif
}

std::vector<std::string> files_in(const std::string& folder, std::string_view end) {
    std::vector<std::string> names;
    std::error_code problem;
    if (folder.empty()) return names;
    for (fs::directory_iterator entry(fs::u8path(folder), problem), last; !problem && entry != last; entry.increment(problem)) {
        std::error_code unknown;
        const std::string name = last_name(entry->path());
        const bool fits = name.size() > end.size() && std::string_view(name).substr(name.size() - end.size()) == end;
        if (fits && entry->is_regular_file(unknown)) names.push_back(name);
    }
    std::sort(names.begin(), names.end());
    return names;
}

bool read_file(const std::string& path, std::vector<uint8_t>& contents) {
    contents.clear();
    FileReader file;
    if (!file.open(path)) return false;
    contents.resize(static_cast<size_t>(file.size()));
    return file.read(0, contents.data(), contents.size());
}

bool write_file(const std::string& path, Bytes contents, std::string& error) {
    FileWriter file;
    return file.open(path, error) && file.write(contents, error) && file.finish(error);
}

bool write_soon(const std::string& path, Bytes contents, std::string& error) {
    FileWriter file;
    return file.open(path, error) && file.write(contents, error) && file.finish_soon(error);
}

bool says_full(const std::string& reason) {
    const auto says = [&](int number) { return reason == std::error_code(number, std::generic_category()).message(); };
#if defined(EDQUOT)
    if (says(EDQUOT)) return true;
#endif
    return says(ENOSPC);
}

void keep_names(const std::string& folder) {
#if defined(__linux__) && !defined(__ANDROID__)
    const int file = ::open(folder.c_str(), O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    if (file < 0) return;
    fsync(file);
    ::close(file);
#else
    (void)folder;  // there it takes no longer than a moment, or nobody pulls out the battery
#endif
}

#if !defined(__IPHONEOS__)  // ios.mm
void leave_out_of_backups(const std::string&) {}
#endif

bool write_quickly(const std::string& path, Bytes contents, std::string& error) {
    FILE* file = open_to_write(path, error);
    if (!file) return false;
    bool good = fwrite(contents.data, 1, contents.size, file) == contents.size;
    if (!good) error = last_error();
    if (fclose(file) != 0 && good) {
        error = last_error();
        good = false;
    }
    return good;
}

FILE* open_to_write(const std::string& path, std::string& error) {
#if defined(_WIN32)
    FILE* file = _wfopen(fs::u8path(path).c_str(), L"wb");
#else
    FILE* file = fopen(path.c_str(), "wb");
#endif
    if (!file) error = last_error();
    return file;
}

// --- Reading ------------------------------------------------------------------------------------------------------------------------

void FileReader::close() {
    if (file_) SDL_RWclose(file_);
    file_ = nullptr;
    size_ = at_ = 0;
}

bool FileReader::open(const std::string& path) {
    close();
#if !(defined(__3DS__) && defined(__arm__))
    std::error_code unknown;
    if (fs::is_directory(fs::u8path(path), unknown)) return false;
#endif
    file_ = SDL_RWFromFile(path.c_str(), "rb");
    const Sint64 size = file_ ? SDL_RWsize(file_) : -1;
    if (size > 0) size_ = static_cast<uint64_t>(size);
    return size >= 0;
}

bool FileReader::read(uint64_t at, uint8_t* to, size_t count) {
    if (at > size_ || count > size_ - at) return false;
    if (at != at_ && SDL_RWseek(file_, static_cast<Sint64>(at), RW_SEEK_SET) != static_cast<Sint64>(at)) return false;
    at_ = at;
    while (count > 0) {
        const size_t some = SDL_RWread(file_, to, 1, count);
        if (some == 0) return false;
        at_ += some;
        to += some;
        count -= some;
    }
    return true;
}

// --- Writing ------------------------------------------------------------------------------------------------------------------------

bool FileWriter::open(const std::string& path, std::string& error) {
    give_up();
#if defined(__3DS__) && defined(__arm__)
    path_ = path;
#else
    // Where a link leads, so that the link stays.
    std::error_code unknown;
    fs::path target = fs::u8path(path);
    if (fs::is_symlink(target, unknown)) {
        const fs::path linked = fs::canonical(target, unknown);
        if (!unknown) target = linked;
    }
    path_ = target.u8string();
#endif
    fresh_path_ = path_ + kNew;
    file_ = open_to_write(fresh_path_, error);
    if (!file_) return false;
    if (!buffer_) buffer_.reset(new char[kBlock]);
    setvbuf(file_, buffer_.get(), _IOFBF, kBlock);
    size_ = asked_ = waited_ = 0;
    return true;
}

bool FileWriter::write(Bytes contents, std::string& error) {
    if (!file_) errno = EBADF;
    if (!file_ || (contents.size > 0 && fwrite(contents.data, 1, contents.size, file_) != contents.size)) {
        error = last_error();
        give_up();
        return false;
    }
    size_ += contents.size;
    if (size_ > asked_ + kBlock) hurry();
    return true;
}

// Asks the system to write the blocks that are complete, and waits for those it was asked for before. Otherwise it collects a hundred
// megabytes in memory, and at the end the program stands still until a slow card has taken all of them.
void FileWriter::hurry() {
    const uint64_t complete = (size_ - 1) / kBlock * kBlock;  // a full buffer stays in memory until one byte more comes
#if defined(__linux__) && !defined(__ANDROID__)
    const auto order = [&](uint64_t from, uint64_t to, unsigned what) {
        if (from < to) sync_file_range(fileno(file_), static_cast<int64_t>(from), static_cast<int64_t>(to - from), what);
    };
    order(asked_, complete, SYNC_FILE_RANGE_WRITE);
    order(waited_, asked_, SYNC_FILE_RANGE_WAIT_BEFORE);
#endif
    waited_ = asked_;
    asked_ = complete;
}

bool FileWriter::finish(std::string& error) { return take_name(file_ && reach_disk(file_), error); }
bool FileWriter::finish_soon(std::string& error) { return take_name(file_ && set_off(file_), error); }

bool FileWriter::take_name(bool is_ready, std::string& error) {
    if (!file_) errno = EBADF;
    if (!is_ready) {
        error = last_error();
        give_up();
        return false;
    }
    const bool closed = fclose(file_) == 0;
    file_ = nullptr;
    if (!closed) error = last_error();
    if (closed && rename_file(fresh_path_, path_, error)) return true;
    remove_file(fresh_path_);
    return false;
}

void FileWriter::give_up() {
    if (!file_) return;
    fclose(file_);
    file_ = nullptr;
    std::error_code unknown;
    fs::remove(fs::u8path(fresh_path_), unknown);
}

// --- One program at a time -------------------------------------------------------------------------------------------------------------

bool FolderLock::take(const std::string& folder) { return hold(folder, folder + "/beyond.lock"); }
bool FolderLock::take_file(const std::string& file) { return hold(file, file + ".lock"); }

// Windows needs a file as a sign.
bool FolderLock::hold([[maybe_unused]] const std::string& path, [[maybe_unused]] const std::string& sign) {
    if (handle_ != -1) return true;
#if defined(BEYOND_XBOX)
    return true;  // A single app owns LocalState.
#elif defined(_WIN32)
    // A file that nobody else can open, and that goes when it is closed.
    const fs::path place = fs::u8path(sign);
    const HANDLE file = CreateFileW(place.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_HIDDEN | FILE_FLAG_DELETE_ON_CLOSE, nullptr);
    if (file != INVALID_HANDLE_VALUE) {
        handle_ = reinterpret_cast<intptr_t>(file);
        return true;
    }
    if (GetLastError() != ERROR_ACCESS_DENIED) return GetLastError() != ERROR_SHARING_VIOLATION;
    // Nobody may write here, or only whoever has made the file. If a power cut has left it, one can read it. If another program holds it or has
    // just closed it, one cannot.
    const HANDLE left = CreateFileW(place.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr);
    if (left == INVALID_HANDLE_VALUE) return GetLastError() == ERROR_FILE_NOT_FOUND;
    CloseHandle(left);
    return true;
#elif defined(__EMSCRIPTEN__) || defined(__SWITCH__) || defined(__WIIU__) || defined(__3DS__) || defined(__vita__) || defined(__ANDROID__) || defined(__IPHONEOS__)
    return true;  // there is only this one, and iOS ends an app that holds a file while it rests
#else
    const int file = ::open(path.c_str(), O_RDONLY | O_CLOEXEC);
    if (file < 0) return true;
    if (flock(file, LOCK_EX | LOCK_NB) != 0 && errno == EWOULDBLOCK) {
        ::close(file);
        return false;
    }
    handle_ = file;
    return true;
#endif
}

void FolderLock::let_go() {
    if (handle_ == -1) return;
#if defined(_WIN32)
    CloseHandle(reinterpret_cast<HANDLE>(handle_));
#elif !defined(__EMSCRIPTEN__) && !defined(__SWITCH__) && !defined(__WIIU__) && !defined(__3DS__) && !defined(__vita__) && !defined(__ANDROID__) && !defined(__IPHONEOS__)
    ::close(static_cast<int>(handle_));
#endif
    handle_ = -1;
}

}  // namespace beyond
