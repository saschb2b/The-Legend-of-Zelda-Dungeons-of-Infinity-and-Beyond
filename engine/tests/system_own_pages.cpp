// Tries what the program of an AppImage does at its start (system/own_pages.h): it takes its pages into memory of its own while others run in them,
// read them and write to them. Here that is this test, perhaps with the libraries that lie on the same disk.
#include "system/own_pages.h"

#include <SDL_platform.h>

#include "tests/system_checks.h"

#if defined(__linux__) && !defined(__ANDROID__)
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/prctl.h>
#include <sys/sysmacros.h>
#include <sys/wait.h>
#include <unistd.h>

#include <atomic>
#include <cerrno>
#include <cstring>
#include <thread>
#include <vector>

using namespace beyond;

namespace {

constexpr size_t kPage = 4096;

// Values in the file of this program: one that nobody changes, and one in each of several pages that a thread of its own counts with.
constexpr struct Constants {
    constexpr Constants() {
        for (size_t i = 0; i < 256 * 1024; i++) values[i] = static_cast<uint32_t>(i * 2654435761U);
    }
    uint32_t values[256 * 1024] = {};
} constants;
struct alignas(kPage) Counter {
    std::atomic<uint64_t> value{1};
} counters[4];

uint32_t sum_of_constants() {
    uint32_t sum = 0;
    for (const uint32_t value : constants.values) sum = sum * 31 + value;
    return sum;
}

// The disk of the file whose pages lie at this place, as the system names it. 0 if they come from none.
uint64_t disk_at(const void* place) {
    const auto at = reinterpret_cast<unsigned long>(place);
    FILE* const file = fopen("/proc/self/maps", "r");
    unsigned long begin = 0, end = 0;
    unsigned major = 0, minor = 0;
    uint64_t disk = 0;
    while (file && fscanf(file, "%lx-%lx %*s %*x %x:%x%*[^\n]", &begin, &end, &major, &minor) == 4) {
        if (at >= begin && at < end) disk = makedev(major, minor);
    }
    if (file) fclose(file);
    return disk;
}

// Whether the system would have to read this page from a file again if it had no room for it.
bool needs_file(const void* place) {
    const auto at = reinterpret_cast<unsigned long>(place);
    FILE* const file = fopen("/proc/self/smaps", "r");
    char line[8192];
    bool here = false, needs = true;
    unsigned long begin = 0, end = 0, size = 0, own = 0;
    while (file && fgets(line, sizeof line, file)) {
        char may[5];
        if (sscanf(line, "%lx-%lx %4s", &begin, &end, may) == 3) here = at >= begin && at < end;
        if (here) sscanf(line, "Size: %lu", &size);
        if (here && sscanf(line, "Anonymous: %lu", &own) == 1) needs = own < size;
    }
    if (file) fclose(file);
    return needs;
}

const void* place_of(uint32_t (*function)()) { return reinterpret_cast<const void*>(function); }

// Threads that count with a load and a store of their own, so that whatever is written there in between would be lost.
class Counting {
public:
    Counting() {
        for (Counter& counter : counters) {
            threads_.emplace_back([this, &counter] {
                uint64_t mine = 1;
                while (goes_on_) {
                    counter.value.store(counter.value.load(std::memory_order_relaxed) + 1, std::memory_order_relaxed);
                    mine++;
                }
                if (counter.value != mine) lost_ = true;
            });
        }
        while (counters[0].value < 1000 || counters[3].value < 1000) std::this_thread::yield();
    }
    // Whether nobody has lost anything.
    bool end() {
        goes_on_ = false;
        for (std::thread& thread : threads_) thread.join();
        return !lost_;
    }

private:
    std::atomic<bool> goes_on_{true}, lost_{false};
    std::vector<std::thread> threads_;
};

void check_taken() {
    const uint64_t disk = disk_at(place_of(sum_of_constants));
    const uint32_t before = sum_of_constants();
    check(disk != 0 && needs_file(place_of(sum_of_constants)) && needs_file(&constants), "at first the pages are those of the file");
    Counting counting;
    std::atomic<bool> goes_on{true}, wrong{false};
    std::thread runs([&] {
        while (goes_on) wrong = wrong || sum_of_constants() != before;
    });
    check_same(take_pages_from(disk), 0, "all pages are taken");
    goes_on = false;
    runs.join();
    check(!wrong && sum_of_constants() == before, "who runs in them or reads them does not see that");
    check(counting.end(), "nor who writes to them");
    check(!needs_file(place_of(sum_of_constants)) && !needs_file(&constants) && !needs_file(counters), "then the program needs its file no more");
    check_same(take_pages_from(disk), 0, "a second time there is nothing to do");
}

// A file that has become shorter is the same as a folder that is gone: the system cannot read its pages.
void check_missing() {
    const std::string path = "own-pages-" + std::to_string(getpid());
    const int file = open(path.c_str(), O_RDWR | O_CREAT | O_TRUNC | O_CLOEXEC, 0600);
    unlink(path.c_str());
    const std::string text(3 * kPage, 'x');
    check(write(file, text.data(), text.size()) == static_cast<ssize_t>(text.size()), "there is a file");
    void* const pages = mmap(nullptr, text.size(), PROT_READ, MAP_PRIVATE, file, 0);
    check(pages != MAP_FAILED && memcmp(pages, text.data(), text.size()) == 0 && ftruncate(file, kPage) == 0, "of which only the first page is left");
    check_same(take_pages_from(disk_at(pages)), EFAULT, "a page that cannot be read is no crash");
    check(memcmp(pages, text.data(), kPage) == 0 && needs_file(pages), "and everything stays as it was");
    munmap(pages, text.size());
    close(file);
}

// Some systems do not let a program make memory that it can run in.
void check_refused() {
    fflush(stdout);
    const pid_t child = fork();
    if (child == 0) {
        constexpr int kRefuse = 65;  // PR_SET_MDWE, since Linux 6.3
        if (prctl(kRefuse, 1UL, 0UL, 0UL, 0UL) != 0) _exit(printf("This system cannot refuse that.\n") < 0);
        const uint32_t before = sum_of_constants();
        check_same(take_pages_from(disk_at(place_of(sum_of_constants))), EACCES, "the system does not allow it");
        check(needs_file(place_of(sum_of_constants)) && sum_of_constants() == before, "the program goes on as it is");
        check(!needs_file(&constants), "and has the pages that it only reads");
        fflush(stdout);
        _exit(failures);
    }
    int code = 0;
    check(waitpid(child, &code, 0) == child && code == 0, "a system that does not allow it");
}

}  // namespace

int main() {
    check_refused();
    check_taken();
    check_missing();
    return result();
}

#else

int main() { return beyond::result(); }  // Elsewhere there are no AppImages

#endif
