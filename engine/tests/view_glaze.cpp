// What a pot mirrors (view/glaze.h): on its outside, on the side towards the light, and it wanders there without a jump.
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "system_checks.h"
#include "view/glaze.h"
#include "view/thing_shapes.h"

using namespace beyond;

namespace {

constexpr double kFar = 1e9;
const Vector kEye{0, kTowardsY, kTowardsZ};

Glaze::Light lamp_at(const Vector& way) { return {unit(way), {1, 0.8f, 0.5f}, 1, false, true}; }

ShapeFaces pot() {
    SolidPlace place;
    place.rows = 16;
    ShapeFaces faces;
    add_shape(ThingShape::kPot, place, kFineShapes, faces, 0);
    return faces;
}

// So close together that whatever lies on the pot is next to one of them
std::vector<Vector> places_on(const ShapeFaces& faces) {
    constexpr int kFine = 6;
    std::vector<Vector> all;
    for (const std::vector<Corner>* const list : {&faces.seen, &faces.behind}) {
        for (size_t i = 0; i + 3 < list->size(); i += 4) {
            const auto point = [&](size_t k) { const Corner& corner = (*list)[i + k]; return Vector{static_cast<double>(corner.x), static_cast<double>(corner.y), static_cast<double>(corner.z)}; };
            for (int k = 0; k < (kFine + 1) * (kFine + 1); k++) {
                const double a = static_cast<double>(k % (kFine + 1)) / kFine, b = static_cast<double>(k / (kFine + 1)) / kFine;
                all.push_back((point(0) * (1 - a) + point(1) * a) * (1 - b) + (point(2) * (1 - a) + point(3) * a) * b);
            }
        }
    }
    return all;
}

double far_from(const std::vector<Vector>& places, const Vector& at) {
    double nearest = kFar;
    for (const Vector& place : places) nearest = std::min(nearest, length(place - at));
    return nearest;
}

void test_places() {
    const std::vector<Vector> all = places_on(pot());
    int seen = 0;
    for (int number = 0; number < 5 * 24 * 7; number++) {
        const double around = number % 24 * 2 * 3.14159265358979 / 24, high = -0.4 + 0.3 * (number / 24 % 5), lean = 0.35 * (number / 120);
        const Turn turn = turn_around(unit(Vector{std::cos(1.7 * lean), std::sin(1.7 * lean), 0}), lean);
        const Vector to{std::sin(around), std::cos(around), high};
        for (const Glaze::Part part : {Glaze::kShoulder, Glaze::kMouth}) {
            const Glaze::Spot spot = Glaze::spot_on(part, turn, kEye, lamp_at(to));
            const std::string who = "light " + std::to_string(number) + (part == Glaze::kMouth ? " on the rim: " : " on the shoulder: ");
            check(far_from(all, spot.at) < 0.45, who + "it lies on the pot, not " + std::to_string(far_from(all, spot.at)) + " away");
            check(std::fabs(dot(spot.along, spot.up)) < 1e-9, who + "it is not askew");
            const double aside = std::hypot(spot.at.x - 8, spot.at.y + 3.9);
            check(aside > 2.9, who + "it is not in the dark of its mouth");
            if (spot.clear <= 0) continue;
            seen++;
            const Vector out = turned(cross(spot.along, spot.up), turn);
            check(std::fabs(dot(unit(out), kEye)) > 0.05, who + "one does not see it from the side");
            // An upright pot shows it on the side of the light
            if (lean == 0 && std::fabs(to.x) > 0.2) check((spot.at.x - 8) * to.x > 0, who + "it is on the side that is towards it");
        }
    }
    check(seen > 5 * 24 * 7, "most of them are to be seen");
}

void test_walk() {
    // He carries the pot past a lamp on the wall, a pixel in every step, and it leans a little with him.
    for (const Glaze::Part part : {Glaze::kShoulder, Glaze::kMouth}) {
        for (const double north : {-60.0, -25.0, 30.0}) {
            Vector last;
            float clear = 0;
            double furthest = 0, way = 0;
            for (int step = -120; step <= 120; step++) {
                const Turn turn = turn_around({0, 1, 0}, 0.06 * std::sin(step * 0.4));
                const Glaze::Spot spot = Glaze::spot_on(part, turn, kEye, lamp_at({static_cast<double>(-step), north, 6}));
                if (step > -120 && spot.clear > 0.1f && clear > 0.1f) {
                    furthest = std::max(furthest, length(spot.at - last));
                    way += length(spot.at - last);
                }
                last = spot.at;
                clear = spot.clear;
            }
            const std::string who = "a lamp " + std::to_string(static_cast<int>(north)) + " to the south" + (part == Glaze::kMouth ? ", on the rim: " : ", on the shoulder: ");
            check(furthest < 0.8, who + "it wanders without a jump, not " + std::to_string(furthest) + " in a step");
            check(way > 3, who + "it wanders");
        }
    }
}

void test_main_light() {
    // Two white pixels in the game, a little to the left of the middle and below the rim
    const Glaze::Spot spot = Glaze::spot_on(Glaze::kShoulder, {}, kEye, {unit(Vector{-0.55, 0.22, 0.806}), {1, 1, 1}, 1, false, false});
    const double row = spot.at.y * kTowardsZ - spot.at.z * kTowardsY;
    check(spot.clear > 0.9f, "one always sees the main light on a pot");
    check(spot.at.x > 4 && spot.at.x < 8 && row > -6 && row < -3, "that is where the game draws it, not at " + std::to_string(spot.at.x) + ", " + std::to_string(row));
}

}  // namespace

int main() {
    test_places();
    test_walk();
    test_main_light();
    return result();
}
