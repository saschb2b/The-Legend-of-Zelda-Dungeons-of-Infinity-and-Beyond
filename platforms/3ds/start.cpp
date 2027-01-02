// Both launchers use one folder on the SD card. Only setup needs Wi-Fi.
#include "app/app.h"
#include "app/pack.h"
#include "prepare.h"
#include "script/native_code.h"
#include "system/program.h"
#include "system/real_files.h"

#include <3ds.h>
#include <SDL.h>

#include <cstring>
#include <memory>

extern "C" {
// The display, sound and sampled texture pages share linear memory. Leave the rest to newlib.
u32 __ctru_linear_heap_size = 10 * 1024 * 1024;
u32 __stacksize__ = 1024 * 1024;
}

namespace {
using namespace beyond::ctr;

// Use SDL's framebuffers from the first picture, including the wait before App opens a window.
// Hand the same display to the game. Starting gfx twice can leave the top LCD white.
struct Notice final : Display {
    std::unique_ptr<Panel> panel = std::make_unique<Panel>();
    Page last = Page::Opening;
    int previous = -1;

    void show(Page page, int percent = 0) override {
        if (page == last && percent == previous) return;
        last = page;
        previous = percent;
        welcome(*panel, welcome_data(), page, percent);
        std::memcpy(gfxGetFramebuffer(GFX_TOP, GFX_LEFT, nullptr, nullptr), welcome_data(), kUpperBytes);
        auto* bottom = reinterpret_cast<uint32_t*>(gfxGetFramebuffer(GFX_BOTTOM, GFX_LEFT, nullptr, nullptr));
        rotate(bottom, panel->data(), kBottom, kBottom);
        gfxFlushBuffers();
        gfxSwapBuffers();
        gspWaitForVBlank();
    }

    bool running() override {
        if (!aptMainLoop()) return false;
        if (last == Page::Connecting || last == Page::Mirror) show(last, static_cast<int>((osGetTime() / 250) % 8));
        hidScanInput();
        return (hidKeysDown() & (KEY_B | KEY_START)) == 0;
    }

    bool retry(Page reason) override {
        show(reason);
        const bool again = reason == Page::Offline || reason == Page::Clock || reason == Page::WrongZip;
        while (aptMainLoop()) {
            hidScanInput();
            const auto pressed = hidKeysDown();
            if (pressed & (KEY_START | KEY_B)) break;
            if (again && (pressed & KEY_A)) return true;
            gspWaitForVBlank();
        }
        return false;
    }

    int stop(Page reason) {
        retry(reason);
        return 1;
    }
};

// App::start reads the scripts and the pictures synchronously. Until it returns, only this
// thread presents the lower LCD. A static picture is fine if a launcher declines the thread.
struct Waiting {
    LightEvent done;
    Notice& screen;

    static void glow(void* data) {
        auto& self = *static_cast<Waiting*>(data);
        while (LightEvent_WaitTimeout(&self.done, 250000000)) {
            if (!aptIsActive()) continue;
            welcome(*self.screen.panel, welcome_data(), Page::Opening, static_cast<int>((osGetTime() / 250) % 8));
            auto* bottom = reinterpret_cast<uint32_t*>(gfxGetFramebuffer(GFX_BOTTOM, GFX_LEFT, nullptr, nullptr));
            rotate(bottom, self.screen.panel->data(), kBottom, kBottom);
            GSPGPU_FlushDataCache(bottom, sizeof(Panel));
            gfxScreenSwapBuffers(GFX_BOTTOM, false);
        }
    }

    int open(beyond::App& app, char** args) {
        cover = Cover::Reading;
        LightEvent_Init(&done, RESET_STICKY);
        Thread worker = threadCreate(glow, this, 16 * 1024, 0x30, 0, false);
        const int code = app.start(5, args);
        if (worker) {
            LightEvent_Signal(&done);
            threadJoin(worker, UINT64_MAX);
            threadFree(worker);
        }
        cover = Cover::Waiting;
        return code;
    }
};

int start() {
    char name[] = "beyond", folder[] = "sdmc:/3ds/beyond", saves[] = "--saves", data[] = "sdmc:/3ds/beyond/savedata";
    // The full title already stands on the upper LCD. Take the same short entrance as first setup on PC.
    char shown[] = "--title-stood";
    char* args[] = {name, folder, saves, data, shown, nullptr};
    static beyond::App app(&beyond::game_scripts);
    int code;
    {
        Notice screen;
        bool newer = false;
        if (R_FAILED(APT_CheckNew3DS(&newer)) || !newer) return screen.stop(Page::Model);
        if (envGetHeapSize() < 80 * 1024 * 1024) return screen.stop(Page::Memory);
        screen.show(Page::Opening);
        if (!beyond::own_pack().size && !beyond::file_size(std::string(folder) + "/beyond.pack")) {
            return screen.stop(Page::MissingPack);
        }
        if (!prepare(folder, screen)) return 1;
        std::string error;
        if (!beyond::make_folder(data, error)) return screen.stop(Page::Card);
        beyond::end_renames(data, true);
        screen.show(Page::Opening);
        Waiting waiting{{}, screen};
        code = waiting.open(app, args);
    }
    if (code == beyond::App::kGoesOn) return beyond::run(app);
    if (code != 0 && SDL_WasInit(SDL_INIT_VIDEO)) Notice{}.retry(Page::CannotStart);
    return code;
}

}  // namespace

int main(int, char**) {
    if (SDL_InitSubSystem(SDL_INIT_VIDEO) != 0) return 1;
    gfxSet3D(false);
    const int result = start();
    SDL_Quit();
    return result;
}
