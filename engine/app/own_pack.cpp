// Puts the file that BEYOND_PACK names into the program. The assembler copies it, because a compiler would need minutes and gigabytes
// for as many numbers.
#include "app/pack.h"

namespace beyond {

#if defined(BEYOND_PACK)

#define TEXT_OF(word) #word
#define TEXT(word) TEXT_OF(word)
#define NAME(name) TEXT(__USER_LABEL_PREFIX__) name  // some systems put a _ before the names of C
#if defined(__APPLE__)
#define CONSTANTS ".const_data"
#elif defined(_WIN32)
#define CONSTANTS ".section .rdata,\"dr\""
#else
#define CONSTANTS ".section .rodata"
#endif

__asm__(CONSTANTS "\n"
        ".balign 16\n"
        ".globl " NAME("beyond_pack") "\n"
        NAME("beyond_pack") ":\n"
        ".incbin \"" BEYOND_PACK "\"\n"
        "beyond_pack_end:\n"
        ".balign 4\n"
        ".globl " NAME("beyond_pack_size") "\n"
        NAME("beyond_pack_size") ":\n"
        ".long beyond_pack_end - " NAME("beyond_pack") "\n"
        ".text\n");
extern "C" const uint8_t beyond_pack[];
extern "C" const uint32_t beyond_pack_size;

Bytes own_pack() { return {beyond_pack, beyond_pack_size}; }

#else

Bytes own_pack() { return {}; }

#endif

}  // namespace beyond
