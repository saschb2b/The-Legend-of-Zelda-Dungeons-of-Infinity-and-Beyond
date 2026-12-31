// elf2rpl gives the initial thread 64 KiB. Keep SDL and ProcUI on that thread, with room for nested script calls.
#include <coreinit/fiber.h>

#include <cstdint>

int run_wiiu(int count, char** arguments);

int main(int count, char** arguments) {
    alignas(32) static uint8_t stack[2 * 1024 * 1024];
    static const int argc = count;
    static char** const argv = arguments;
    static int result = 1;
    OSSwitchFiber([] { result = run_wiiu(argc, argv); }, stack + sizeof stack);
    return result;
}
