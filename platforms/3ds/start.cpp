// Launch from a single folder on the SD card. There is no downloader or account service here.
#include "app/app.h"
#include "app/pack.h"
#include "script/native_code.h"
#include "system/program.h"
#include "system/real_files.h"

#include <3ds.h>

#include <cstdio>

extern "C" {
// Give the remaining address space to newlib. The display and sound buffers alone use linear memory.
u32 __ctru_linear_heap_size = 6 * 1024 * 1024;
u32 __stacksize__ = 1024 * 1024;
}

namespace {

int explain(const char* reason) {
    gfxInitDefault();
    consoleInit(GFX_TOP, nullptr);
    std::printf("\n   Dungeons of Infinity and Beyond\n\n%s\n\n   Press START to return to the launcher.\n", reason);
    while (aptMainLoop()) {
        hidScanInput();
        if (hidKeysDown() & KEY_START) break;
        gspWaitForVBlank();
    }
    gfxExit();
    return 1;
}

}  // namespace

int main(int, char**) {
    bool newer = false;
    if (R_FAILED(APT_CheckNew3DS(&newer)) || !newer) {
        return explain("   This build needs a New Nintendo 3DS,\n   New 3DS XL or New 2DS XL.");
    }
    if (envGetHeapSize() < 80 * 1024 * 1024) {
        return explain("   The launcher left too little memory.\n   Please close other software and try again.");
    }
    char name[] = "beyond", folder[] = "sdmc:/3ds/beyond", saves[] = "--saves", data[] = "sdmc:/3ds/beyond/savedata";
    if (!beyond::own_pack().size && !beyond::file_size(std::string(folder) + "/beyond.pack")) {
        return explain("   Please copy the entire 3ds folder\n   from the download to your SD card.");
    }
    if (!beyond::file_size(std::string(folder) + "/zeldadoi.port")) {
        return explain("   Please copy your original zeldadoi.port\n   to /3ds/beyond/ on the SD card.\n   Keep the file packed.");
    }
    std::string error;
    if (!beyond::make_folder(data, error)) {
        return explain("   Cannot open /3ds/beyond/savedata/.\n   Check the SD card and its free space.");
    }
    beyond::end_renames(data, true);
    char* args[] = {name, folder, saves, data, nullptr};
    static beyond::App app(&beyond::game_scripts);
    const int code = app.start(4, args);
    if (code == beyond::App::kGoesOn) return beyond::run(app);
    if (code != 0) return explain("   Cannot start the game. Check the files\n   in /3ds/beyond/ and the SD card.");
    return code;
}
