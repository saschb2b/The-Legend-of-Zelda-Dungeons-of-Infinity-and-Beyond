#include "view/body_cuts.h"

#include <algorithm>
#include <array>
#include <utility>

#include "view/globe_shards.h"
#include "view/pots.h"
#include "view/pumpkin_form.h"
#include "view/pumpkin_shards.h"
#include "view/skull_shards.h"
#include "view/snow_globes.h"

namespace beyond {

Vector turning_point(Breaks what, int which) {
    if (what == Breaks::kPumpkin) return {PumpkinForm::kX, PumpkinForm::kY, PumpkinForm::of(which).middle()};
    // Glass does not count for whoever throws it: it turns around what stands in it (BodyCuts::globe_of).
    if (what == Breaks::kGlobe) return {kGlobeMiddle.x, kGlobeMiddle.y - 0.1, std::array{6.0, 4.7, 5.2, 3.9}[static_cast<size_t>(which % BodyCuts::kGlobes)]};
    return what == Breaks::kSkull ? Vector{kSkullX, kSkullY, kSkullMiddle} : Vector{kPotX, kPotY, PotLine::profile().middle};
}

Shell wall_of(Breaks what, int which) { return what == Breaks::kPumpkin ? pumpkin_rind(which) : what == Breaks::kGlobe ? globe_glass() : skull_wall(); }

ShellCut cut_of(Breaks what, int which, bool fine) { return what == Breaks::kPumpkin ? pumpkin_cut(which, fine) : what == Breaks::kGlobe ? globe_cut(fine) : skull_cut(which, fine); }

void BodyCuts::open(bool fine) {
    if (fine != fine_) clear();
    fine_ = fine;
}

void BodyCuts::clear() {
    shell_ = {};
    shell_of_ = -1;
    cuts_ = {};
}

void BodyCuts::expect(Breaks what, int which) {
    if (what != Breaks::kSkull) cuts_[static_cast<size_t>(number_of(what, which))].is_expected = true;
    else for (int way = 0; way < kSkulls; way++) cuts_[static_cast<size_t>(way)].is_expected = true;
}

// One piece of it, or the wall that all of them come from
void BodyCuts::cut_next(int number) {
    Cut& cut = cuts_[static_cast<size_t>(number)];
    const Breaks what = number < first_of(Breaks::kPumpkin) ? Breaks::kSkull : number < first_of(Breaks::kGlobe) ? Breaks::kPumpkin : Breaks::kGlobe;
    const int which = number - first_of(what), shell_of = what == Breaks::kPumpkin ? number : first_of(what);
    if (shell_of_ != shell_of) {
        shell_ = wall_of(what, which);
        shell_of_ = shell_of;
        return;
    }
    const ShellCut how = cut_of(what, which, fine_);
    Shard made = cut_shell(shell_, how, cut.next++);
    if (what == Breaks::kGlobe && cut.next == 1) made = globe_foot(made);
    if (!made.faces.empty()) cut.pieces.push_back(std::move(made));
    cut.is_done = cut.next == how.seeds.size();
    if (!cut.is_done) return;
    // What was in it
    if (what == Breaks::kPumpkin) cut.pieces.push_back(pumpkin_candle(which));
    if (what == Breaks::kGlobe) for (Shard& figure : globe_figures(which % 2, which >= 2)) cut.pieces.push_back(std::move(figure));
}

bool BodyCuts::go_on() {
    const auto next = std::find_if(cuts_.begin(), cuts_.end(), [](const Cut& cut) { return cut.is_expected && !cut.is_done; });
    const bool has_more = next != cuts_.end();
    if (has_more) cut_next(static_cast<int>(next - cuts_.begin()));
    else if (shell_of_ >= 0) shell_ = {}, shell_of_ = -1;
    else return false;
    for (Cut& cut : cuts_) cut.is_expected = false;
    return true;
}

std::vector<Shard> BodyCuts::take(Breaks what, int which) {
    const int number = number_of(what, which);
    const Cut& cut = cuts_[static_cast<size_t>(number)];
    while (!cut.is_done) cut_next(number);
    return cut.pieces;
}

}  // namespace beyond
