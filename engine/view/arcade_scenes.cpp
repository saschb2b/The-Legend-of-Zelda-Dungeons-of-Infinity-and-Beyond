#include "view/arcade_scenes.h"

#include <algorithm>
#include <iterator>

#include "script/instance.h"
#include "view/props.h"
#include "view/read.h"

namespace beyond {

namespace {

struct Part {
    const char* sprite;
    int left, top, wide, high;  // of its picture. 0 wide: all of it
};
constexpr Part kCast[] = {
    {"sLinkCharacter_Link", 40, 106, 16, 22}, {"sLinkCharacter_Link", 56, 106, 16, 22}, {"sItem_Heart", 0, 0, 0, 0}, {"sItem_Rupee", 0, 0, 0, 0},
    {"sEnemy_Poe", 0, 0, 0, 0}, {"sEnemy_Chicken", 0, 0, 0, 0}, {"sBush", 0, 0, 0, 0}, {"sEnemy_Octorok_Down", 0, 0, 0, 0}, {"sArrow", 0, 0, 0, 0},
    {"sItem_Fairy", 0, 0, 0, 0}, {"sEnemy_Keese_Flying", 0, 0, 0, 0}, {"sPitfall_Harry_Running", 0, 0, 0, 0}, {"sPitfall_Harry_Jumping", 0, 0, 0, 0},
    {"sPitfall_Scorpion", 0, 0, 0, 0}, {"sPitfall_Gold", 0, 0, 0, 0}, {"sZerberk_Hero_Shooting", 0, 0, 0, 0},
    {"sZerberk_Robot_Walking_Left", 0, 0, 0, 0}, {"sZerberk_Robot_Destroyed", 0, 0, 0, 0}, {"sZerberk_Laser", 0, 0, 0, 0},
    {"sPoker_Cards", 0, 0, 0, 0}, {"sPoker_CardBack", 0, 0, 0, 0}, {"sVideoGame_Font2", 0, 0, 0, 0},
    {"sMineCart_Up", 0, 0, 0, 0}, {"sMineCart_Dwarf_Up", 0, 0, 0, 0}, {"sNovaArcade_Print", 0, 0, 0, 0},
    {"sArcade_Mothula_Symbols", 0, 0, 0, 0}, {"sArcade_Mothula_Symbols", 0, 0, 18, 32}, {"sArcade_Mothula_Symbols", 18, 0, 12, 32},
};
static_assert(std::size(kCast) == ArcadeScenes::kActors);
constexpr const char* kScreens[] = {"sArcadeScreen0", "sArcadeScreen1", "sArcadeScreen2", "sArcadeScreen3", "sArcade_Screen_Pitfall", "sArcade_Screen_Zerberk", "sArcade_Screen_Poker", "sArcade_Screen_Mothula"};
static_assert(std::size(kScreens) == ArcadeScenes::kNamed);


// Three rows on the canvas: the screens that are alike with the race, then the glass, and then those that are larger. What the moth shows lies at the end of
// the last one.
constexpr int kGlassTop = Atlas::kScreens + ArcadeScenes::kTall, kLastTop = kGlassTop + ArcadeScenes::kSignTall;
static_assert(kLastTop + ArcadeScenes::kStageTall <= Atlas::kScreens + Atlas::kScreensHeight);
static_assert((ArcadeScenes::kScenes - 3) * ArcadeScenes::kWide <= Atlas::kCanvasWidth);
static_assert(2 * ArcadeScenes::kMothLook * ArcadeScenes::kWide <= Atlas::kCanvasWidth);
constexpr Area kMothScreen{Atlas::kCanvasWidth - ArcadeScenes::kWide, kLastTop, ArcadeScenes::kWide, ArcadeScenes::kTall};

Area glass(int look, bool is_strip) {
    const int high = is_strip ? ArcadeScenes::kStripTall : ArcadeScenes::kSignTall;
    if (look == ArcadeScenes::kMothLook) return {kMothScreen.x - ArcadeScenes::kWide, kLastTop + (is_strip ? ArcadeScenes::kSignTall : 0), ArcadeScenes::kWide, high};
    return {(look + (is_strip ? ArcadeScenes::kMothLook : 0)) * ArcadeScenes::kWide, kGlassTop, ArcadeScenes::kWide, high};
}

// The parts of their pictures, and where they lie: in the last row, beside the stage and the tables
constexpr Area kParts[] = {{0, 7, 24, 22}, {0, 7, 24, 22}, {15, 1, 50, 9}, {0, 0, 34, 7}};
static_assert(std::size(kParts) == ArcadeScenes::kFronts);
constexpr Area place_of(ArcadeScenes::Front front) {
    int left = ArcadeScenes::kStageWide + ArcadeScenes::kWide;
    for (int i = 0; i < front; i++) left += kParts[i].width * ArcadeScenes::kFine;
    return {left, kLastTop, kParts[front].width * ArcadeScenes::kFine, kParts[front].height * ArcadeScenes::kFine};
}

// Without the outermost pixels: those beside them belong to another one.
Modeller::Picture inside(const Area& place) {
    const double left = static_cast<double>(Props::kOnCanvas) + place.x, top = place.y;
    return {left + 1, top + 1, left + place.width - 1, top + place.height - 1};
}

}  // namespace

Area ArcadeScenes::place(Scene scene) {
    if (scene == kDance) return {0, kLastTop, kStageWide, kStageTall};
    if (scene == kEggs) return {kStageWide, kLastTop, kWide, kTall};
    if (scene == kMoth) return kMothScreen;
    const int number = scene < kMoth ? scene : scene - kRace + kMoth;
    return {number * kWide, Atlas::kScreens, kWide, kTall};
}

ArcadeScenes::ArcadeScenes(const Game& game) : signs_(find_sprite(game, "sNovaArcade_Marquee")), strips_(find_sprite(game, "sNovaArcade_Strip")) {
    for (size_t actor = 0; actor < actors_.size(); actor++) actors_[actor] = find_sprite(game, kCast[actor].sprite);
    for (size_t scene = 0; scene < screens_.size(); scene++) screens_[scene] = find_sprite(game, kScreens[scene]);
}

ArcadeScenes::Scene ArcadeScenes::of(int sprite) const {
    const auto found = std::find(screens_.begin(), screens_.end(), sprite);
    return sprite < 0 || found == screens_.end() ? kNone : static_cast<Scene>(found - screens_.begin());
}

Modeller::Picture ArcadeScenes::picture(Scene scene) { return inside(place(scene)); }
Modeller::Picture ArcadeScenes::sign(int look) { return inside(glass(look, false)); }
Modeller::Picture ArcadeScenes::strip(int look) { return inside(glass(look, true)); }

void ArcadeScenes::forget() {
    drawn_scenes_ = drawn_looks_ = drawn_fronts_ = 0;
    front_marks_.fill(0);
}

void ArcadeScenes::lay(Drawing& drawing, uint32_t scenes, double time, double beats, Instance* game) {
    const int colour = drawing.colour();
    const double alpha = drawing.alpha();
    drawing.set_alpha(1);
    for (int number = 0; number < kScenes; number++) {
        if (!(scenes >> number & 1)) continue;
        const Scene scene = static_cast<Scene>(number);
        pieces_.clear();
        Dance dance;
        const bool active = scene == kDance && game && read_length(game->find("Players")) > 0;
        if (active) {
            dance.round = static_cast<int>(beats / (32 * kBeat)) - read_whole(game->find("First"), 0);
            dance.pulse = read_number(game->find("Flashes"), 10) / 10;
            for (int pad = 0; pad < 2; pad++) {
                const int tint = read_whole(read_item(game->find("Colours"), pad), 0xFFFFFF);
                dance.colour[pad] = (tint & 255) << 16 | (tint & 0xFF00) | (tint >> 16 & 255);
                for (int n = 0; n < 6; n++) dance.plate[pad][n] = read_whole(read_item(game->find("Charts"), pad * 6 + n), 4);
            }
        }
        play(scene, scene == kDance ? beats : time, pieces_, active ? &dance : nullptr);
        if ((drawn_scenes_ >> number & 1) && pieces_ == shown_[static_cast<size_t>(number)]) continue;
        draw(drawing, scene);
        shown_[static_cast<size_t>(number)] = pieces_;
        drawn_scenes_ |= 1u << number;
    }
    drawing.set_colour(colour);
    drawing.set_alpha(alpha);
}

void ArcadeScenes::lay_glass(Drawing& drawing, uint32_t looks) {
    looks &= ~drawn_looks_;
    if (!looks) return;
    for (int look = 0; look < kLooks; look++) {
        if (!(looks >> look & 1)) continue;
        for (const bool is_strip : {false, true}) {
            const Area place = glass(look, is_strip);
            drawing.graphics.set_view(0, 0, static_cast<float>(place.width), static_cast<float>(place.height), place);
            drawing.sprite_ext(is_strip ? strips_ : signs_, look, 0, 0, 1, 1, 0, 0xFFFFFF, 1);
        }
    }
    drawn_looks_ |= looks;
}

const Area& ArcadeScenes::all_of(Front front) { return kParts[front]; }

void ArcadeScenes::lay_front(Graphics& graphics, const Graphics::Recording& drawing, double left, double top, ThingShape shape, bool is_fine) {
    const Front front = [&] {
        switch (shape) {
            case ThingShape::kClawMachine: return kClaw;
            case ThingShape::kPopMachine: return kCans;
            case ThingShape::kDanceStage: return is_fine ? kFronts : kTitle;
            case ThingShape::kBellTower: return kWord;
            default: return kFronts;
        }
    }();
    if (front == kFronts) return;
    const uint64_t mark = graphics.picture_of(drawing, left, top);
    const size_t slot = static_cast<size_t>(front);
    if (mark != 0 && (drawn_fronts_ >> front & 1) && front_marks_[slot] == mark) return;
    const Area& part = all_of(front);
    const Area on = place_of(front);
    graphics.set_view(static_cast<float>(left + part.x), static_cast<float>(top + part.y), static_cast<float>(part.width), static_cast<float>(part.height), on);
    if (drawn_fronts_ >> front & 1) {
        graphics.set_clip(on);
        graphics.clear(0);
        graphics.set_clip({});
    }
    graphics.draw_recording(drawing, {});
    drawn_fronts_ |= 1u << front;
    front_marks_[slot] = mark;
}

Modeller::Picture ArcadeScenes::front(Front front, const Modeller::Picture& part) {
    constexpr double kInside = 0.5;  // so that nothing of what lies beside it comes along
    const Area &whole = all_of(front), place = place_of(front);
    const double left = static_cast<double>(Props::kOnCanvas) + place.x - whole.x * kFine, top = place.y - whole.y * kFine;
    return {left + part.left * kFine + kInside, top + part.top * kFine + kInside, left + part.right * kFine - kInside, top + part.bottom * kFine - kInside};
}

void ArcadeScenes::draw(Drawing& drawing, Scene scene) {
    const Area on = place(scene);
    drawing.graphics.set_view(0, 0, static_cast<float>(on.width), static_cast<float>(on.height), on);
    if (drawn_scenes_ >> scene & 1) {
        drawing.graphics.set_clip(on);
        drawing.graphics.clear(0);
        drawing.graphics.set_clip({});
    }
    for (const Piece& piece : pieces_) draw(drawing, piece, shade_of(scene, piece.who));
}

void ArcadeScenes::draw(Drawing& drawing, const Piece& piece, double shade) const {
    const auto part = [&](int shift) { return static_cast<int>((piece.colour >> shift & 255) * shade); };
    const int colour = part(0) << 16 | part(8) << 8 | part(16);
    if (piece.who == kBox) {
        drawing.set_colour(colour);
        drawing.rectangle(piece.x - piece.wide / 2, piece.y - piece.high / 2, piece.x + piece.wide / 2 - 1, piece.y + piece.high / 2 - 1, false);
        return;
    }
    const int number = actors_[static_cast<size_t>(piece.who)];
    const Drawing::Sprite* const sprite = drawing.find_sprite(number);
    if (!sprite) return;
    Part cut = kCast[static_cast<size_t>(piece.who)];
    if (cut.wide == 0) cut = {cut.sprite, 0, 0, sprite->width, sprite->height};
    const double across = piece.mirrored ? -piece.wide : piece.wide;
    drawing.sprite_part_ext(number, piece.picture, cut.left, cut.top, cut.wide, cut.high, piece.x - cut.wide * across / 2, piece.y - cut.high * piece.high / 2, across, piece.high, colour, 1);
}

}  // namespace beyond
