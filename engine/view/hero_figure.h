// A hero of our own in the picture: his body is drawn in 3D into his cell on the page of figures (figure_page.h), as the camera sees him. From there on light, shadow,
// water, snow and HDR treat him like everybody else.
#pragma once

#include <array>
#include <string>
#include <vector>

#include "draw/graphics.h"
#include "view/camera.h"
#include "view/hero_body.h"
#include "view/hero_face.h"
#include "view/hero_motion.h"
#include "view/vector.h"

namespace beyond {

class HeroFigure {
public:
    explicit HeroFigure(Graphics& graphics) : graphics_(graphics) {}

    // By the name of his file, or "" for the game's own, which takes nothing, for a picture with so many rows, or 0 for the flat one. False if there is none of that name, or if
    // nobody here can draw him.
    bool choose(const std::string& name, int rows);
    // The file of who is played instead of one of the game's own nine heroes, by the game's number for him, or "" (NovaOwn.gml)
    static const char* file_of(int character);
    bool is_there() const { return mesh_ != 0; }
    void close();  // what he has on the graphics chip

    // What the game shows of its hero now, so many steps after the last picture, how the eye sees him, and how many pixels one of the game has in his cell
    void step(const HeroMoment& moment, int passed);
    void look(const TiltedCamera& camera, const TiltedCamera::Point& at, int fine);
    // So large is his picture, in whole pixels of the game from the middle of his feet.
    struct Box {
        int left = 0, top = 0, right = 0, bottom = 0;
    };
    const Box& box() const { return box_; }
    struct Way {
        float across = 0, down = 0;
    };
    // Where a load stands in the hollow of the hat, from the middle of the feet. Zero for a hero without one.
    struct Crown : Way {
        double heading;
    };
    Crown crown() const { return {crown_, motion_.turned()}; }
    // So far, to the right and down, his hand is from where the game draws what its own hero has in his: a rod, a find
    const Way& off() const { return off_; }
    int fine() const { return fine_; }
    int shut_eyes() const { return feels_.is_shut(HeroFace::kHisRight) + 2 * feels_.is_shut(HeroFace::kHisLeft); }  // 0: none
    // The sides of a cell in which he fits however he moves.
    static constexpr int kWidest = 76, kTallest = 76;
    static constexpr int kGap = 2;  // pixels of the page between two cells
    // Draws him, and then the two pictures of his cell. No `shapes`: 0
    void draw(int colours, int shapes, const Area& cell);
    // The same for the game's flat picture (flat_hero.h): on a surface with these sides, in its large pixels, with the middle of his feet so far down. `look` had to be
    // told so many samples for each of them.
    static constexpr int kPage = 64, kPageFeet = 46, kSamples = 4;
    void draw_flat(int page);

private:
    enum Shader { kColours, kSlopes, kPaint, kShape, kPixels, kBorder, kShaders };
    void read_skin(const std::string& path, int side);
    void read_colours(const std::string& path);
    void dye(Pixels& picture) const;
    void add_shaders();
    void make_surfaces();
    void draw_body(int surface, Shader shader, int texture, const Area& part);
    bool is_worn(const HeroBody::Part& part) const;
    bool has_shield() const { return shown_.gear.shield >= 0 && shown_.act != HeroMoment::kBow; }  // He needs both hands for that.
    bool is_struck() const;
    std::array<float, 8> eyes_on_page() const;
    HeroBody::Turned face(double around, const TiltedCamera& camera, const Vector& right);
    const HeroPose& slid(const TiltedCamera& camera, const Vector& right, const Vector& eye);
    void finish(int to, Shader shader, const Area& cell, int painted);

    Graphics& graphics_;
    std::string name_;
    HeroBody body_;
    HeroMotion motion_;
    HeroFace feels_;
    double aside_ = 0;  // so far his face is turned from where he looks, in degrees
    HeroMoment shown_;
    int head_ = -1, hat_ = -1, shield_ = -1, hand_ = -1, eyes_ = -1;  // bones
    const HeroBody::Movement* sideways_ = nullptr;  // what slides in his face when one sees it from the side,
    HeroPose posed_;                                // and all of him with that
    int shaders_[kShaders] = {-1, -1, -1, -1, -1, -1};  // Nobody else has them, so they are only made for him.
    std::vector<std::string> texts_;
    int mesh_ = 0, colour_ = 0, shape_ = 0, skin_ = 0;  // the textures of his skin, and how wide they are
    bool is_small_ = false;                             // He has the skin with few corners.
    int worn_[3] = {};                                  // for which level of tunic and gloves it is coloured, and for which place
    int seen_[2] = {}, depths_[2] = {}, side_ = 0;     // on the way to his cell: his colours and the way of his surface
    int small_ = 0;                                    // and to the flat picture
    std::vector<float> rows_, turns_;  // his bones in this picture, for what is asked here and for the shader
    HeroBody::Sizes sizes_;
    float right_[4] = {1, 0, 0, 0}, up_[4] = {0, 1, 0, 1}, eye_[4] = {0, 0, 1, 0};
    Box box_;
    Way off_, crown_;
    int fine_ = 1;
};

}  // namespace beyond
