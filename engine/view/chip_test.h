// How fast a graphics chip is, before there is anything of the game to draw. The first start of a phone waits for the original game, and meanwhile this draws
// a small picture of our own again and again, where nobody sees it, and says which quality the chip should have time for. How long the title really takes is
// measured all the same when it is there (quality_choice.h).
//
// A pixel of the picture asks for about what one of the relief does: arithmetic, and now and then a texture. As many lie over each other as it takes for some
// thousandths of a second, so a chip of any speed is soon known and none holds up the page that stands there. The chip has to be awake (steady_time.h).
//
//   test.start(graphics);
//   while (!test.is_known()) test.work(seconds, window);     between two pictures of somebody else
//   test.best_for(window);
//   test.stop();
#pragma once

#include <string>
#include <vector>

#include "draw/graphics.h"
#include "view/fitting.h"
#include "view/quality.h"
#include "view/steady_time.h"

namespace beyond {

class ChipTest {
public:
    // False if the chip does not take the shader.
    bool start(Graphics& graphics);
    void stop();
    // Goes on for about so many seconds. The rest of the present picture's time the chip has something to do that nobody waits for, or it would fall asleep.
    // What is hopeless in such a window is known at once.
    void work(double seconds, const Size& window);
    bool is_known() const { return each_ > 0; }

    // The best quality that there should be time for in such a window, however a phone is turned. More than the full one nobody finds out like this.
    Quality best_for(const Size& window) const { return best_for(each_, window); }

    // The same as plain numbers, for tests: `each` are the seconds for a million pixels of the picture. And what one of the title with so many pixels should
    // take.
    static double takes(double each, Quality quality, double pixels);
    static Quality best_for(double each, const Size& window);
    // Whether a chip that seems to need so long has time for the smallest quality at most, however awake it gets. One that sleeps takes up to four times as
    // long as it can, and here it may be twice that.
    static bool is_hopeless(double each, const Size& window) { return best_for(each / 8, window) == Quality::kSmallest; }
    // So many layers took so long, and three times as many. Whether that says nothing yet, because waiting hides the work.
    static bool is_too_little(double one, double several);
    double each() const { return each_; }

private:
    double draw(int layers, bool waits);
    double find_each(std::vector<double> one, std::vector<double> several) const;

    Graphics* graphics_ = nullptr;
    int shader_ = -1, canvas_ = 0, picture_ = 0;
    int layers_ = 1;         // so many of the picture, and three times as many, are compared
    std::vector<double> one_, several_;  // seconds that they took
    SteadyTime time_;        // whether the chip is awake
    double each_ = 0;
};

}  // namespace beyond
