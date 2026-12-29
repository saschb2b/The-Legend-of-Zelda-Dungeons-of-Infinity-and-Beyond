// The shadows that every lamp throws behind who moves: figures, pots, blocks and whatever else is no part of its room. What stands still is in lamp_shade.h, and the
// main light in moving_shade.h.
//
// Each falls away from where its lamp really is, so it gets wider and softer on its way, is short beside a high lamp and long beside a low one, and goes up on
// whatever stands behind. For that the canvas does not say how dark a place is but up to which height nothing of a lamp's light arrives there, as that of
// lamp_shade.h does. Every lamp has a channel of its own. So a shadow takes just the light of its lamp and leaves that of all others: two lamps give two, and
// where these cross it is darker.
#pragma once

#include <vector>

#include "draw/graphics.h"
#include "view/fire_shade.h"
#include "view/lamps.h"
#include "view/light_shares.h"
#include "view/look.h"
#include "view/rooms.h"
#include "view/shader_set.h"
#include "view/thrown_shadow.h"

namespace beyond {

class FireShadows {
public:
    FireShadows(Graphics& graphics, const ShaderSet& shaders, const RoomModels& rooms) : graphics_(graphics), shaders_(shaders), rooms_(rooms) {}

    void open(Quality quality, const Size& part);  // that of the flat pictures
    void close();
    // The two best qualities have a canvas for all of them.
    void draw(const Frame& frame);
    bool has_any() const;
    // Four pictures side by side, each of the same part of a floor as the canvas of the shadows shows: what the first four lamps have on the lower and on the
    // upper floor, and then the last four.
    int canvas() const { return canvas_; }
    static constexpr int kCoarse = 2;  // pixels of the room for one of it
    // The others lay the strongest ones onto the canvas that is set, as what takes some of all light there.
    void lay(const Frame& frame, bool upper);
    // The same at one place. What the thing with this number (of the frame's stands) throws does not count, for it asks for itself.
    ShadeOfLamps at(double x, double y, bool lower, int without = -1) const;
    // What all of them take of the light of a lamp on a floor (ThrownShadow::takes).
    float taken(int lamp, Lamps::Floors floors) const { return (floors == Lamps::kUpper ? 0 : taken_[0][lamp]) + (floors == Lamps::kLower ? 0 : taken_[1][lamp]); }
    // How much of all light at a place each lamp gives, as the shaders have it (light_up in shaders.h), and how much that is. In a room that has so much light from everywhere and from
    // above, and in one of the game. That of its windows counts as well where it lies, but that is only known for each pixel.
    struct Around {
        float everywhere = 0, main = 0, open = 1;     // brightness, and how much of the game's own light there is
        float from_fires = 0, main_from_fires = 0;    // Lighting::Room
        SunOnFloor sun;                               // and the light of its windows on this floor
    };
    struct There {
        float light = 0, by_fires = 1;                // how much light there is, and SunOnFloor::by_fires
    };
    static There find_shares(const Lamps& lamps, const Around& room, float x, float y, float floor, float (&shares)[Lamps::kMost]);
    static void find_shares(const Lighting& lighting, float x, float y, float floor, float (&shares)[Lamps::kMost]);
    // And how dark it looks where such a part of all light is missing: more than that if it is little, or it would be lost in the pattern of a floor (seen_light).
    // In a lit room it leaves nearly half of that.
    static float seen_part(float part, float open);
    // The lighter qualities have no place for eight lamps. So there a shadow takes some of all light, as much as its lamp gives to where it falls, and only the two strongest of a
    // body have one. Where a third gets as strong as the second they change softly: so much each of them `counts`, if these are their shares of the light where that body stands.
    static void find_counts(const float (&shares)[Lamps::kMost], float (&counts)[Lamps::kMost]);
    struct Taken {
        float begins = 0, ends = 0;  // beside its owner, and at its end
        float bends = 0;             // half way it is a quarter of this above the middle of these two
        float light = 0;             // so much light there is without the windows,
        float by_fires[2] = {1, 1};  // and SunOnFloor::by_fires at both ends
        bool is_seen() const;
    };
    // What of that one sees where the day comes in: from here on there is a shadow, and here all of it (light_shares.h)
    struct Limits {
        float from, all;
    };
    static Limits limits();
    static float seen_of(float taken, float by_fires);
    static constexpr float kMostTaken = 0.75f;  // so it is never black there
    static constexpr float kOfRed = 0.80f;      // The canvas has it in red, of which the shaders take that much.
    // `lit` says how much of the light of that lamp gets past what stands still, where its owner stands, half way and at its end.
    static void find_lit(const HeightMap& heights, const ThrownShadow& shadow, const LitBody& body, const Lamp& lamp, float (&lit)[3]);
    // Around the light of a window a shadow may be gone long before the light of its lamp ends. Three places say too little about such a way, so there it ends where it is gone.
    static void end_by_day(const Lamps& lamps, const Around& room, const LitBody& body, int lamp, ThrownShadow& shadow);
    static Taken find_taken(const Lamps& lamps, const Around& room, const LitBody& body, const ThrownShadow& shadow, int lamp, float share, const There& here, float counts, const float (&lit)[3]);

private:
    static constexpr int kPictures = 4, kColumns = 48, kRows = 32;  // of the outlines of figures
    static constexpr int kMost = 16;                                // shadows that the shader draws at once
    struct Cast {
        ThrownShadow shadow;
        int lamp = 0;                     // the number of the first in the picture
        int room = -1;                    // where it lies
        uint32_t begins = 0, ends = 0;    // the colours of its corners beside that body and at its end: the channel of that lamp, or how much it takes there
        uint8_t shape = 0;                // LitBody::Shape
        bool in_window = false;           // whether the shadow reaches into a room's window light
    };

    void find(const Frame& frame);
    static void leave_by_day(const Frame& frame, const Lighting::Room& room, const LitBody& body, Cast (&casts)[Lamps::kMost], bool (&falls)[Lamps::kMost]);
    void take_of_all(const Lamps& lamps, const Around& room, const LitBody& body, Cast (&casts)[Lamps::kMost], bool (&falls)[Lamps::kMost]) const;
    void find_climb(ThrownShadow& shadow, const LitBody& body) const;
    void find_bodies(const Frame& frame);
    void add_figure(const Frame& frame, const Stand& stand, LitBody& body);
    void join_boxes();
    void draw_outlines(const Frame& frame);
    void draw_all(int shader, const Cast* casts, size_t many) const;

    Graphics& graphics_;
    const ShaderSet& shaders_;
    const RoomModels& rooms_;
    Size size_;  // of one picture
    int canvas_ = 0, outlines_ = 0;
    Size part_;                           // of the room, that each picture shows
    bool is_clear_ = false;
    std::vector<LitBody> bodies_;
    std::vector<Vertex> rows_;            // the corners of the outlines
    std::vector<Cast> casts_[kPictures];
    float taken_[2][Lamps::kMost] = {};   // on the lower and the upper floor
};

}  // namespace beyond
