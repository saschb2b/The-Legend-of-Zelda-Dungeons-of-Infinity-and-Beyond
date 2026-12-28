#include "view/skull_shards.h"

#include <algorithm>

#include "view/bone_picture.h"
#include "view/skull.h"
#include "view/solids.h"

namespace beyond {

namespace {

// As it lies there (skull.cpp): x to the right, y up over its face, and z out of that
Vector on_face(double x, double y, double z) {
    constexpr double kWide = 1.06, kTall = 0.86, kHigh = 3.9;
    return Vector{0, 0, kHigh} + Vector{kWide, 0, 0} * x + Vector{0, -kTowardsZ, kTowardsY} * (y * kTall) + Vector{0, kTowardsY, kTowardsZ} * z;
}

// A few large pieces that anybody can name, as thick as bone is, and some crumbs between them
ShellCut cut_of(int way, bool fine) {
    constexpr double kFace = -2;
    ShellCut cut;
    cut.dice = way + 1;
    cut.rough = 0.45;
    cut.thick = 1.25;
    // Its face comes first, because that stays where it is (break_pot): all of it, or one half with an eye. Then the crack goes down between the eyes, and aslant through its nose.
    const double side = way == 1 ? 1 : -1;
    if (way == 0) cut.seeds = {{on_face(0, -0.1, 2.6), kFace, true, false, true}};
    else cut.seeds = {{on_face(-2.7 * side, -0.5, 2.4), kFace, true, false, true}, {on_face(2.9 * side, 0.7, 2.4), kFace, true, false, true}};
    for (const ShellCut::Seed& seed : {ShellCut::Seed{on_face(0.7 * side, 6.6, -1.6), 0, true}, {on_face(-0.3 * side, -6.8, 1.6), 0, true},  // its crown, and its jaw with the teeth
                                       {on_face(-4.4, -0.9 - 0.7 * side, -3.2), 0, true}, {on_face(4.4, -0.9 + 0.7 * side, -3.2), 0, true}}) {  // and its back
        cut.seeds.push_back(seed);
    }
    if (fine) {
        const double crumb = way == 0 ? 11.5 : 8.5;  // Two halves leave less room between them.
        for (const Vector& at : {on_face(-5.6, 2.9, -0.6), on_face(4.4, -4.4, 0.5), on_face(-3.9, -4.3, 0.6), way == 0 ? on_face(-1.6, 4.9, 2.6) : on_face(1.6 * side, 2.5, 3)}) cut.seeds.push_back({at, crumb, false, true});
    }
    cut.inner_u = static_cast<float>(BonePicture::across_of(BonePicture::kRaw)), cut.edge_u = static_cast<float>(BonePicture::across_of(BonePicture::kBroken));
    cut.inner_v = cut.edge_v = static_cast<float>(BonePicture::kDown);
    return cut;
}

// Its form for the lighter qualities is enough for something that flies apart. It shows gold and dark places of its drawing (skull.cpp), and these are the same two.
Shell make_shell() {
    constexpr float kDarkRow = 5;
    ShapeFaces shape;
    ShapeMaker make(SolidPlace{}, kCoarseShapes, shape);
    add_skull(make);
    make.finish();
    std::vector<Corner> wall = std::move(shape.seen);
    wall.insert(wall.end(), shape.behind.begin(), shape.behind.end());
    for (Corner& corner : wall) {
        corner.x -= static_cast<float>(kSkullX), corner.y -= static_cast<float>(kSkullY);
        corner.u = static_cast<float>(BonePicture::across_of(corner.v < kDarkRow ? BonePicture::kGolden : BonePicture::kHollow));
        corner.v = static_cast<float>(BonePicture::kDown);
    }
    return Shell(wall);
}

}  // namespace

void SkullCuts::open(bool fine) {
    if (fine != fine_) clear();
    fine_ = fine;
}

void SkullCuts::clear() {
    shell_ = {};
    ways_ = {};
}

void SkullCuts::cut_next(int number) {
    Way& way = ways_[static_cast<size_t>(number)];
    const ShellCut cut = cut_of(number, fine_);
    Shard made = cut_shell(shell_, cut, way.next++);
    if (!made.faces.empty()) way.pieces.push_back(std::move(made));
    way.is_done = way.next == cut.seeds.size();
}

bool SkullCuts::go_on() {
    if (!is_expected_) return false;
    is_expected_ = false;
    const auto next = std::find_if(ways_.begin(), ways_.end(), [](const Way& way) { return !way.is_done; });
    if (next == ways_.end()) {
        if (shell_.faces.empty()) return false;
        shell_ = {};
        return true;
    }
    if (shell_.faces.empty()) shell_ = make_shell();
    else cut_next(static_cast<int>(next - ways_.begin()));
    return true;
}

std::vector<Shard> SkullCuts::take(int number) {
    const Way& way = ways_[static_cast<size_t>(number)];
    if (!way.is_done && shell_.faces.empty()) shell_ = make_shell();
    while (!way.is_done) cut_next(number);
    return way.pieces;
}

}  // namespace beyond
