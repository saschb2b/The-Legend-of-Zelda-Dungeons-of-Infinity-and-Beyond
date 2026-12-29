// A knock may contain a name. Only a game packet can hold more.
#include "net/home_packet.h"
#include "net/nearby.h"
#include "tests/fuzz/input.h"

namespace beyond {

void fuzz_home(Bytes file) {
    using namespace home;
    if (nearby(file, true) || nearby(file, false)) must(file.size > sizeof kQuestion, "service answer");
    const uint8_t things[] = {2, 4, 8, 11};
    if (!valid(file, things)) return;
    must(file.size >= kHeader && file.size <= kHeader + kMost, "size of a home packet");
    const auto kind = file.u8(5);
    must(kind <= kLeft, "known kind");
    if (kind <= kYes) {
        must(file.size > kHeader && file.size <= kHeader + kName, "length of the name");
        for (size_t i = kHeader; i < file.size; ++i) must(file.u8(i) >= 32 && file.u8(i) < 127, "printable name");
    } else must(kind == kGame ? file.size > kHeader : file.size == kHeader, "only a game packet carries data");
}

}  // namespace beyond
