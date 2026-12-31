// These are bytes from files, so the answers are the same on PowerPC and a PC.
#include "core/zip.h"
#include "tests/files.h"

using namespace beyond;

int main() {
    Failures failures;
    const uint8_t bytes[] = {99, 0x78, 0x56, 0x34, 0x12, 0, 0, 0xc0, 0xbf, 0, 0, 0, 0, 0, 0, 0x04, 0x40};
    const Bytes data{bytes, sizeof bytes};
    failures.check(data.u16(1) == 0x5678 && data.i16(7) == -16448 && data.u32(1) == 0x12345678, "unaligned words");
    failures.check(data.f32(5) == -1.5f && data.f64(9) == 2.5 && data.i64(9) == 0x4004000000000000, "unaligned reals");
    failures.check(!data.u16(16) && !data.f64(10) && !data.u32(SIZE_MAX), "past the end");
    uint8_t written[sizeof bytes] = {99};
    write_little(written + 1, uint32_t{0x12345678});
    write_little(written + 5, -1.5f);
    write_little(written + 9, 2.5);
    failures.check(!memcmp(bytes, written, sizeof bytes), "bytes in saved buffers");
    const auto packed = zip(data);
    std::vector<uint8_t> again;
    failures.check(unzip(view(packed), again, sizeof bytes) && !memcmp(bytes, again.data(), sizeof bytes), "compressed buffer");
    printf("Little-endian files on a %s-endian machine: %d wrong\n", kLittleEndian ? "little" : "big", failures.count);
    return failures.count != 0;
}
