#include "system/real_files.h"

#include <SDL.h>

#include <cerrno>
#include <filesystem>
#include <system_error>
#if defined(_WIN32)
#include <io.h>
#include <windows.h>
#else
#include <fcntl.h>
#include <sys/file.h>
#include <unistd.h>
#endif

namespace beyond {

namespace {

namespace fs = std::filesystem;

constexpr size_t kBlock = 512 * 1024;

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

}  // namespace

std::string program_folder() {
    char* path = SDL_GetBasePath();
    std::string result = path ? path : "";
    SDL_free(path);
    return result;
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

bool rename_file(const std::string& from, const std::string& to) {
    std::error_code problem;
    fs::rename(fs::u8path(from), fs::u8path(to), problem);
    return !problem;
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
    std::error_code unknown;
    if (fs::is_directory(fs::u8path(path), unknown)) return false;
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
    // Where a link leads, so that the link stays.
    std::error_code unknown;
    fs::path target = fs::u8path(path);
    if (fs::is_symlink(target, unknown)) {
        const fs::path linked = fs::canonical(target, unknown);
        if (!unknown) target = linked;
    }
    path_ = target.u8string();
    fresh_path_ = path_ + ".new";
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

bool FileWriter::finish(std::string& error) {
    if (!file_) errno = EBADF;
    if (!file_ || !reach_disk(file_)) {
        error = last_error();
        give_up();
        return false;
    }
    const bool closed = fclose(file_) == 0;
    file_ = nullptr;
    std::error_code problem;
    if (closed) fs::rename(fs::u8path(fresh_path_), fs::u8path(path_), problem);
    else problem = std::error_code(errno, std::generic_category());
    if (!problem) return true;
    error = problem.message();
    fs::remove(fs::u8path(fresh_path_), problem);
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

bool FolderLock::take(const std::string& folder) {
    if (handle_ != -1) return true;
#if defined(_WIN32)
    // A file that nobody else can open, and that goes when it is closed.
    const HANDLE file = CreateFileW(fs::u8path(folder + "/beyond.lock").c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
                                    FILE_ATTRIBUTE_HIDDEN | FILE_FLAG_DELETE_ON_CLOSE, nullptr);
    if (file != INVALID_HANDLE_VALUE) handle_ = reinterpret_cast<intptr_t>(file);
    return file != INVALID_HANDLE_VALUE || (GetLastError() != ERROR_SHARING_VIOLATION && GetLastError() != ERROR_ACCESS_DENIED);
#elif defined(__EMSCRIPTEN__)
    return folder.size() > 0;
#else
    const int file = ::open(folder.c_str(), O_RDONLY | O_CLOEXEC);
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
#elif !defined(__EMSCRIPTEN__)
    ::close(static_cast<int>(handle_));
#endif
    handle_ = -1;
}

}  // namespace beyond
