// The file with translated programs that goes from one start of the program to the next (draw/kept_programs.h): what comes out of it is what
// was put in, or nothing.
#include "draw/kept_programs.h"

#include <string>
#include <vector>

#include "system_checks.h"

using namespace beyond;

namespace {

std::vector<uint8_t> some_code(size_t size, int first) {
    std::vector<uint8_t> code(size);
    for (size_t i = 0; i < size; i++) code[i] = static_cast<uint8_t>(first + static_cast<int>(i) * 7);
    return code;
}

bool has(const KeptPrograms& kept, uint64_t key, uint32_t format, const std::vector<uint8_t>& code) {
    const KeptPrograms::Program found = kept.find(key);
    return found.format == format && std::vector<uint8_t>(found.code.data, found.code.data + found.code.size) == code;
}

// Whether taking back is worth its time, with seconds that nobody has to wait for.
void check_worth(const std::vector<uint8_t>& file) {
    KeptPrograms kept;
    kept.open(file, "a driver");
    check(!kept.took_back(0.1) && !kept.took_back(0.09) && !kept.took_back(0.02), "nobody asks while all of them together take no time");
    int asked = 0;
    for (; asked < 20 && kept.took_back(0.003); asked++) kept.compare(asked == 1 ? 0.001 : 0.1);
    check(asked == 4 && kept.is_open(), "translating took longer three times of four, so what is kept stays");
    const std::vector<uint8_t> stays = kept.take();
    kept.open(stays, "a driver");
    check(kept.find(1).code.size > 0 && !kept.took_back(5) && !kept.took_back(5), "which the next start knows");

    kept.open(file, "a driver");
    check(!kept.took_back(0.3), "the first one may take long, while the driver gets ready");
    asked = 0;
    for (; asked < 20 && kept.took_back(0.075); asked++) kept.compare(asked == 0 ? 0.1 : 0.002);
    check(asked == 4 && !kept.is_open() && kept.find(1).code.size == 0, "translating was quicker three times of four, so nothing is taken back any more");
    const std::vector<uint8_t> small = some_code(5, 1);
    kept.add(5, 7, {small.data(), small.size()});
    check(kept.find(5).code.size == 0 && kept.has_news(), "and nothing is kept for this driver");
    const std::vector<uint8_t> goes = kept.take();
    check(goes.size() < 100, "but the answer");
    kept.open(goes, "a driver");
    check(!kept.is_open() && kept.has_news() && kept.take() == goes, "which the next start knows and writes again");
    kept.open(goes, "a newer driver");
    check(kept.is_open(), "while another driver is asked anew");
}

// Programs that somebody else has translated in the same context
void check_ready() {
    KeptPrograms kept;
    check(!kept.wants_keys() && kept.find_ready(1) == 0, "nobody has made any");
    kept.add_ready(1, 11);
    kept.add_ready(2, 12);
    kept.add_ready(3, 13);
    check(kept.wants_keys() && !kept.is_open() && !kept.has_news(), "they are there, and nothing is kept for the next start because of them");
    check(kept.find_ready(2) == 12 && kept.find_ready(2) == 0 && kept.find_ready(4) == 0, "each belongs to the first who asks for it");
    check(kept.take_ready() == std::vector<uint32_t>{11, 13} && !kept.wants_keys() && kept.find_ready(1) == 0, "the others can be deleted");
}

}  // namespace

int main() {
    check_ready();
    const std::vector<uint8_t> small = some_code(5, 1), large = some_code(100000, 2);
    KeptPrograms kept;
    kept.add(1, 7, {small.data(), small.size()});
    check(!kept.is_open() && !kept.has_news() && kept.find(1).code.size == 0, "nobody has asked it to keep anything");
    kept.open({}, "a driver");
    check(kept.is_open() && !kept.has_news() && kept.find(1).code.size == 0, "the first start finds nothing");
    kept.add(1, 7, {small.data(), small.size()});
    kept.add(2, 8, {large.data(), large.size()});
    check(has(kept, 1, 7, small) && has(kept, 2, 8, large) && kept.has_news() && kept.count() == 2, "what it keeps can be found at once");
    const std::vector<uint8_t> file = kept.take();
    check(!kept.has_news(), "and is new only once");

    KeptPrograms next;
    next.open(file, "a driver");
    check(has(next, 1, 7, small) && has(next, 2, 8, large) && next.find(3).code.size == 0, "the next start finds all of it");
    check_worth(file);
    check(next.has_news() && next.take() == file && !next.has_news(), "and writes it again, because the file is gone when it has been read");
    next.add(3, 7, {small.data(), small.size()});
    check(has(next, 2, 8, large) && has(next, 3, 7, small) && next.has_news() && next.take().size() > file.size(), "and adds to it");
    next.open(file, "another driver");
    check(next.find(1).code.size == 0 && next.find(2).code.size == 0, "another driver begins anew");
    next.open(some_code(300, 5), "a driver");
    check(next.find(1).code.size == 0, "so does somebody who finds something else there");

    std::vector<uint8_t> broken = file;
    broken.back() ^= 1;
    next.open(broken, "a driver");
    check(has(next, 1, 7, small) && next.find(2).code.size == 0, "a program with another byte is no program");
    size_t wrong = 0;
    for (size_t size = 0; size < 200; size++) {
        next.open({file.begin(), file.begin() + static_cast<std::ptrdiff_t>(size)}, "a driver");
        const KeptPrograms::Program found = next.find(1);
        wrong += found.code.size > 0 && !has(next, 1, 7, small);
        wrong += next.find(2).code.size > 0;
        next.add(4, 9, {small.data(), small.size()});
        wrong += !has(next, 4, 9, small);
        const std::vector<uint8_t> mended = next.take();
        next.open(mended, "a driver");
        wrong += !has(next, 4, 9, small);
    }
    check(wrong == 0, "a file whose end is missing has what is before it, and can be gone on with");

    kept.forget();
    check(kept.find(1).code.size == 0 && kept.is_open() && kept.has_news(), "all of it is thrown away when the driver does not want it");
    kept.add(10, 7, {small.data(), small.size()});
    kept.add(10, 7, {small.data(), small.size()});
    check(kept.count() == 1, "the same shader key is not stored twice");
    for (uint64_t key = 100; key < 705; key++) kept.add(key, 7, {small.data(), small.size()});
    const std::vector<uint8_t> crowded = kept.take();
    next.open(crowded, "a driver");
    check(next.count() == 0 && next.is_open() && next.has_news(), "an overgrown cache clears itself cleanly");
    check(KeptPrograms::key_of("ab", "c") != KeptPrograms::key_of("a", "bc") && KeptPrograms::key_of("a", "b") == KeptPrograms::key_of("a", "b"),
          "every pair of texts has a key of its own");
    return result();
}
