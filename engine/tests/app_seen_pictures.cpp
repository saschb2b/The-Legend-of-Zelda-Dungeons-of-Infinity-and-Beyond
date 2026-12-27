// Which pictures of a test somebody sees (app/seen_pictures.h): those that are saved, those that these need, and no others.
#include "app/seen_pictures.h"

#include <algorithm>
#include <string>

#include "tests/system_checks.h"

using namespace beyond;

namespace {

constexpr int64_t kSteps = 100;

// A letter for each picture: all are drawn, whole, soon, nobody.
std::string told(const Options& options) {
    const SeenPictures seen(options);
    const Options::Film& film = options.film;
    std::string text;
    for (int64_t step = 0; step < kSteps; step += options.every) {
        const bool is_shot = std::find(options.shots.begin(), options.shots.end(), step) != options.shots.end();
        const bool is_film = !film.file.empty() && step >= film.first && step <= film.last && (step - film.first) % film.every == 0;
        const auto next = seen.next(step, is_shot || is_film);
        text += !next ? 'a' : *next == Graphics::Seen::kWhole ? 'w' : *next == Graphics::Seen::kSoon ? 's' : '-';
    }
    return text;
}

std::string row(int64_t count, char letter) { return std::string(static_cast<size_t>(count), letter); }

}  // namespace

int main() {
    const int64_t soon = Graphics::kEchoes - 2;  // The last one before it is drawn whole.
    Options options;
    options.hidden = true;
    options.steps = kSteps;
    check_same(told(options), row(kSteps, '-'), "a run that saves none");
    options.shots = {50};
    const std::string one = row(49 - soon, '-') + row(soon, 's') + "ww";
    check_same(told(options), one + row(49, '-'), "one picture, and those before it");
    options.shots = {50, 52, 90};
    check_same(told(options), one + "ww" + row(36 - soon, '-') + row(soon, 's') + "ww" + row(9, '-'), "some, of which two lie side by side");
    options.shots = {0};
    check_same(told(options), "w" + row(kSteps - 1, '-'), "the first");
    options.shots = {51};
    options.every = 3;
    check_same(told(options), row(16 - soon, '-') + row(soon, 's') + "ww" + row(16, '-'), "a slow device, which draws every third");

    options.shots.clear();
    options.every = 1;
    options.film.first = 50, options.film.last = 59, options.film.file = "film";
    check_same(told(options), row(49 - soon, '-') + row(soon, 's') + row(11, 'w') + row(40, '-'), "a film");

    Options some;
    some.hidden = some.fast = true;
    some.one_picture_in = 20;
    std::string twenty = "w" + row(18 - soon, '-') + row(soon + 1, 's');
    check_same(told(some), twenty + twenty + twenty + twenty + twenty, "one of twenty");
    some.every = 5;
    check_same(told(some), twenty, "and on a slow device, which has fewer");
    some.every = 1, some.shots = {30};
    twenty.replace(static_cast<size_t>(9 - soon), static_cast<size_t>(soon + 2), row(soon, 's') + "ww");
    check_same(told(some).substr(20, 20), twenty, "another one between them is saved");

    const auto check_all = [](const Options& given, const std::string& what) { check_same(told(given), row(kSteps, 'a'), what); };
    Options other = options;
    other.every_picture = true;
    check_all(other, "--every-picture");
    other.one_picture_in = 20;
    check_all(other, "more than one of twenty");
    other = options, other.hidden = false;
    check_all(other, "somebody looks at the window");
    other = options, other.steps = -1;
    check_all(other, "a run that goes by the clock");
    other = options, other.time = true;
    check_all(other, "somebody asks how long a picture takes");
    other = options, other.between = 1;
    check_all(other, "pictures between two steps");
    other = options, other.losses = {20};
    check_all(other, "the context is lost");
    return result();
}
