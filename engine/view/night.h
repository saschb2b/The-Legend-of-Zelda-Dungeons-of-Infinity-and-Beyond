// The night in front of the castle: clouds that travel before the moon, and lightning.
//
// The game has a stroke whenever it likes, one to three steps long, and counts down to the next one. So this view knows when it comes: it
// flickers behind the clouds before it. Its light fades for a third of a second, longest in the clouds and far away, and then the eye has to
// get used to the dark again. No stroke is added.
//
// Plain numbers, so it can be tested by itself.
#pragma once

namespace beyond {

class Night {
public:
    // Before a picture, so many steps after the last one. `wait` is how many are left until the next stroke, -1 if none is coming, and `strikes`
    // whether there is one now.
    void update(int wait, bool strikes, int passed = 1, float strength = 1);
    void clear() { *this = {}; }

    bool strikes() const { return since_ == 0; }  // the game has a stroke now
    float flash() const { return flash_; }        // its light, from 0 to 1
    float glow() const { return glow_; }          // that in the clouds, from 0 to 1
    float eye() const { return eye_; }            // how much one sees: 1 when one is used to the dark
    float calm() const { return calm_; }          // how much of the moon is there again. None as long as there is another light in the sky
    int strokes() const { return strokes_; }      // so many there have been. Every one comes from elsewhere
    float aside() const { return aside_of(strokes_); }  // In the sky over the castle the last one is there, from -1 in the west to 1,
    float next_aside() const { return aside_of(strokes_ + 1); }  // and there the next one will be

    // How far the clouds are open: below -2 nothing of the moon comes through, above 2 all of it. `time` counts the steps as in the
    // shaders, where it begins anew after 100000.
    static float sky(float time);
    static float brightness(float sky);  // of what one sees in puddles then, from 0 to 1
    // Lightning so far away that one only sees it light up the clouds, for who is inside, so many steps after it has begun: it swells twice, a second from one to the
    // other and the later one stronger, and runs out. All of that takes nearly three seconds, and it never flickers. From 0 to 1. Rare knows when it comes (rare.h).
    static constexpr int kFarLasts = 166;
    static float far(int age);
    // How much of the moon comes through at a place, from 0 to 1. The shaders work out the same (kNight in night_shaders.h): whoever
    // changes one changes the other.
    static float moon(float x, float y, float time, float sky);

private:
    static float aside_of(int stroke);
    float flash_ = 0, glow_ = 0, eye_ = 1, calm_ = 1;
    int strokes_ = 0;
    int since_ = -1;  // steps since the end of the last stroke, 0 in one, -1 before the first
};

}  // namespace beyond
