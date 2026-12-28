// What a pot mirrors (view/glaze.h): on its belt, on the side towards the light, and it wanders there without a jump.
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "system_checks.h"
#include "view/glaze.h"
#include "view/pots.h"

using namespace beyond;

namespace {

constexpr double kFar = 1e9;
const Vector kEye{0, kTowardsY, kTowardsZ};

Glaze::Light lamp_at(const Vector& way) { return {unit(way), {1, 0.8f, 0.5f}, 1, false}; }

// One as it came from the wheel, and some of all floors
std::vector<PotForm> pots() {
    std::vector<PotForm> all(1);
    for (const int floor : {1, 3, 6, 9}) all.push_back(PotForm::of(floor, 40.0 * floor, 72));
    return all;
}

ShapeFaces shape_of(const PotForm& form) {
    SolidPlace place;
    place.rows = 16;
    ShapeFaces faces;
    add_pot(place, form, true, faces);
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
    int seen = 0, all_of_them = 0;
    for (const PotForm& form : pots()) {
        const std::vector<Vector> all = places_on(shape_of(form));
        for (int number = 0; number < 5 * 24 * 7; number++) {
            const double around = number % 24 * 2 * 3.14159265358979 / 24, high = -0.4 + 0.3 * (number / 24 % 5), lean = 0.35 * (number / 120);
            const Turn turn = turn_around(unit(Vector{std::cos(1.7 * lean), std::sin(1.7 * lean), 0}), lean);
            const Vector to{std::sin(around), std::cos(around), high};
            const Glaze::Spot spot = Glaze::spot_on(form, turn, kEye, lamp_at(to));
            const std::string who = "floor " + std::to_string(form.floor) + ", light " + std::to_string(number) + ": ";
            check(far_from(all, spot.at) < 0.45, who + "it lies on the pot, not " + std::to_string(far_from(all, spot.at)) + " away");
            check(std::fabs(dot(spot.along, spot.up)) < 1e-9, who + "it is not askew");
            // Neither on the lip nor on raw clay
            check(spot.at.z > 5.9 && spot.at.z < 8.6, who + "it is on the belt, not " + std::to_string(spot.at.z) + " high");
            all_of_them++;
            if (spot.clear <= 0) continue;
            seen++;
            const Vector out = turned(cross(spot.along, spot.up), turn);
            check(std::fabs(dot(unit(out), kEye)) > 0.05, who + "one does not see it from the side");
            // An upright pot shows it on the side of the light
            if (lean == 0 && std::fabs(to.x) > 0.2) check((spot.at.x - 8) * to.x > 0, who + "it is on the side that is towards it");
        }
    }
    check(2 * seen > all_of_them, "most of them are to be seen");
}

void test_walk() {
    // He carries the pot past a lamp on the wall, a pixel in every step, and it leans a little with him.
    for (const double north : {-60.0, -25.0, 30.0}) {
        Vector last;
        float clear = 0;
        double furthest = 0, way = 0;
        for (int step = -120; step <= 120; step++) {
            const Turn turn = turn_around({0, 1, 0}, 0.06 * std::sin(step * 0.4));
            const Glaze::Spot spot = Glaze::spot_on({}, turn, kEye, lamp_at({static_cast<double>(-step), north, 6}));
            if (step > -120 && spot.clear > 0.1f && clear > 0.1f) {
                furthest = std::max(furthest, length(spot.at - last));
                way += length(spot.at - last);
            }
            last = spot.at;
            clear = spot.clear;
        }
        const std::string who = "a lamp " + std::to_string(static_cast<int>(north)) + " to the south: ";
        check(furthest < 0.8, who + "it wanders without a jump, not " + std::to_string(furthest) + " in a step");
        check(way > 3, who + "it wanders");
    }
}

void test_main_light() {
    // Two white pixels in the game, before the middle of the pot and on its belt
    for (const PotForm& form : pots()) {
        const Glaze::Spot spot = Glaze::spot_on(form, {}, kEye, {unit(Glaze::kAsDrawn), {1, 1, 1}, 1, false});
        const double row = spot.at.y * kTowardsZ - spot.at.z * kTowardsY;
        check(spot.clear > 0.9f, "one always sees the main light on a pot");
        check(spot.at.x > 6.4 && spot.at.x < 8.1 && row > -5.5 && row < -2.5, "that is where the game draws it, not at " + std::to_string(spot.at.x) + ", " + std::to_string(row));
    }
}

// Between two lamps there is one white heart, and it goes over from one spot to the other as he walks.
void test_heart() {
    float last = 0;
    for (int step = 0; step <= 40; step++) {
        std::vector<Glaze::Light> lights{lamp_at({-1, 1, 0.5}), lamp_at({1, 1, 0.5})};
        lights[0].strength = 0.8f - 0.015f * static_cast<float>(step);
        lights[1].strength = 0.2f + 0.015f * static_cast<float>(step);
        const std::vector<Glaze::Spot> spots = Glaze::spots_on({}, {}, kEye, lights);
        check(spots.size() == 2 && std::fabs(spots[0].heart + spots[1].heart - 1) < 1e-4f, "they share one heart");
        if (std::fabs(lights[0].strength - lights[1].strength) > 0.2f) check(std::min(spots[0].heart, spots[1].heart) < 0.1f, "the weaker one has nearly nothing of it");
        if (step) check(std::fabs(spots[0].heart - last) < 0.2f, "it does not jump");
        last = spots[0].heart;
    }
    // A stronger lamp that nobody sees on the pot, because it is behind its lip, takes nothing from the one that everybody sees.
    std::vector<Glaze::Light> lights{lamp_at({0, -1, 0.2}), lamp_at({0, 1, 0.5})};
    lights[1].strength = 0.5f;
    const std::vector<Glaze::Spot> spots = Glaze::spots_on({}, {}, kEye, lights);
    check(spots[0].clear < 0.2f && spots[1].heart > 0.95f, "the heart is where one sees it, not " + std::to_string(spots[1].heart) + " with " + std::to_string(spots[0].clear) + " of the other");
}

}  // namespace

int main() {
    test_places();
    test_walk();
    test_main_light();
    test_heart();
    return result();
}
