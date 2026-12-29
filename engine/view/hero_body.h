// The body of a hero of our own, which the view draws where the game draws its hero: his form, his bones and his movements. All of it comes out of one
// file, game/models/heroes/NAME.glb, which Blender opens, too. tools/models/hero/pack.py writes it. Its numbers are pixels of the game: x to his
// left, y up and z ahead of him, with 0 between his feet.
#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "core/bytes.h"
#include "draw/graphics.h"
#include "view/vector.h"

namespace beyond {

struct Quaternion {
    float x = 0, y = 0, z = 0, w = 1;
};
Quaternion operator*(const Quaternion& after, const Quaternion& before);  // both turns, one after the other
Quaternion between(const Quaternion& from, const Quaternion& to, float part);
inline Quaternion back(const Quaternion& turn) { return {-turn.x, -turn.y, -turn.z, turn.w}; }

// Where all bones are, each from the one that it hangs on.
struct HeroPose {
    struct Bone {
        Quaternion turn;
        float at[3] = {};
        float size = 1;
    };
    std::vector<Bone> bones;
};

class HeroBody {
public:
    static constexpr int kMostBones = 44;  // The shader has room for so many (hero_shaders.h),
    static constexpr int kCarry = 3;       // and so many of them carry a corner.

    struct Bone {
        std::string name;
        int parent = -1;
        float at[3] = {}, from[3] = {};  // where it is at rest, and from its parent
        float low[3], high[3];           // what hangs on it lies between these, from its joint. Nothing: low is above high
    };
    // The middle of an eye at rest and where it looks. The flat view marks them, or its large pixels would lose them.
    struct Eye {
        float at[3], way[3];
    };
    struct Movement {
        std::string name;
        float seconds = 0;
        float ahead = 0;     // so far he goes in one round of it, 0 for one that he does not go in
        float looks = 1;     // how far he may turn his face to who plays, from 0 to 1
        float holds = 0;     // 1 if his hands are at his hat meanwhile and go wherever that is turned
        bool loops = false;
        int moments = 0;     // that it knows,
        std::vector<float> when;  // and which ones, from 0 to 1. The quicker he is, the closer they are.
        // What his face shows in it from a moment on (hero_face.h), if it says so
        struct Shown {
            float from = 0;
            std::string right, left, mouth;
        };
        std::vector<Shown> faces;
        const Shown* face(float part) const;  // or nullptr
        struct Track {
            int bone;
            enum What : uint8_t { kTurn, kAt, kSize } what;
            std::vector<float> numbers;
        };
        std::vector<Track> tracks;
    };
    struct Part {
        std::string name;  // "small …": of the skin for small pictures
        uint32_t first = 0, quads = 0;
    };

    // False with a reason if it is not one that this can draw.
    bool read(Bytes file, std::string& error);
    // Of his two skins only this one stays. That for small pictures has a quarter of the corners.
    void keep_skin(bool small);

    const Movement* movement(std::string_view name) const;  // or nullptr
    std::vector<Eye> eyes;
    // From above a hat hides the face below it, so he turns it a part of the way to who plays. Less when he goes somewhere, for then he looks there. Seen from his right, and from his left.
    struct Share {
        float stands = 0.3f, goes = 0.2f;
    };
    std::array<Share, 2> shares;
    float bows = 0;  // so far he bows his head for an eye behind him, in degrees, for his hat
    // Cloth whose colour changes with what he has on: that of his picture first, then one for each level. Which cloth it is stands in the two lowest bits of the
    // picture's alpha, from 1 on.
    using Dye = std::array<float, 3>;
    std::vector<std::vector<Dye>> dyes;
    int bone(std::string_view name) const;                  // or -1
    HeroPose at_rest() const;
    // The moment of a movement, from 0 to 1.
    void pose(const Movement& movement, float part, HeroPose& to) const;
    // Bones that turn a little more than a movement has them, seen from outside: his head, and both arms when he holds his hat
    struct Turned {
        int bone = -1;
        Quaternion turn;
    };
    using View = std::array<Turned, 3>;
    // Whoever holds something on his head has his hands wherever the view turns that. `much`: 1 if he does, 0 if not
    View holding(const HeroPose& pose, const Turned& head, double much) const;
    // For every bone 3 rows of 4 numbers, which move what hangs on it from where it is at rest.
    void bend(const HeroPose& pose, std::vector<float>& rows, const View& view) const;
    // The same for the shader, as dual quaternions: for every bone how it turns, and half of the way that it goes after that. A mixture of matrices shrinks towards the joint, which wrings an arm
    // like a wet cloth and flattens a shoulder. A mixture of these keeps its distance (Kavan and others, Skinning with Dual Quaternions, 2007). Sizes are no part of them: there is one
    // for all of him and one for what hangs on each of two bones, for a blade in its sheath and a flame that flickers are never as large as they were made.
    struct Sizes {
        struct Grown {
            int bone = 0;
            float more = 0;  // 0.1: a tenth larger
        };
        float all = 1;
        std::array<Grown, 2> grown;
    };
    Sizes turns(const HeroPose& pose, const View& view, std::vector<float>& to) const;

    std::vector<Bone> bones;
    std::vector<Movement> movements;
    std::vector<Part> parts;
    std::vector<Corner> corners;  // 4 for each quad. Their colours say which bones carry them, and how much each

    // Where the files of the game are read. Nobody reads one of these before somebody wants to play with him.
    using Read = std::function<bool(const std::string& path, std::vector<uint8_t>& to)>;
    static void set_files(Read read);
    static bool read_file(const std::string& path, std::vector<uint8_t>& to);
};

}  // namespace beyond
