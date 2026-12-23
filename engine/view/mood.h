// How the light of every floor looks: its colours, and what is in the air.
#pragma once

namespace beyond {

struct Colour {
    float red = 0, green = 0, blue = 0;
};
inline Colour operator*(const Colour& colour, float by) { return {colour.red * by, colour.green * by, colour.blue * by}; }
inline Colour operator+(const Colour& a, const Colour& b) { return {a.red + b.red, a.green + b.green, a.blue + b.blue}; }

// Only numbers of the same kind, so that two moods can be mixed.
struct Mood {
    Colour ambient, key;         // light from everywhere, and from one side
    Colour room;                 // from the middle of a room without lamps
    Colour back;                 // the glow that a room stands in
    Colour haze;                 // at the far end
    float haze_strength;
    Colour beams;                // that fall in from above
    float beam_strength;
    Colour darker, brighter;     // what the finished picture is multiplied with, where it is dark and where it is bright
    float stones;                // how much the drawn stones stand out
    float gloss;                 // how much everything shines in the main light
    float polish;                // of the floor, which mirrors what stands on it
    float water;                 // 1 where a floor that looks like water is some. Pools are it everywhere
    float leaves, clouds;        // that move through the main light
    float panes;                 // light through windows
    float wind, mist;
    float glow, corners, saturation, halo;
};

const Mood& mood_of(int floor);   // the game's number, 0 to 13
Mood mood_of_a_boss(int floor);
Mood mood_of_a_camp(int floor);   // the room behind a floor in which the game saves
const Mood& mood_of_the_rain();   // the night in front of the castle
const Mood& mood_of_a_house();
Mood mood_without_light(bool house);  // of the smallest quality, for which only the numbers of the finished picture count

Mood mix(const Mood& a, const Mood& b, float part);

}  // namespace beyond
