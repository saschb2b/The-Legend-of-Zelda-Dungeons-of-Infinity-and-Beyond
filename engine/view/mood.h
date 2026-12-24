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
    float exposure;              // how bright all of it is
    float gloss;                 // how much everything shines
    float polish;                // of the floor, which mirrors what stands on it
    float leaves, clouds;        // that move through the main light
    float panes;                 // light through windows
    float wind, mist;
    float glow, corners, saturation, halo;
    float night = 0;             // how much of its own colour everything loses that no lamp lights
};

const Mood& mood_of(int floor);   // the game's number, 0 to 13
Mood mood_of_a_boss(int floor);
Mood mood_of_a_camp(int floor);   // the room behind a floor in which the game saves
const Mood& mood_of_the_rain();   // the night in front of the castle, where the moon breaks through the clouds,
const Mood& mood_of_a_stroke();   // and as lightning shows it
const Mood& mood_of_the_title();  // a clearer night, in which the meadow is still green
const Mood& mood_of_a_house();

Mood mix(const Mood& a, const Mood& b, float part);

}  // namespace beyond
