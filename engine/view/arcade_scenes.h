// What the screens of the machines in the arcade show in this view: small games that play by themselves, with the game's own figures. The
// author's screens have twelve by eight pixels, and as near as this view shows them nobody would know what those mean. And the painted glass of
// his machines, as fine as the screens.
//
// Each has a place of its own on the canvas of the flat pictures (atlas.h). All machines with the same game show that one.
#pragma once

#include <array>
#include <cstdint>
#include <vector>

#include "data/game.h"
#include "draw/drawing.h"
#include "view/atlas.h"
#include "view/modeller.h"
#include "view/mood.h"
#include "view/thing_shapes.h"

namespace beyond {

struct Instance;

class ArcadeScenes {
public:
    // Those of the author's screens, which have names. Then what runs on the machines of the hall: the show on its stage, four races, and the game
    // in the tables.
    enum Scene : int8_t { kNone = -1, kMaze, kRun, kSwarm, kTunnel, kJungle, kRobots, kCards, kMoth, kNamed, kDance = kNamed, kRace, kEggs = kRace + 4, kScenes };
    static constexpr int kRaces = kEggs - kRace;
    static constexpr int kWide = 96, kTall = 64, kStageWide = 132, kStageTall = 88;
    // The glass over a screen, and the painted front below its buttons: one of each for every look of sArcadeFront, and that of the moth
    static constexpr int kMothLook = 5, kLooks = 6, kSignTall = 24, kStripTall = 18;
    // What a thing shows of its own picture just as the game draws it now, with 4 x 4 pixels for each. The drawings of things (solid_things.h) are
    // read softly, and nobody would know the claw in the machine, its cans in the other one, or the word on the tower with the bell. The lighter
    // qualities read the stage's name there
    enum Front : int8_t { kClaw, kCans, kTitle, kWord, kFronts };
    static constexpr int kFine = 4;
    // The light that falls out of a machine: that of a scene, and after those of what else runs, one for every look of a pinball machine and of the
    // one where balls fall, and that of a small screen of the author's that has no scene
    static constexpr int kPinball = kScenes, kRain = kPinball + 6, kPicture = kRain + 3, kFields = kPicture + 1, kFieldLights = 4, kLights = kFields + kFieldLights;
    static constexpr int kBeat = 24;  // steps. The stage keeps time with its music: NovaArcadeEighth in NovaArcadeDance.gml is half of it

    // Who plays: sprites of the game, or parts of them
    enum Actor : int8_t {
        kBox = -1, kLinkAside, kLinkAhead, kHeart, kRupee, kPoe, kCucco, kBush, kOctorok, kArrow, kFairy, kKeese,  //
        kRunner, kJumper, kScorpion, kGold, kShooter, kRobot, kBroken, kBeam, kCard, kCardBack, kLetter,  //
        kCart, kDwarf, kPrint, kSymbol, kWing, kMothBody, kActors
    };
    // One of them with its middle there, or a box of one colour with its middle there
    struct Piece {
        Actor who = kBox;
        bool mirrored = false;
        int colour = 0xFFFFFF;
        double x = 0, y = 0, wide = 1, high = 1;  // a box's size in pixels, or how often an actor's own
        double picture = 0;
        bool operator==(const Piece& other) const {
            return who == other.who && mirrored == other.mirrored && colour == other.colour && x == other.x && y == other.y && wide == other.wide && high == other.high && picture == other.picture;
        }
    };
    // Everything that is seen of a game at a time, from the back to the front. There are sixty steps in a second. Now and then a game with a name
    // shows that.
    struct Dance {
        int plate[2][6]{}, colour[2]{};
        int round = 0;
        double pulse = 1;
    };
    static void play(Scene scene, double time, std::vector<Piece>& to, const Dance* dance = nullptr);
    static bool shows_name(Scene scene, double time);
    // The colour of its light then, and how bright a piece of it is on the canvas
    static Colour light(int number, double time);
    static double shade_of(Scene scene, Actor who);
    static Area place(Scene scene);  // on the canvas

    explicit ArcadeScenes(const Game& game);
    // The game that such a small screen of the author's stands for
    Scene of(int sprite) const;
    // Call when the canvas of flat pictures was cleared or replaced.
    void forget();
    // Plays some of them, one for each bit, on the present target, which is that canvas. The stage has its own time.
    void lay(Drawing& drawing, uint32_t scenes, double time, double beats, Instance* game);
    // The glass of these looks
    void lay_glass(Drawing& drawing, uint32_t looks);
    // Where they lie there, for what shows them
    static Modeller::Picture picture(Scene scene);
    static Modeller::Picture sign(int look);
    static Modeller::Picture strip(int look);

    // That of the thing with this shape and drawing, if it has one. Its picture begins there
    void lay_front(Graphics& graphics, const Graphics::Recording& drawing, double left, double top, ThingShape shape, bool is_fine);
    static Modeller::Picture front(Front front, const Modeller::Picture& part);  // where this part of its picture lies there
    static const Area& all_of(Front front);  // all that there is of it

private:
    void draw(Drawing& drawing, Scene scene);
    void draw(Drawing& drawing, const Piece& piece, double shade) const;

    std::array<int, kActors> actors_ = {};  // their sprites
    std::array<int, kNamed> screens_ = {};
    int signs_ = -1, strips_ = -1;
    std::vector<Piece> pieces_;
    std::array<std::vector<Piece>, kScenes> shown_;
    uint32_t drawn_scenes_ = 0, drawn_looks_ = 0, drawn_fronts_ = 0;
    std::array<uint64_t, kFronts> front_marks_ = {};
};

}  // namespace beyond
