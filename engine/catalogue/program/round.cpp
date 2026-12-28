// One round of work on a body (tools/body_meshes.py): beside what it is now stands what it was before.
#include <algorithm>
#include <array>

#include "catalogue/judge.h"
#include "catalogue/likeness.h"
#include "catalogue/outline.h"
#include "catalogue/program/work.h"
#include "catalogue/shapes.h"

namespace beyond {

std::string told_of(const Mesh& mesh, Level level) {
    std::string counts, numbers, most;
    for (int i = 0; i < Mesh::kNumbers; i++) {
        const char* const next = i ? "," : "";
        counts += next + std::to_string(mesh.numbers[i]), numbers += next + number(share_of(mesh, i)), most += next + number(most_of(mesh, level, i));
    }
    return "{\"counts\":[" + counts + "],\"numbers\":[" + numbers + "],\"most\":[" + most + "],\"triangles\":" + std::to_string(mesh.triangles) + ",\"seen\":" + std::to_string(mesh.numbers[Mesh::kDense]) +
           ",\"leans\":[" + std::to_string(mesh.leans[0]) + "," + std::to_string(mesh.leans[1]) + "],\"parts\":" + std::to_string(mesh.parts) + ",\"covered\":" + number(mesh.covered) + ",\"hanging\":" + number(mesh.hanging) + "}";
}

std::string drafts_of(Work& work, const Levels& levels) {
    constexpr Sight kFrom[] = {{0, 56}, {-35, 25}, {145, 25}, {90, 0}};
    constexpr int kCount = static_cast<int>(std::size(kFrom)), kSide = 420;
    const Extent size = extent_of(levels.near);
    Portrait how;
    how.side = kSide;
    how.middle = size.middle();
    how.scale = kSide * 0.94 / std::max(length(size.size()), 4.0);
    std::string names;
    for (const auto& [built, mesh] : {std::pair{&levels.near, &levels.near_mesh}, std::pair{&levels.far, &levels.far_mesh}}) {
        const std::string name = Name().add(work.salt).add("draft").add(built->seen).add(built->behind).add(mesh->marks).finish();
        names += (names.empty() ? "[" : ",") + quoted(name);
        write_once(work, "pictures/" + name + ".png", [&, &form = *built, &marks = mesh->marks] {
            Pixels strip{kSide * kCount, kSide, std::vector<uint8_t>(static_cast<size_t>(kSide * kSide * kCount) * 4)};
            for (int i = 0; i < kCount; i++) take_draft(form, marks, how, kFrom[i], strip, i * kSide, 0);
            return file_of(std::move(strip));
        });
    }
    return names + "]";
}

namespace {

// Copies one of the square pictures of a strip.
void copy_side(const Pixels& from, int left, Pixels& to, int to_left) {
    const auto at = [&](const Pixels& picture, int column, int row) { return (static_cast<std::ptrdiff_t>(row) * picture.width + column) * 4; };
    for (int row = 0; row < from.height; row++) std::copy_n(from.rgba.begin() + at(from, left, row), from.height * 4, to.rgba.begin() + at(to, to_left, row));
}
Pixels empty(int width, int height) { return {width, height, std::vector<uint8_t>(static_cast<size_t>(width) * static_cast<size_t>(height) * 4)}; }

// What one saw before and does not see any more. Only for the camera of the game that is a measure: a body that stands makes the same picture there as one that
// leans, and another one from everywhere else, so there an eye decides (docs/BODIES.md).
struct Compared {
    Likeness game;
    double elsewhere = 0;  // the largest number from any other side. It only tells whether there is something to look at.
    Pixels marked;         // Both beside each other from three sides, or two in the far level, with that in them. With another form only the first is marked.
};
Compared compare_strips(const Pixels& was, const Pixels& now, double scale, Level level, bool has_other_form) {
    constexpr int kSide = 1, kBack = 3, kShown[] = {kAround, kSide, kBack};
    const std::vector<int>& sights = kSightsOf[static_cast<size_t>(level)];
    const int side = was.height, shown = level == Level::kNear ? 3 : 2;
    Compared all;
    all.marked = empty(side * shown * 2, side);
    for (size_t i = 0; i < sights.size(); i++) {
        if (sights[i] >= kSights) continue;
        const int left = static_cast<int>(i) * side;
        Pixels one = empty(side, side), other = empty(side, side);
        copy_side(was, left, one, 0), copy_side(now, left, other, 0);
        const Likeness found = compare_pictures(one, other, scale);
        if (sights[i] == kAround) all.game = found;
        else all.elsewhere = std::max({all.elsewhere, found.lost, found.added, found.tone});
        const int place = static_cast<int>(std::find(kShown, kShown + shown, sights[i]) - kShown);
        if (place == shown) continue;
        const bool is_plain = has_other_form && sights[i] != kAround;
        copy_side(is_plain ? was : one, is_plain ? left : 0, all.marked, place * 2 * side), copy_side(is_plain ? now : other, is_plain ? left : 0, all.marked, (place * 2 + 1) * side);
    }
    return all;
}

struct Earlier {
    std::array<Built, kLevels * 2> built;  // in the order of Work::before
    Pixels paints;
};
bool read_earlier(Work& work, const std::array<std::string, kLevels * 2>& scripts, const Built& now, Earlier& was) {
    for (size_t i = 0; i < scripts.size(); i++) {
        std::vector<uint8_t> script;
        was.built[i].ground = now.ground, was.built[i].flora = now.flora;
        if (scripts[i].empty() && i >= kLevels) continue;
        if (read_file(scripts[i], script) && read_script({script.data(), script.size()}, was.built[i], was.paints)) continue;
        fprintf(stderr, "%s is no shape\n", scripts[i].c_str());
        work.failed++;
        return false;
    }
    return true;
}

}  // namespace

bool knows_order(const Work& work, const Body& body) {
    const auto known = work.before.find(body.key + "\t" + body.state);
    return known == work.before.end() || std::none_of(known->second.begin(), known->second.end(), [](const auto& scripts) { return scripts[kLevels].empty(); });
}

std::string before_of(Work& work, const Body& body, const Levels& now, const Paints& paints, const Pixels& drawing) {
    const auto known = work.before.find(body.key + "\t" + body.state);
    if (known == work.before.end()) return "";
    std::string told;
    for (const auto& scripts : known->second) {
        Earlier was;
        if (!read_earlier(work, scripts, now.near, was)) return "";
        // Whoever did not keep what the game drew had one form for all eyes.
        const Built &near = was.built[0], &far = was.built[1], &near_drawn = now.in_order ? was.built[2] : near, &far_drawn = now.in_order ? was.built[3] : far;
        const Mesh near_mesh = measure(body, near, &near_drawn, Level::kNear), far_mesh = measure(body, far, &far_drawn, Level::kFar);
        Name name;
        name.add(work.salt).add("before").add(was.paints);
        // As large as it is now, so that nobody can tell them apart by that
        for (const Built* const one : {&near, &far, &now.near, &now.near_drawn, &near_drawn, &far_drawn}) name.add(one->seen).add(one->behind).add(one->plants);
        const std::string look = name.finish();
        const Paints shown(was.paints);
        std::string moved, lost, marks;
        for (const auto& [level, before, before_drawn, after, after_drawn] :
             {std::tuple{Level::kNear, &near, &near_drawn, &now.near, &now.near_drawn}, std::tuple{Level::kFar, &far, &far_drawn, &now.far, &now.far_drawn}}) {
            constexpr double kOtherForm = 2;  // pixels of the game that its outline has moved from elsewhere
            std::string ways;
            double most = 0;
            for (const Moved& one : compare_outlines(*before, *after, *before_drawn, *after_drawn)) {
                if (!ways.empty()) most = std::max({most, one.out, one.behind});
                ways += (ways.empty() ? "[" : ",[") + number(one.shared) + "," + number(one.out) + "," + number(one.behind) + "]";
            }
            moved += (moved.empty() ? "[" : ",[") + ways + "]";
            const Pixels strip = strip_of(work, body, *before, *before_drawn, now.in_order, now.size, shown, drawing, level);
            write_once(work, "pictures/" + look + (level == Level::kNear ? ".png" : "-low.png"), [&] { return file_of(strip); });
            const Compared found = compare_strips(strip, strip_of(work, body, *after, *after_drawn, now.in_order, now.size, paints, drawing, level), scale_of(work, now.size), level, most > kOtherForm);
            lost += (lost.empty() ? "[" : ",[") + number(found.game.lost) + "," + number(found.game.added) + "," + number(found.game.tone) + "," + number(found.elsewhere) + "]";
            const std::string picture = Name().add(work.salt).add(found.marked).finish();
            marks += (marks.empty() ? "" : ",") + quoted(picture);
            write_once(work, "pictures/" + picture + ".png", [&] { return file_of(found.marked); });
        }
        told += (told.empty() ? "" : ",") + std::string("{\"look\":") + quoted(look) + ",\"meshes\":[" + told_of(near_mesh, Level::kNear) + "," + told_of(far_mesh, Level::kFar) + "],\"fit\":" +
                number(fit_of(body, near_drawn, drawing)) + ",\"drafts\":" + drafts_of(work, {near, far, near_mesh, far_mesh, near_drawn, far_drawn, now.in_order, now.size}) + ",\"moved\":[" + moved + "],\"lost\":[" + lost + "],\"marked\":[" + marks + "]}";
    }
    return ",\"before\":[" + told + "]";
}

}  // namespace beyond
