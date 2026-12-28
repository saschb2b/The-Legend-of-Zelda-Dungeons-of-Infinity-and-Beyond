// What a floor keeps of all that happened on it (view/kept_marks.h): how much of each kind, how frost melts and prints dry, where pieces go that somebody
// pushes or blows away, and that the picture always shows what is kept, although only parts of it are painted.
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "system_checks.h"
#include "view/kept_marks.h"

using namespace beyond;

namespace {

constexpr int kWide = 120, kHigh = 90, kFine = 2;
const GroundArea kWhole{0, 0, kWide, kHigh};
constexpr Quality kFull = Quality::kFull, kSmallest = Quality::kSmallest;

GroundMark mark(GroundMark::Kind kind, float x, float y, float much = 1) {
    GroundMark made;
    made.kind = kind;
    made.x = x, made.y = y, made.much = much;
    made.size = kind == GroundMark::kPiece ? 2.0f : kind == GroundMark::kPrint || kind == GroundMark::kStep ? 3.4f : 9.0f;
    made.colour = 0xc08060, made.other = 0x604030;
    return made;
}

std::vector<GroundMark> all_of(const KeptMarks& marks) {
    std::vector<GroundMark> found;
    marks.find({-200, -200, 4000, 4000}, found);
    return found;
}

bool in_the_room(float x, float y) { return x >= 8 && x < kWide - 8 && y >= 8 && y < kHigh - 8; }

// So many steps of the game. A slow device draws only one of three.
void pass(KeptMarks& marks, int& now, int steps, int at_once = 1) {
    for (int i = 0; i < steps; i += at_once) {
        for (int j = 0; j < at_once; j++) {
            now++;
            if (marks.is_busy()) marks.step(now, in_the_room);
        }
        if (marks.is_busy()) marks.look_over();
    }
}

void check_counts() {
    for (const Quality quality : {kSmallest, kFull}) {
        for (const GroundMark::Kind kind : {GroundMark::kStep, GroundMark::kSoot, GroundMark::kPrint, GroundMark::kFrost, GroundMark::kStubble, GroundMark::kCrumbs, GroundMark::kPiece}) {
            const std::string name = "kind " + std::to_string(kind) + (quality == kFull ? "" : ", smallest quality") + ": ";
            const int most = KeptMarks::most_of(kind, quality);
            KeptMarks marks;
            int now = 0;
            for (int i = 0; i < most + 5; i++) {
                marks.add(mark(kind, static_cast<float>(20 * i), 40), quality, now);
                pass(marks, now, 1);
            }
            check(marks.count() <= most + 5 && (most > 0 || marks.count() == 0), name + "no more than there were");
            pass(marks, now, 160);
            check(marks.count() == most, name + std::to_string(marks.count()) + " are left of " + std::to_string(most));
            const std::vector<GroundMark> left = all_of(marks);
            check(std::none_of(left.begin(), left.end(), [](const GroundMark& one) { return one.x < 90; }), name + "the oldest have gone");
        }
    }
    check(KeptMarks::most_of(GroundMark::kSoot, kSmallest) > 0 && KeptMarks::most_of(GroundMark::kPiece, kSmallest) > 0, "the smallest quality has soot and pieces");
}

void check_times() {
    int now = 0;
    KeptMarks frost;
    frost.add(mark(GroundMark::kFrost, 40, 40), kFull, now);
    pass(frost, now, 10);
    check(frost.count() == 1 && all_of(frost)[0].melted < 0.05f, "frost is there at once");
    pass(frost, now, 400);
    const float half = all_of(frost)[0].melted;
    check(half > 0.4f && half < 0.65f, "and melts slowly");
    pass(frost, now, 400);
    check(all_of(frost).size() == 1 && all_of(frost)[0].melted > 1, "then it is a wet spot");
    frost.add(mark(GroundMark::kFrost, 42, 41), kFull, now);
    pass(frost, now, 1);
    check(frost.count() == 1 && all_of(frost)[0].melted < 0.05f, "more ice on the same place makes it frost again");
    pass(frost, now, 1200);
    check(frost.is_empty() && !frost.is_busy(), "and in the end nothing is left");

    KeptMarks prints;
    prints.add(mark(GroundMark::kPrint, 40, 40), kFull, now);
    prints.add(mark(GroundMark::kPrint, 41, 40), kFull, now);
    pass(prints, now, 200);
    check(prints.count() == 2 && all_of(prints)[0].much < 0.8f, "every print is one of its own, and dries");
    pass(prints, now, 400);
    check(prints.is_empty(), "until it is gone");

    KeptMarks fire;
    fire.burn(mark(GroundMark::kSoot, 40, 40), 1, kFull, now);
    pass(fire, now, 1);
    const float first = all_of(fire)[0].much;
    for (int i = 0; i < 60; i++) fire.burn(mark(GroundMark::kSoot, 41, 40), 1, kFull, now), pass(fire, now, 1);
    const float later = all_of(fire)[0].much;
    for (int i = 0; i < 2000; i++) fire.burn(mark(GroundMark::kSoot, 40, 39), 1, kFull, now), pass(fire, now, 1);
    const float last = all_of(fire)[0].much;
    check(fire.count() == 1 && first < 0.2f && later > first + 0.15f && last > later + 0.15f && last < 0.8f, "the longer it burns the blacker is its place, but it is never a hole");
    fire.add(mark(GroundMark::kSoot, 40, 40, 0.3f), kFull, now);
    pass(fire, now, 5);
    check(fire.count() == 1 && all_of(fire)[0].much == last, "a weaker one on the same place changes nothing");
    pass(fire, now, 5000);
    check(fire.count() == 1 && !fire.is_busy(), "soot stays, and costs nothing");
}

// His way through the dust of years
void check_steps() {
    int now = 0;
    KeptMarks steps;
    GroundMark across = mark(GroundMark::kStep, 41, 40, 0.5f);
    across.turn = 1.5f;
    steps.add(mark(GroundMark::kStep, 40, 40, 0.5f), kFull, now);
    pass(steps, now, 1);
    check(steps.is_stale() && all_of(steps).size() == 1, "a step is there at once");
    steps.forget_stale();
    steps.add(mark(GroundMark::kStep, 41, 40, 0.4f), kFull, now);
    pass(steps, now, 1);
    check(steps.count() == 1 && !steps.is_stale() && !steps.is_busy(), "where he has stood already nothing changes");
    steps.add(across, kFull, now);
    steps.add(mark(GroundMark::kStep, 44, 40, 0.5f), kFull, now);
    pass(steps, now, 20000);
    const std::vector<GroundMark> left = all_of(steps);
    check(left.size() == 3 && std::all_of(left.begin(), left.end(), [](const GroundMark& one) { return one.much == 0.5f; }), "but beside it, and on another way, and no step closes again");
    check(!steps.is_busy(), "and all of them cost nothing");

    // On a weak device some come together, and none of them is forgotten.
    KeptMarks weak;
    const auto painted = [&] {
        const bool is_other = weak.is_stale();
        while (weak.is_stale()) weak.take_stale();
        return is_other;
    };
    int pictures = 0;
    for (int i = 0; i < 12; i++) {
        weak.add(mark(GroundMark::kStep, 10, static_cast<float>(4 + i * 7), 0.5f), kSmallest, now);
        for (int j = 0; j < 6; j++) pass(weak, now, 1), pictures += painted();
    }
    check(pictures == 4 && all_of(weak).size() == 12 && !weak.is_busy(), "three steps are one change of the picture, not " + std::to_string(pictures) + " for 12");
    weak.add(mark(GroundMark::kStep, 60, 40, 0.5f), kSmallest, now);
    pass(weak, now, 5);
    check(all_of(weak).size() == 12 && weak.is_busy() && !painted(), "the next one waits for others");
    weak.lay_again();
    check(all_of(weak).size() == 12, "also in a picture that is a new one");
    while (weak.is_stale()) check(weak.take_stale().right < 30, "and nothing is painted where it will be");
    pass(weak, now, 30);
    check(all_of(weak).size() == 13 && painted() && !weak.is_busy(), "but not long");
}

void check_pieces() {
    int now = 0;
    KeptMarks pieces;
    pieces.add(mark(GroundMark::kPiece, 40, 40), kFull, now);
    pieces.add(mark(GroundMark::kPiece, 40, 40), kFull, now);
    pass(pieces, now, 3);
    check(pieces.count() == 2 && !pieces.is_busy(), "every piece is one of its own, and lies still");
    // Somebody walks through them, up to the wall and along it.
    bool are_inside = true;
    float nearest = 99;
    for (int i = 0; i < 90; i++) {
        const float x = 24 + static_cast<float>(i) * 1.4f, y = i < 60 ? 40.5f : 40.5f + static_cast<float>(i - 60);
        const float to_x = std::min(x, kWide - 12.0f);
        pieces.push(to_x, y);
        pass(pieces, now, 1);
        for (const GroundMark& one : all_of(pieces)) {
            are_inside = are_inside && in_the_room(one.x, one.y);
            if (to_x < kWide - 20) nearest = std::min(nearest, std::hypot(one.x - to_x, one.y - y));
        }
    }
    const std::vector<GroundMark> pushed = all_of(pieces);
    KeptMarks last;
    last.add(mark(GroundMark::kPiece, kWide - 14, 40), kFull, now);
    last.add(mark(GroundMark::kPiece, 60, kHigh - 14), kFull, now);
    for (int i = 0; i < 40; i++) {
        last.push(std::min(kWide - 24 + static_cast<float>(i), kWide - 10.0f), 40);
        last.push(60, std::min(kHigh - 24 + static_cast<float>(i), kHigh - 10.0f));
        pass(last, now, 1);
        for (const GroundMark& one : all_of(last)) are_inside = are_inside && in_the_room(one.x, one.y);
    }
    check(are_inside, "no foot pushes a piece into a wall");
    check(pushed[0].x > 60 || pushed[1].x > 60 || std::fabs(pushed[0].y - 40) > 2, "but aside or along");
    check(nearest > 1.2f, "nobody stands on one: " + std::to_string(nearest));
    pass(pieces, now, 60);
    check(!pieces.is_busy(), "and then they lie still again");

    KeptMarks near;
    near.add(mark(GroundMark::kPiece, 50, 40), kFull, now);
    near.add(mark(GroundMark::kPiece, 75, 40), kFull, now);
    near.add(mark(GroundMark::kSoot, 60, 40), kFull, now);
    pass(near, now, 2);
    near.blow(45, 40, 1);
    pass(near, now, 90);
    const std::vector<GroundMark> blown = all_of(near);
    check(blown.size() == 3 && blown[0].x == 60 && blown[1].x > 58 && blown[2].x > 76 && blown[1].x - 50 > blown[2].x - 75, "a blast throws pieces away, the near ones farther, and nothing else");
    // While nobody knows the room they wait.
    near.blow(45, 40, 1);
    for (int i = 0; i < 50; i++) near.step(++now, {}), near.look_over();
    check(all_of(near)[2].x == blown[2].x && near.is_busy(), "in a room that is not there nothing moves");
}

// Whatever happens: parts of the picture that are painted again show in the end what a picture shows that is painted at once.
void check_picture(int at_once, Quality quality) {
    static const Grit grit;
    MarkPainter painter(grit);
    Pixels picture{kWide, kHigh, std::vector<uint8_t>(kWide * kHigh * 4)};
    for (size_t i = 0; i < picture.rgba.size(); i++) picture.rgba[i] = i % 4 == 3 ? 0 : static_cast<uint8_t>(110 + i % 13);
    GroundSkin skin;
    skin.width = kWide * kFine, skin.height = kHigh * kFine;
    skin.rgba.assign(static_cast<size_t>(skin.width * skin.height) * 4, 128);
    const auto paint = [&](const GroundArea& area, const std::vector<GroundMark>& list) {
        MarkPainter::Result result;
        painter.begin(area, kFine, false, result);
        painter.paint(picture, skin, list, 0, area.height(), result);
        return result;
    };
    std::vector<uint8_t> canvas = paint(kWhole, {}).picture;
    KeptMarks marks;
    std::vector<GroundMark> list;
    int now = 0, painted = 0;
    const auto show = [&] {
        while (marks.is_stale()) {
            const GroundArea area = marks.take_stale().within(kWide, kHigh);
            if (!area.any()) continue;
            marks.find(area, list);
            const MarkPainter::Result result = paint(area, list);
            for (int y = 0; y < area.height(); y++) {
                const auto from = result.picture.begin() + static_cast<ptrdiff_t>(y * area.width() * 4);
                std::copy(from, from + static_cast<ptrdiff_t>(area.width() * 4), canvas.begin() + static_cast<ptrdiff_t>(((area.top + y) * kWide + area.left) * 4));
            }
            painted += area.width() * area.height();
        }
    };
    const auto is_right = [&] {
        marks.find(kWhole, list);
        return paint(kWhole, list).picture == canvas;
    };
    marks.add(mark(GroundMark::kSoot, 60, 45), kFull, now);
    marks.add(mark(GroundMark::kFrost, 80, 40), kFull, now);
    for (int i = 0; i < 12; i++) marks.add(mark(GroundMark::kPiece, 40 + static_cast<float>(i * 4), 44 + static_cast<float>(i % 3)), kFull, now);
    for (int i = 0; i < 5; i++) marks.add(mark(GroundMark::kPrint, 30, 20 + static_cast<float>(i * 9)), kFull, now);
    const auto tread = [&](int step) {
        GroundMark one = mark(GroundMark::kStep, 14 + static_cast<float>(step % 13) * 7.3f, 24 + static_cast<float>(step % 29) * 1.9f, 0.5f);
        one.turn = static_cast<float>(step);
        marks.add(one, quality, now);
    };
    bool always = true;
    for (int step = 0; step < 1300; step += at_once) {
        if (step % 100 < 60) marks.push(30 + static_cast<float>(step % 100), 45);
        if (step % 350 < at_once) marks.blow(62, 44, 1), marks.add(mark(GroundMark::kSoot, 62, 44, 0.9f), kFull, now);
        if (step % 12 < at_once) tread(step / 12);
        pass(marks, now, at_once, at_once);
        show();
        if (step % 25 < at_once) always = always && is_right();
    }
    check(always, "what is painted in parts is what is kept, " + std::to_string(at_once));
    pass(marks, now, 300);
    show();
    painted = 0;
    pass(marks, now, 300);
    show();
    check(painted == 0 && !marks.is_busy(), "and when all lies still nothing is painted any more");
    marks.lay_again();
    canvas = paint(kWhole, {}).picture;
    show();
    check(is_right() && painted > 0, "a new picture of the room gets all of it back");
    GroundArea soot = marks.take_soot();
    check(soot.any() && !marks.has_other_soot(), "the walls hear of soot once");
}

}  // namespace

int main() {
    check_counts();
    check_times();
    check_steps();
    check_pieces();
    check_picture(1, kFull);
    check_picture(3, kSmallest);
    return result();
}
