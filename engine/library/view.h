// The HD-2D view chooses by itself how much work a picture may be (view/quality_choice.h). The program keeps the result with the
// game's settings: options.ini, [Display], HD2DMeasured="QUALITY SCALE FINE", see QualityChoice::Found.
#pragma once

namespace beyond {

struct Engine;

// At the start: begins to measure, and with what suited the last time.
void recall_quality(Engine& engine);
// After every picture. Writes only if there is something new, and tells the log what is drawn now.
void keep_quality(Engine& engine);

}  // namespace beyond
