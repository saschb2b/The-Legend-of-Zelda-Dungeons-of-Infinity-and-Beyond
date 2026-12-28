// What a picture leaves out of a model (ModelPieces, TiltedCamera::may_show): only what it does not show, wherever the camera is.
#include <algorithm>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "system_checks.h"
#include "view/camera.h"
#include "view/hall.h"
#include "view/model_pieces.h"
#include "view/solids.h"
#include "view/upper_storey.h"
#include "view_test_storeys.h"

using namespace beyond;

namespace {

constexpr int kWorth = 64;
using Drawn = std::vector<bool>;
using Place = std::function<TiltedCamera::Way(const Corner& corner, const TiltedCamera& camera)>;  // where the shader has a corner

int count(const Drawn& drawn) { return static_cast<int>(std::count(drawn.begin(), drawn.end(), true)); }
TiltedCamera::Way where_it_is(const Corner& corner, const TiltedCamera&) { return {corner.x, corner.y, corner.z}; }

Drawn draw(const ModelPieces& pieces, size_t quads, const TiltedCamera& camera, int& calls) {
    Drawn drawn(quads);
    int last = 0;
    bool is_in_order = true;
    pieces.each_shown(camera, 0, static_cast<int>(quads), kWorth, [&](int from, int to) {
        is_in_order = is_in_order && from >= last && to > from && to <= static_cast<int>(quads);
        std::fill(drawn.begin() + from, drawn.begin() + to, true);
        last = to, calls++;
    });
    check(is_in_order, "what is far away still comes first, and nothing comes twice");
    return drawn;
}

// A face is there if one of its corners is, or if it goes from one side of the picture to the other.
int count_missing(const std::vector<Corner>& corners, const TiltedCamera& camera, const Drawn& drawn, const Place& place) {
    int missing = 0;
    for (size_t face = 0; face < drawn.size(); face++) {
        double left = 1e9, right = -1e9, top = 1e9, bottom = -1e9;
        for (size_t i = face * 4; i < face * 4 + 4; i++) {
            const TiltedCamera::Way way = place(corners[i], camera);
            const TiltedCamera::Point at = camera.project(static_cast<double>(way.x), static_cast<double>(way.y), static_cast<double>(way.z));
            left = std::min(left, at.x), right = std::max(right, at.x), top = std::min(top, at.y), bottom = std::max(bottom, at.y);
        }
        missing += !drawn[face] && right > 0 && left < camera.width() && bottom > 0 && top < camera.height();
    }
    return missing;
}

// Goes with the camera all over a hall of 256 x 256 pixels and beyond it, also with a wide window and close to somebody.
void check_a_model(const std::string& name, const std::vector<Corner>& corners, size_t quads, const ModelPieces& pieces, int most_calls, const Place& place = where_it_is) {
    int most = 0;
    for (const TiltedCamera::Sides& sides : {TiltedCamera::Sides{}, TiltedCamera::Sides{60, 0, 60, 0}}) {
        for (const double x : {-300.0, -120.0, 0.0, 120.0}) {
            for (const double y : {-100.0, 0.0, 16.0, 200.0, 700.0}) {
                for (const double near : {1.0, 1.4}) {
                    TiltedCamera camera;
                    camera.show_beside(sides);
                    camera.aim(1);
                    camera.look_at(x, y);
                    camera.come_near({100, 80, 1}, near);
                    int calls = 0;
                    const Drawn drawn = draw(pieces, quads, camera, calls);
                    check(count_missing(corners, camera, drawn, place) == 0, name + "all that the picture shows is there");
                    most = std::max(most, calls);
                    if (y > 600) check(count(drawn) == 0, name + "far away from it nothing is");
                }
            }
        }
    }
    if (most > most_calls) std::printf("%sup to %d calls for %d faces\n", name.c_str(), most, static_cast<int>(quads));
    check(most <= most_calls, name + "it does not need many calls");
}

void check_a_storey(int floor, const Hall& hall, const BuiltHall& built) {
    const UpperStorey storey = build_upper_storey(StoreySite(*built.relief.walls, {}, floor == 10 ? 9 : 0), hall);
    check_a_model("the storey of floor " + std::to_string(floor) + ": ", storey.corners, static_cast<size_t>(storey.quads), storey.pieces, 24);
}

void check_the_walls(const BuiltHall& built) {
    ModelPieces pieces;
    const std::vector<Corner>& corners = built.relief.corners;
    pieces.measure(corners, corners.size() / 4);
    check_a_model("walls and floors: ", corners, corners.size() / 4, pieces, 40);
}

void check_the_archways(const BuiltHall& built) {
    StoreySite site(*built.relief.walls, {}, 8);
    site.fine = false;
    const UpperStorey hall = build_upper_storey(site, *Hall::of(9, false, false));
    ModelPieces pieces;
    pieces.measure(hall.corners, static_cast<size_t>(hall.quads));
    check_a_model("arches: ", hall.corners, static_cast<size_t>(hall.quads), pieces, 40);
}

// Cards of all heights, which the shader leans back (Look::put_lean), and what sways in the wind and turns with it
void check_the_scenery() {
    constexpr uint32_t kCardOf = static_cast<uint32_t>(Matter::kLeaves) | kIsCard;
    std::vector<Corner> corners;
    for (int i = 0; i < 900; i++) {
        const float x = static_cast<float>(i * 37 % 256), y = static_cast<float>(i / 4), z = static_cast<float>(i % 3 * 12), high = static_cast<float>(i * 13 % 120);
        for (const float up : {0.0f, high}) {
            for (const float aside : {-6.0f, 6.0f}) corners.push_back({x + aside, y, z, (kCardOf | (i % 5 ? 0 : kSways)) << 24 | static_cast<uint32_t>(up) << 16, 0, i % 50 ? 0 : 140000.0f});
        }
    }
    ModelPieces pieces;
    pieces.measure_scenery(corners);
    for (const float moved : {-1.0f, 0.0f, 1.0f}) {
        check_a_model("scenery: ", corners, corners.size() / 4, pieces, 24, [&](const Corner& corner, const TiltedCamera& camera) {
            const TiltedCamera::Way lean = camera.lean();
            const float rise = static_cast<float>(corner.colour >> 16 & 255), wind = corner.v > 0 ? 24 : corner.colour >> 24 & kSways ? 12 : 0;
            return TiltedCamera::Way{corner.x + lean.x * rise + moved * wind, corner.y + lean.y * rise, corner.z + lean.z * rise};
        });
    }
}

void check_the_boxes() {
    TiltedCamera camera;
    camera.aim(1);
    camera.look_at(0, 0);
    const auto shows = [&](float x, float y, float z, float half) { return camera.may_show({x - half, y - half, z - half}, {x + half, y + half, z + half}); };
    check(shows(128, 112, 0, 1) && shows(128, 112, 0, 5000), "the middle of the picture shows what is there, however large it is");
    check(!shows(-100, 112, 0, 20) && !shows(360, 112, 0, 20) && !shows(128, 330, 0, 20) && !shows(128, -200, 0, 20), "what lies beside it, below it and above it is not in it");
    check(shows(-100, 112, 0, 110) && !shows(128, -10, 200, 20), "what reaches into it is, and what rises out of it is not");
}

}  // namespace

int main() {
    check_the_boxes();
    check_the_scenery();
    const BuiltHall whole(make_hall(0, false)), cut(make_corner_hall(true));
    for (const BuiltHall* const built : {&whole, &cut}) {
        check_the_walls(*built);
        check_the_archways(*built);
    }
    for (int floor = 0; floor < 14; floor++) {
        const Hall* const hall = Hall::of(floor, false, false);
        if (!hall) continue;
        for (const BuiltHall* const built : {&whole, &cut}) check_a_storey(floor, *hall, *built);
    }
    return result();
}
