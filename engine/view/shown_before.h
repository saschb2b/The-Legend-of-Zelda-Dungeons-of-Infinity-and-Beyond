// What effects show for one picture only, like the light around a shot, is made anew for the next one and has no past of its own. This finds out what
// of it is the same as in the last step, and how far it came from there, for pictures between the two (between.h): the same watcher has shown it, as
// the same one of its things, and in the same shape.
#pragma once

#include <cstddef>
#include <vector>

#include "view/particle_drawing.h"
#include "view/particles.h"

namespace beyond {

class ShownBefore {
public:
    using Piece = ParticleDrawing::Piece;

    void clear();
    // Before the next step
    void begin();
    // Everything since the last call was shown by this one of the game's things, or 0. What is of nobody is always something new.
    static constexpr int kNobody = -1;
    void belongs(int id, const std::vector<Particle>& shown, const std::vector<Piece>& pieces);
    // When all is there, so many steps after the last time. Of particles it says how far they came, unless they know that by themselves.
    void learn(std::vector<Particle>& shown, const std::vector<Piece>& pieces, int passed);
    // One of these pieces as it was so many steps ago
    Piece before(const Piece& piece, size_t number, float steps) const;
    size_t memory() const;

private:
    struct Tag {
        int id = 0, number = 0;  // whose, and which one of theirs
    };
    static void tag(int id, size_t count, std::vector<Tag>& tags);
    static size_t find(const Tag& tag, size_t at, const std::vector<Tag>& tags);  // or their number

    std::vector<Tag> shown_, last_shown_, pieces_, last_pieces_;
    std::vector<Particle> particles_;  // of the last step
    std::vector<Piece> were_, are_;    // the pieces of the last step and of this one
    std::vector<int> from_;            // which of the last ones each of them was, or -1
    int passed_ = 1;
};

}  // namespace beyond
