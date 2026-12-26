#include "system/own_pages.h"

#include <SDL_platform.h>

#if defined(__linux__) && !defined(__ANDROID__)

#include <SDL.h>
#include <fcntl.h>
#include <signal.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/statfs.h>
#include <sys/syscall.h>
#include <sys/sysmacros.h>
#include <sys/uio.h>
#include <unistd.h>

#include <algorithm>
#include <cerrno>
#include <cstdio>
#include <cstring>
#include <vector>

#include "core/log.h"
#include "system/own_program.h"

namespace beyond {

namespace {

// Some of the program's memory whose pages come from a file.
struct Part {
    uint8_t* begin;
    size_t size;
    int may;  // PROT_READ and so on
};

std::vector<Part> parts_from(uint64_t disk) {
    std::vector<Part> parts;
    FILE* const file = fopen("/proc/self/maps", "re");
    if (!file) return parts;
    unsigned long begin = 0, end = 0;
    unsigned major = 0, minor = 0;
    char may[5];
    while (fscanf(file, "%lx-%lx %4s %*x %x:%x%*[^\n]", &begin, &end, may, &major, &minor) == 5) {
        const int all = (may[0] == 'r' ? PROT_READ : 0) | (may[1] == 'w' ? PROT_WRITE : 0) | (may[2] == 'x' ? PROT_EXEC : 0);
        if (makedev(major, minor) == disk && all != 0 && may[3] == 'p') parts.push_back({reinterpret_cast<uint8_t*>(begin), end - begin, all});
    }
    fclose(file);
    return parts;
}

// Puts a copy in the place of pages that nobody writes to. For everybody who reads them or runs in them that is a single step. If they `may` do
// nothing they are only read.
int take_copy(uint8_t* begin, size_t size, int may) {
    void* const copy = mmap(nullptr, size, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_POPULATE, -1, 0);
    if (copy == MAP_FAILED) return errno;
    const iovec from = {begin, size}, to = {copy, size};
    const ssize_t copied = process_vm_readv(getpid(), &to, 1, &from, 1, 0);  // memcpy() would crash at a page that cannot be read
    int problem = copied < 0 ? errno : static_cast<size_t>(copied) < size ? EFAULT : 0;
    const bool takes = problem == 0 && may != 0;
    if (takes && (mprotect(copy, size, may) != 0 || mremap(copy, size, size, MREMAP_MAYMOVE | MREMAP_FIXED, begin) == MAP_FAILED)) problem = errno;
    if (!takes || problem != 0) munmap(copy, size);
    return problem;
}

// A page that can be written to becomes the program's own with the first change. This one leaves everything as it is, also what others write there
// at the same moment.
__attribute__((no_sanitize("address"))) void change_nothing(uint8_t* begin, size_t size) {
    const auto page = static_cast<size_t>(sysconf(_SC_PAGESIZE));
    for (size_t at = 0; at < size; at += page) {
        uint8_t is = __atomic_load_n(begin + at, __ATOMIC_RELAXED);
        __atomic_compare_exchange_n(begin + at, &is, is, false, __ATOMIC_RELAXED, __ATOMIC_RELAXED);
    }
}

// What the program needs until it has all of its pages.
struct Taking {
    SDL_Thread* thread = nullptr;
    int file = -1;  // the program in its folder
    struct sigaction before = {};
};

Taking& taking() {
    static Taking one;
    return one;
}

// A page cannot be read. If the folder has gone, somebody has ended the program in the middle of its start, and that is no crash. With 0 in
// place of a signal this ends nothing, but goes the same way, so that its own pages are there when it counts.
void miss_page(int signal) {
    constexpr char kWords[] = "The AppImage was closed before the game was there.\nThe program ends.\n";
    char words[sizeof kWords];
    for (size_t i = 0; i < sizeof kWords; i++) words[i] = kWords[i];
    struct statfs folder;
    const bool is_there = syscall(SYS_fstatfs, taking().file, &folder) == 0;
    if (signal != 0 && is_there) {  // The file is damaged, and the page comes again
        sigaction(signal, &taking().before, nullptr);
        return;
    }
    syscall(SYS_write, fileno(log_file() ? log_file() : stderr), words, signal == 0 ? 0 : sizeof words - 1);
    syscall(signal == 0 ? SYS_getpid : SYS_exit_group, 0);
}

int take_all(void*) {
    struct stat program;
    const int problem = fstat(taking().file, &program) == 0 ? take_pages_from(program.st_dev) : errno;
    if (problem == EFAULT) miss_page(SIGBUS);
    if (problem != 0) log_line("The program needs the folder of its AppImage until its end: %s", problem == EFAULT ? "a page cannot be read" : strerror(problem));
    return 0;
}

}  // namespace

int take_pages_from(uint64_t disk) {
    constexpr size_t kPiece = 256 * 1024;  // While one is put into its place, whoever needs a new page has to wait
    int first = 0;
    for (const Part& part : parts_from(disk)) {
        if (part.may & PROT_WRITE) {
            change_nothing(part.begin, part.size);
            continue;
        }
        int may = part.may;
        for (size_t at = 0; at < part.size; at += kPiece) {
            const int problem = take_copy(part.begin + at, std::min(kPiece, part.size - at), may);
            if (first == 0) first = problem;
            if (problem != 0 && problem != EFAULT) may = 0;  // refused, and so would be the others. Once read they stay until somebody needs the room
        }
    }
    return first;
}

void take_own_pages() {
    if (!is_image_mounted()) return;
    Taking& one = taking();
    one.file = open("/proc/self/exe", O_RDONLY | O_CLOEXEC);
    if (one.file < 0) return;
    SDL_InitSubSystem(SDL_INIT_EVENTS);  // SDL makes SIGTERM an event from here on, and not from the window on
    miss_page(0);
    struct sigaction action = {};
    action.sa_handler = miss_page;
    action.sa_flags = SA_ONSTACK;
    sigaction(SIGBUS, &action, &one.before);
    one.thread = SDL_CreateThread(take_all, "own pages", nullptr);
    if (!one.thread) take_all(nullptr);
}

void wait_for_own_pages() {
    Taking& one = taking();
    if (one.file < 0) return;
    SDL_WaitThread(one.thread, nullptr);
    sigaction(SIGBUS, &one.before, nullptr);
    close(one.file);
    one = {};
}

}  // namespace beyond

#else

namespace beyond {

void take_own_pages() {}
void wait_for_own_pages() {}
int take_pages_from(uint64_t) { return 0; }

}  // namespace beyond

#endif
