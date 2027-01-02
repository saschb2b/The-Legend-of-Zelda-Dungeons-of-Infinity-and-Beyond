// Launch from a single folder on the SD card. There is no downloader or account service here.
#include "app/app.h"
#include "app/pack.h"
#include "app/setup.h"
#include "script/native_code.h"
#include "system/program.h"
#include "system/real_files.h"

#include <3ds.h>
#include <sys/iosupport.h>

#include <algorithm>
#include <cstdio>
#include <vector>

extern "C" {
// Give the remaining address space to newlib. The display and sound buffers alone use linear memory.
u32 __ctru_linear_heap_size = 6 * 1024 * 1024;
u32 __stacksize__ = 1024 * 1024;
}

namespace {

// SDL takes over both screens after setup. Leave no console output pointing into its framebuffers.
struct Notice {
    const devoptab_t* out = devoptab_list[STD_OUT];
    const devoptab_t* err = devoptab_list[STD_ERR];

    Notice() {
        gfxInitDefault();
        consoleInit(GFX_TOP, nullptr);
    }

    ~Notice() {
        consoleClear();
        gfxFlushBuffers();
        gspWaitForVBlank();
        devoptab_list[STD_OUT] = out;
        devoptab_list[STD_ERR] = err;
        gfxExit();
    }

    int explain(const char* reason) {
        consoleClear();
        std::printf("\n   Dungeons of Infinity and Beyond\n\n%s\n\n   Press START to return to the launcher.\n", reason);
        while (aptMainLoop()) {
            hidScanInput();
            if (hidKeysDown() & KEY_START) break;
            gspWaitForVBlank();
        }
        return 1;
    }
};

// Give HOME and sleep a turn between chunks, even on a slow card.
int prepare(const std::string& folder) {
    if (beyond::file_size(folder + "/zeldadoi.port")) return 0;
    Notice screen;
    beyond::FileReader zip;
    if (!zip.open(folder + "/zeldadoi.zip")) {
        return screen.explain("   Copy PortMaster's zeldadoi.zip to\n   /3ds/beyond/ on your SD card.\n   Leave the ZIP unopened.");
    }
    beyond::Setup setup;
    std::string error;
    bool good = setup.start(folder, error);
    if (good) {
        std::printf("\n   Dungeons of Infinity and Beyond\n\n   Preparing the game from zeldadoi.zip\n"
                    "   Keep the SD card in until setup ends.\n\n");
        std::vector<uint8_t> piece(128 * 1024);
        while (good && setup.received() < zip.size()) {
            if (!aptMainLoop()) return 1;
            const size_t count = static_cast<size_t>(std::min<uint64_t>(piece.size(), zip.size() - setup.received()));
            std::printf("\r   Reading the ZIP   %3u%%", static_cast<unsigned>(setup.received() * 100 / zip.size()));
            good = zip.read(setup.received(), piece.data(), count) && setup.put({piece.data(), count}, error);
        }
        if (good && setup.finish(error)) return 0;
    }
    if (setup.cannot_write()) {
        return screen.explain("   Could not save the game data.\n   Check the SD card and its free space.");
    }
    return screen.explain("   Could not open this ZIP.\n   Copy PortMaster's full zeldadoi.zip to\n   /3ds/beyond/ and try again.");
}

}  // namespace

int main(int, char**) {
    bool newer = false;
    if (R_FAILED(APT_CheckNew3DS(&newer)) || !newer) {
        return Notice{}.explain("   This build needs a New Nintendo 3DS,\n   New 3DS XL or New 2DS XL.");
    }
    if (envGetHeapSize() < 80 * 1024 * 1024) {
        return Notice{}.explain("   The launcher left too little memory.\n   Please close other software and try again.");
    }
    char name[] = "beyond", folder[] = "sdmc:/3ds/beyond", saves[] = "--saves", data[] = "sdmc:/3ds/beyond/savedata";
    if (!beyond::own_pack().size && !beyond::file_size(std::string(folder) + "/beyond.pack")) {
        return Notice{}.explain("   Please copy the entire 3ds folder\n   from the download to your SD card.");
    }
    if (prepare(folder) != 0) return 1;
    std::string error;
    if (!beyond::make_folder(data, error)) {
        return Notice{}.explain("   Cannot open /3ds/beyond/savedata/.\n   Check the SD card and its free space.");
    }
    beyond::end_renames(data, true);
    char* args[] = {name, folder, saves, data, nullptr};
    static beyond::App app(&beyond::game_scripts);
    const int code = app.start(4, args);
    if (code == beyond::App::kGoesOn) return beyond::run(app);
    if (code != 0) return Notice{}.explain("   Cannot start the game. Check the files\n   in /3ds/beyond/ and the SD card.");
    return code;
}
