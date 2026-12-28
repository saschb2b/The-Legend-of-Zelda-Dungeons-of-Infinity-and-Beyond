// What time it is in the village, and what weather: where the sun and the moon stand, the colours of their light, of the sky and of the air, how dark and how
// wet it is there.
//
// The clock is that of the adventure (NovaHours.gml). It begins at midnight, in the storm, and an hour here is six minutes of playing. So whoever hurries
// comes at first light, most people in the morning, and while they go from shop to shop the shadows wander. It is only a look: no shop closes, and nobody
// says a word about it.
//
// Whoever wants to know asks `Lighting::hour()`. On every other floor it is always noon on a dry day, and then all of this is as it was before there were
// hours, to the last bit.
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include "view/mood.h"
#include "view/room_shade.h"

namespace beyond {

struct Hour {
    double adventure = 0, date = 0;  // the same inputs that choose showers, for the clouds between them. Day zero begins in the forest
    float clock = 12;       // from 0 to 24
    bool winter = false;    // snow lies there: the sun stays lower, and what falls is snow
    // What lights the land. It comes up on the right and goes down on the left, over the far end of the picture, because shadows fall towards us.
    struct Orb {
        float way[3] = {0, 0, 1};  // to where it stands: to the right, down in the picture and up. 1 long, and below the hills the last one is below 0
        Colour colour;             // its light, whose strongest part is 1,
        float much = 0;            // and how much of that gets here, from 0 to 1
    };
    Orb sun, moon;
    // The sky, for who sees it: above, low over the hills, and what the sun adds around itself. All of them are as bright as they look beside a floor in the
    // light of the same hour, before the lens makes a picture of it (Mood::exposure)
    Colour zenith, horizon, glow;
    float stars = 0;        // from 0 to 1
    float clouds = 0;       // how much of the sky has some
    Colour air;             // what is far away gets that colour
    float mist = 0;         // that lies over water and between the houses, from 0 to 1
    float dark = 0;         // 0 by day and 1 at night: lamps burn, and what glows by itself comes out
    float awake = 0;        // so many of all windows are lit, from 0 to 1. By day nobody needs a lamp for that, but against a shower
    float rain = 0;         // how hard, from 0 to 1. In winter that is how much it snows, beside the few flakes that always fall there
    float wet = 0;          // from 0 to 1. Snow is never wet
};

// So many `hours` have gone by since the midnight on which an adventure began, and `number` is which one that is: some have a shower now and then. 0 never has
// one, and -14 has one that begins at 14:00 on every day (for tests).
Hour hour_at(double hours, double number = 0, bool winter = false);

// Whether there is a light behind a window then, from 0 to 1. Whoever `sleeps` longest, from 0 to 1, goes to bed first and lights it last (House::sleeps).
float light_behind_window(const Hour& hour, float sleeps);

// How low the sun stands, from 0 while it is high in the sky to 1 on the hills and below them.
float low_sun(const Hour& hour);

// How much of the light above them the clouds of a shower take away, from 0 to 1.
float grey_of(const Hour& hour);

// The light that lies on whatever one can lift, cut or open there, and not on what is around it. So it is found at night, in a shower and in the long shadows of
// a low sun as easily as at noon: most of it comes from `above`, and a little is `everywhere`. In a house it is that of the lamps. What has `grown` needs less.
// Much light on a pale thing is held back (spare and limited), so on its upper edge that thing itself is `lighter`, and has so much `more` of its own colour.
struct OnThings {
    Colour above;
    float everywhere = 0, lighter = 0, more = 0;
};
OnThings light_on_things(const Hour& hour, bool in_house, bool grown);

// Where more water than this has collected, from 0 to 1 (Rings::pool_at), it covers the stones of the ground.
float puddles_from(const Hour& hour);

// What the light of noon is at that hour, for a place under the open sky.
Mood at_hour(const Mood& noon, const Hour& hour);
// The main light and that from everywhere outside, beside what they are at noon: both 1 then.
struct LightThere {
    Colour key, around;
};
LightThere light_beside_noon(const Hour& hour);
// The same for mist right before the lens (fringe.h), which has the colour of the air behind it. And how much brighter it is outside than under a roof: 1 by day, 0 at
// night, when lamps burn in the houses.
Colour mist_beside_noon(const Hour& hour);
float outshines(const Hour& hour);
// How the light of the sun falls then, or that of the moon, if it falls like this at noon. Between the two of them the sky is all that shines: then shadows are
// short and soft, and while nobody sees them they turn around.
Slant at_hour(const Slant& noon, const Hour& hour);

}  // namespace beyond
