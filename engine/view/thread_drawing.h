// Shows threads (threads.h) in the light that is there: strands of dust and sand as pieces with a shader of their own (thread_shaders.h), and what is single
// as particles.
#pragma once

#include <vector>

#include "view/particle_drawing.h"
#include "view/particles.h"
#include "view/quality.h"
#include "view/threads.h"

namespace beyond {

class Lighting;
class TiltedCamera;

struct ThreadsNow {
    const TiltedCamera& camera;
    const Lighting& lighting;
    double time = 0;  // counts the steps
    Quality quality = Quality::kBest;
};
// Adds what one sees of it in this picture.
void add_thread(const Thread& thread, const ThreadsNow& now, std::vector<Particle>& shown, std::vector<ParticleDrawing::Piece>& pieces);

}  // namespace beyond
