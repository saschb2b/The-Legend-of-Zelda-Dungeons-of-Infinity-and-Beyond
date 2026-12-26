// What the program did from one picture to the next. A picture that comes late says with it in log.txt what everybody had to wait for.
//
// Whoever has done something that can take long adds it afterwards. The parts together are the whole time but for what other programs and the system
// took. A work is inside of a part, and can be inside of another work: an event that draws waits for the driver.
#pragma once

#include <string>
#include <string_view>
#include <vector>

namespace beyond {

class TimeSpent {
public:
    enum Part { kSteps, kDrawing, kShowing, kParts };
    static constexpr double kShort = 0.002;  // seconds. Shorter works are not worth a name

    void add(Part part, double seconds) { parts_[part] += seconds; }
    // So long a part was busy with this.
    void add(Part part, std::string_view work, double seconds);
    double on(std::string_view work) const;  // 0 if it was short
    // Without what brings the picture to the display, which waits for that.
    double work() const { return parts_[kSteps] + parts_[kDrawing]; }
    // After every picture
    void clear();

    // "drawing 205: shader relief 198; steps 30: Step of oLink 24" in milliseconds, if that picture came so many seconds after the one before. What
    // took most comes first, and whatever took less than a tenth is left out. Empty for a picture that was hardly late.
    std::string text(double passed) const;

private:
    struct Work {
        Part part;
        std::string name;
        double seconds;
    };
    double parts_[kParts] = {};
    std::vector<Work> works_;
};

}  // namespace beyond
