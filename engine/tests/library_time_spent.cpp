// What a late picture says about the work that held it up: library/time_spent.h.
#include "library/time_spent.h"

#include "tests/system_checks.h"

using namespace beyond;

int main() {
    TimeSpent spent;
    check_same(spent.text(0.2), "elsewhere 200", "nothing of it was ours");

    spent.add(TimeSpent::kSteps, 0.030);
    spent.add(TimeSpent::kSteps, "Step of oLink", 0.024);
    spent.add(TimeSpent::kSteps, "memory", 0.001);
    spent.add(TimeSpent::kDrawing, 0.200);
    spent.add(TimeSpent::kDrawing, "driver", 0.0305);
    spent.add(TimeSpent::kDrawing, "rooms", 0.050);
    spent.add(TimeSpent::kDrawing, "shader relief", 0.090);
    spent.add(TimeSpent::kShowing, 0.004);
    check_same(spent.text(0.240), "drawing 200: shader relief 90, rooms 50, driver 31; steps 30: Step of oLink 24", "what took most comes first");
    check_same(spent.text(0.600), "elsewhere 366; drawing 200: shader relief 90", "beside other programs, and without what is little");
    check(spent.on("rooms") == 0.050 && spent.on("memory") == 0, "and one work can be asked for");
    check_same(spent.text(0.049), "", "a picture that is hardly late");

    spent.clear();
    spent.add(TimeSpent::kSteps, 0.050);
    spent.add(TimeSpent::kSteps, "driver", 0.020);
    spent.add(TimeSpent::kSteps, "driver", 0.025);
    spent.add(TimeSpent::kDrawing, 0.050);
    spent.add(TimeSpent::kDrawing, "driver", 0.030);
    check_same(spent.text(0.1), "steps 50: driver 45; drawing 50: driver 30", "twice in one part, and in another one");
    return result();
}
