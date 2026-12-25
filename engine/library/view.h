// The HD-2D view chooses by itself how much work a picture may be (view/quality_choice.h). The program keeps the result with the
// game's settings: options.ini, [Display], HD2DMeasured="QUALITY SCALE FINE RESTS", see QualityChoice::Found.
#pragma once

namespace beyond {

struct Engine;

// At the start: begins to measure, and with what suited the last time.
void recall_quality(Engine& engine);
// After every picture: tells the log what is new.
void tell_quality(Engine& engine);
// Writes what is new. That can take a second where the disk is busy, so this belongs where nobody plays.
void keep_quality(Engine& engine);

}  // namespace beyond
