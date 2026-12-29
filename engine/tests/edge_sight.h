// What the camera actually sees behind a bare edge. Draw the same labels as scene.py --kinds.
#pragma once

#include <cmath>

#include "tests/empty_edges.h"
#include "tests/library_engine.h"
#include "view/kinds.h"

namespace beyond::edges {

inline char label(const uint8_t* pixel) {
    constexpr char names[] = "ogwtdbplfaeis";  // in PixelKind order
    static_assert(sizeof names == PixelKind::kKinds + 1);
    for (int i = 0; i < PixelKind::kKinds; i++) {
        const auto& c = kPixelKinds[i];
        if (std::abs(c.red - pixel[0]) <= 1 && std::abs(c.green - pixel[1]) <= 1 && std::abs(c.blue - pixel[2]) <= 1) return names[i];
    }
    return '?';
}

// The two stretches must coincide. Grass shares its label with bushes and trees, so keep that count separately.
inline int common(const std::string& above, const std::string& behind, bool plants) {
    int most = 0, run = 0;
    for (size_t i = 0; i + 8 <= above.size() && i + 8 <= behind.size(); i += 8) {
        const auto ground = [plants](char c) { return c == 'g' || (plants && c == 'p'); };
        bool bare = true;
        for (size_t j = i; bare && j < i + 8; j++) bare = ground(above[j]) && ground(behind[j]);
        run = bare ? run + 1 : 0;
        most = std::max(most, run);
    }
    return most;
}

inline void sight_examples() {
    const std::string ground(16 * 8, 'g');
    check_same(common(ground, ground, false), 16, "both cameras see bare ground");
    std::string other = ground;
    other[8 * 8 + 7] = 'l';
    check_same(common(ground, other, true), 8, "water at the far edge breaks a run");
    other[8 * 8 + 7] = 'p';
    check_same(common(other, ground, false), 8, "a plant needs a closer look");
    check_same(common(other, ground, true), 16, "grass may be bare ground");
}

// Read the floor at each pixel centre, in strips short enough to stay inside the picture.
inline void look(TestEngine& tour, const RoomModel& room, const std::vector<Strip>& strips, int width, int height) {
    auto& engine = *tour.engine;
    auto& globals = engine.scripts.globals();
    Camera* const view = engine.world.cameras.find(engine.world.room.views[1].camera);
    check(view != nullptr, "a camera for the room");
    if (!view) return;
    Camera& camera = *view;
    const Camera saved = camera;
    const auto random = engine.random;
    const int floor = room.floor, index = room.index;
    const double left = room.left, top = room.top;
    std::vector<uint8_t> pixels(static_cast<size_t>(width * height) * 4);
    const char* names[] = {"NovaThird", "NovaThirdAtX", "NovaThirdAtY", "NovaThirdTurn", "NovaThirdHigh", "NovaThirdDown", "NovaThirdThrough", "NovaThirdView", "NovaThirdAway"};
    std::vector<Value> before;
    for (const char* name : names) before.push_back(globals.get(name));
    std::vector<std::string> above(strips.size());
    engine.hd_view.show_kinds(true);
    for (const bool behind : {false, true}) {
        globals.set("NovaThird", behind ? 1 : 0);
        for (size_t part = 0; part < strips.size(); part++) {
            const Strip& s = strips[part];
            std::string read;
            constexpr int kPart = 56;
            for (int offset = 0; offset < s.length; offset += kPart) {
                const int count = std::min(kPart, s.length - offset);
                const double centre = offset + (count - 1) * 0.5;
                const double x = s.x + centre * std::abs(s.dy), y = s.y + centre * std::abs(s.dx);
                camera.x = static_cast<float>(x - camera.width / 2);
                camera.y = static_cast<float>(y - camera.height / 2);
                if (behind) {
                    globals.set("NovaThirdAtX", x - s.dx * 12);
                    globals.set("NovaThirdAtY", y - s.dy * 12);
                    globals.set("NovaThirdTurn", s.dx ? (s.dx > 0 ? 90 : 270) : (s.dy > 0 ? 180 : 0));
                    globals.set("NovaThirdHigh", 10);
                    globals.set("NovaThirdView", 72);
                    globals.set("NovaThirdAway", 106);
                    globals.set("NovaThirdDown", 30);
                    globals.set("NovaThirdThrough", 1);
                }
                engine.picture.draw(tour.clock.microseconds());
                tour.drawing.graphics.read(0, {0, 0, width, height}, pixels.data());
                const auto& lens = engine.hd_view.parts().scene.camera;
                check(lens.is_around() == behind, "right camera for the edge");
                for (int i = offset; i < offset + count; i++) {
                    for (double d = 0.5; d < 8; d++) {
                        const double u = s.x + i * std::abs(s.dy) + d * s.dx, v = s.y + i * std::abs(s.dx) + d * s.dy;
                        const auto point = lens.project(u, v, s.level ? 0 : kLowerFloor);
                        const int col = static_cast<int>(std::floor((point.x - lens.sides().left) * width / lens.own_width()));
                        const int row = static_cast<int>(std::floor(lens.own_row(point) * height));
                        if (col < 0 || col >= width || row < 0 || row >= height || point.size <= 0) read += '-';
                        else read += label(&pixels[static_cast<size_t>(row * width + col) * 4]);
                    }
                }
            }
            check(read.find('-') == std::string::npos, "the whole strip is in the picture");
            std::printf("sight %d %d %d %.1f %.1f %d %d %d %s %s\n", floor, index, s.level, s.x - left, s.y - top, s.dx, s.dy, s.length,
                        behind ? "behind" : "above", read.c_str());
            if (!behind) above[part] = read;
            else std::printf("both %d %d %zu %d %d\n", floor, index, part, common(above[part], read, false), common(above[part], read, true));
        }
    }
    engine.hd_view.show_kinds(false);
    for (size_t i = 0; i < before.size(); i++) globals.set(names[i], before[i]);
    engine.random = random;
    camera = saved;
}

}  // namespace beyond::edges
