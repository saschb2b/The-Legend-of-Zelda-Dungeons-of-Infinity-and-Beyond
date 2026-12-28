// Surfaces: making them, drawing on them and drawing them. docs/PICTURE.md, "Surfaces".
#include <algorithm>

#include "library/draw.h"
#include "library/library.h"
#include "script/convert.h"

namespace beyond {

namespace {

bool is_surface(Call& call, int i) {
    const int surface = call.whole(i);
    return graphics(call).is_surface(surface) && (surface == call.engine().picture.application_surface() || call.engine().surfaces.count(surface));
}

// The part of a surface that lies between these places. Without pixels if nothing does.
Area part_of(const Graphics& graphics, int surface, int64_t x, int64_t y, int64_t width, int64_t height) {
    const int64_t left = std::max<int64_t>(x, 0), right = std::min<int64_t>(x + width, graphics.width(surface));
    const int64_t top = std::max<int64_t>(y, 0), bottom = std::min<int64_t>(y + height, graphics.height(surface));
    if (left >= right || top >= bottom) return {};
    return {static_cast<int>(left), static_cast<int>(top), static_cast<int>(right - left), static_cast<int>(bottom - top)};
}

// --- Making them -----------------------------------------------------------------------------------------------------

Value surface_create(Call& call) {
    const int width = call.whole(0), height = call.whole(1);
    if (width < 1 || height < 1) return call.fail("a surface cannot have %d x %d pixels", width, height);
    const int surface = graphics(call).add_surface(width, height);
    graphics(call).set_fate(surface, Graphics::Fate::kGone);
    call.engine().surfaces.insert(surface);
    return surface;
}

Value surface_exists(Call& call) { return is_surface(call, 0) ? 1 : 0; }

Value surface_free(Call& call) {
    if (is_surface(call, 0)) {
        graphics(call).remove_texture(call.whole(0));
        call.engine().surfaces.erase(call.whole(0));
    }
    return {};
}

Value surface_get_width(Call& call) { return is_surface(call, 0) ? graphics(call).width(call.whole(0)) : 0; }
Value surface_get_height(Call& call) { return is_surface(call, 0) ? graphics(call).height(call.whole(0)) : 0; }

Value surface_resize(Call& call) {
    const int width = call.whole(1), height = call.whole(2);
    if (width < 1 || height < 1) return call.fail("a surface cannot have %d x %d pixels", width, height);
    graphics(call).resize_surface(call.whole(0), width, height);
    return {};
}

// --- Drawing on them -------------------------------------------------------------------------------------------------

// Going on without it would draw on the wrong surface and mix up the targets with the next surface_reset_target.
Value surface_set_target(Call& call) {
    if (!graphics(call).set_target(call.whole(0))) return call.fail("there is no surface %d", call.whole(0));
    return true;
}
Value surface_reset_target(Call& call) { return graphics(call).reset_target(); }

// -1 stands for the window.
Value surface_get_target(Call& call) { return graphics(call).target() > 0 ? graphics(call).target() : -1; }

// --- Their pixels ----------------------------------------------------------------------------------------------------

// One of the finished picture keeps the light in it that is brighter than white.
Value surface_copy(Call& call) {
    Graphics& chip = graphics(call);
    const int target = call.whole(0), x = call.whole(1), y = call.whole(2), source = call.whole(3);
    const Area all{0, 0, chip.width(source), chip.height(source)};
    const bool is_whole = x == 0 && y == 0 && chip.width(target) == all.width && chip.height(target) == all.height;
    if (is_whole && chip.is_bright(source)) chip.set_bright(target, true);
    chip.copy(target, x, y, source, all);
    return {};
}

Value surface_copy_part(Call& call) {
    const int source = call.whole(3), x = call.whole(4), y = call.whole(5);
    const Area part = part_of(graphics(call), source, x, y, call.whole(6), call.whole(7));
    if (part.width > 0) graphics(call).copy(call.whole(0), cut_to_int32(call.real(1) + part.x - x), cut_to_int32(call.real(2) + part.y - y), source, part);
    return {};
}

// Reading waits for the graphics processor. The game never does it, only tests.
Value surface_getpixel(Call& call) {
    const Area pixel = part_of(graphics(call), call.whole(0), call.whole(1), call.whole(2), 1, 1);
    if (!is_surface(call, 0) || pixel.width == 0) return 0;
    uint8_t rgba[4];
    graphics(call).read(call.whole(0), pixel, rgba);
    return rgba[0] | rgba[1] << 8 | rgba[2] << 16;
}

Value buffer_get_surface(Call& call) {
    Buffer* buffer = find_buffer(call, 0);
    if (!buffer) return {};
    if (!is_surface(call, 1)) return call.fail("there is no surface %d", call.whole(1));
    const int surface = call.whole(1), width = graphics(call).width(surface), height = graphics(call).height(surface);
    std::vector<uint8_t> rgba(static_cast<size_t>(width) * static_cast<size_t>(height) * 4);
    graphics(call).read(surface, {0, 0, width, height}, rgba.data());
    buffer->put(static_cast<size_t>(std::max(call.whole(2), 0)), {rgba.data(), rgba.size()});
    return {};
}

Value surface_save_part(Call& call) {
    const Area part = part_of(graphics(call), call.whole(0), call.whole(2), call.whole(3), call.whole(4), call.whole(5));
    if (!is_surface(call, 0) || part.width == 0) return {};
    Pixels pixels{part.width, part.height, std::vector<uint8_t>(static_cast<size_t>(part.width) * static_cast<size_t>(part.height) * 4)};
    graphics(call).read(call.whole(0), part, pixels.rgba.data());
    const std::vector<uint8_t> file = write_png(pixels);
    std::string error;
    if (!call.engine().files.write(call.text(1), {file.data(), file.size()}, error)) return call.fail("%s", error.c_str());
    return {};
}

// --- Drawing them ----------------------------------------------------------------------------------------------------

Value draw_surface(Call& call) {
    drawing(call).surface(call.whole(0), call.real(1), call.real(2));
    return {};
}
Value draw_surface_ext(Call& call) {
    drawing(call).surface_ext(call.whole(0), call.real(1), call.real(2), call.real(3), call.real(4), call.real(5), colour(call, 6), call.real(7));
    return {};
}
Value draw_surface_part(Call& call) {
    drawing(call).surface_part(call.whole(0), call.real(1), call.real(2), call.real(3), call.real(4), call.real(5), call.real(6));
    return {};
}
Value draw_surface_part_ext(Call& call) {
    drawing(call).surface_part_ext(call.whole(0), call.real(1), call.real(2), call.real(3), call.real(4), call.real(5), call.real(6),
                                   call.real(7), call.real(8), colour(call, 9), call.real(10));
    return {};
}
Value draw_surface_stretched(Call& call) {
    drawing(call).surface_stretched(call.whole(0), call.real(1), call.real(2), call.real(3), call.real(4));
    return {};
}
Value draw_surface_stretched_ext(Call& call) {
    drawing(call).surface_stretched_ext(call.whole(0), call.real(1), call.real(2), call.real(3), call.real(4), colour(call, 5), call.real(6));
    return {};
}

const Function surface_functions[] = {
    {"surface_create", 2, 2, surface_create},
    {"surface_exists", 1, 1, surface_exists},
    {"surface_free", 1, 1, surface_free},
    {"surface_get_width", 1, 1, surface_get_width},
    {"surface_get_height", 1, 1, surface_get_height},
    {"surface_resize", 3, 3, surface_resize},
    {"surface_set_target", 1, 1, surface_set_target},
    {"surface_reset_target", 0, 0, surface_reset_target},
    {"surface_get_target", 0, 0, surface_get_target},
    {"surface_copy", 4, 4, surface_copy},
    {"surface_copy_part", 8, 8, surface_copy_part},
    {"surface_getpixel", 3, 3, surface_getpixel},
    {"surface_save_part", 6, 6, surface_save_part},
    {"buffer_get_surface", 3, 3, buffer_get_surface},
    {"draw_surface", 3, 3, draw_surface},
    {"draw_surface_ext", 8, 8, draw_surface_ext},
    {"draw_surface_part", 7, 7, draw_surface_part},
    {"draw_surface_part_ext", 11, 11, draw_surface_part_ext},
    {"draw_surface_stretched", 5, 5, draw_surface_stretched},
    {"draw_surface_stretched_ext", 7, 7, draw_surface_stretched_ext},
};

}  // namespace

void add_surface_functions(Scripts& scripts) { scripts.add(surface_functions); }

}  // namespace beyond
