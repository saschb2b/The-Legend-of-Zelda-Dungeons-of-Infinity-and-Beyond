// The HD-2D view chooses by itself how much work a picture may be (view/quality_choice.h). The program keeps the result with the
// game's settings: options.ini, [Display], HD2DMeasured="QUALITY SCALE FINE RESTS ALONE WAY", see QualityChoice::Found.
#pragma once

#include "script/value.h"
#include "view/quality_choice.h"

namespace beyond {

struct Engine;
class Ini;
class HdView;

// Of several heroes each has a view (app/split.h). This is the one whose picture is drawn now, which the scripts ask then. nullptr for the first one.
extern HdView* shown_view;

// "High": its name in the options, in the language of the player. The log has HdView::name_of.
Value quality_name(Engine& engine, Quality quality);

// A previous measurement in the display settings, or scale zero if it no longer counts.
QualityChoice::Found measured_quality(const Ini& settings);

// At the start: begins to measure, and with what suited the last time. Gives whether that is known, or the player has chosen.
bool recall_quality(Engine& engine);
// After every picture: tells the log what is new.
void tell_quality(Engine& engine);
// Writes what is new. That can take a second where the disk is busy, so this belongs where nobody plays. `leaves`: somebody else covers the program now, and
// it may never come back.
void keep_quality(Engine& engine, bool leaves = false);

}  // namespace beyond
