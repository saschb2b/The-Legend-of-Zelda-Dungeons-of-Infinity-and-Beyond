// How the light of every floor looks: its colours, and what is in the air.
#pragma once

namespace beyond {

struct Colour {
    float red = 0, green = 0, blue = 0;
};
inline Colour operator*(const Colour& colour, float by) { return {colour.red * by, colour.green * by, colour.blue * by}; }
inline Colour operator+(const Colour& a, const Colour& b) { return {a.red + b.red, a.green + b.green, a.blue + b.blue}; }
inline Colour operator-(const Colour& a, const Colour& b) { return {a.red - b.red, a.green - b.green, a.blue - b.blue}; }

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
    float leaves, clouds;        // how much of the main light trees keep that are not in the picture (boughs.h), and clouds
    float panes;                 // how much of the main light falls in through windows (windows.h),
    float wind, mist;
    float glow, corners, saturation, halo;
    float night = 0;             // how much of its own colour everything loses that no lamp lights
    // Between walls:
    float pool = 0.5f;           // and how much there is without them, in the middle of the room
    float corner = 0.5f;         // so much of the light from everywhere gets into a corner
    float thrown = 1;            // how much light comes back from the floors,
    float nets = 0;              // and how much of it has been in water, which draws bright lines on walls and floors
    Colour sun = {1, 1, 1};      // what the main light is multiplied with where it falls in through a window, beside `panes`
    Colour dusk = {1, 1, 1};     // and what the light from everywhere is where hardly any of it gets. In the open it leaves every stone its colour
    float walls = 1;             // how much more of that light is on what stands upright, which has less of all other light than a floor
    // Under the open sky:
    Colour ground = {};          // comes back from there onto what stands upright
    Colour shade = {1, 1, 1};    // has what is left of the light without the main one, for the lighter qualities, which only darken there
};

const Mood& mood_of(int floor);   // the game's number, 0 to 13
Mood mood_of_a_boss(int floor);
Mood mood_of_a_camp(int floor);   // the room behind a floor in which the game saves
const Mood& mood_of_the_rain();   // the night in front of the castle, where the moon breaks through the clouds,
const Mood& mood_of_a_stroke();   // and as lightning shows it
const Mood& mood_of_a_far_stroke();  // the same from the title's camera, where it stands behind the castle
const Mood& mood_of_a_house();
Mood mood_of_a_house_in_the_evening();  // and on the last one of the year
const Mood& mood_of_the_winter();  // in the village: a low sun over snow,
const Mood& mood_of_the_last_evening();  // and the blue hour on which the year ends there
const Mood& mood_of_the_arcade();  // the hall in the village: dusk, and in it everything that shines

Mood mix(const Mood& a, const Mood& b, float part);

}  // namespace beyond
