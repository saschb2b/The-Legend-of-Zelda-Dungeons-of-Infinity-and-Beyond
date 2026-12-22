// Preloaded into the Linux runner: attach a controller with the vendor and
// product ID from PAD_ID, as SDL reports a real one over USB or Bluetooth.
#define _GNU_SOURCE
#include <SDL.h>
#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>

int SDL_Init(Uint32 flags) {
    int (*init)(Uint32) = (int (*)(Uint32))dlsym(RTLD_NEXT, "SDL_Init");
    int result = init(flags);
    unsigned vendor = 0, product = 0;
    sscanf(getenv("PAD_ID"), "%x:%x", &vendor, &product);
    SDL_VirtualJoystickDesc pad = {
        .version = SDL_VIRTUAL_JOYSTICK_DESC_VERSION,
        .type = SDL_JOYSTICK_TYPE_GAMECONTROLLER,
        .naxes = SDL_CONTROLLER_AXIS_MAX,
        .nbuttons = SDL_CONTROLLER_BUTTON_MAX,
        .vendor_id = vendor,
        .product_id = product,
        .name = "Test controller",
    };
    if (SDL_JoystickAttachVirtualEx(&pad) < 0) {
        fprintf(stderr, "No virtual controller: %s\n", SDL_GetError());
        exit(1);
    }
    return result;
}
