// The words on the buttons of a touch screen: how the letters of the picture are put together, and what longer words do to the buttons.
#include <cmath>

#include "system/touch_controls.h"
#include "tests/system_checks.h"

using namespace beyond;

namespace {

using Controls = TouchControls;

// As tools/touch_picture.py writes them, with those that these words need.
constexpr const char* kLetters = R"(# A remark
A 690 C-20 G-20 T-70
B 672
E 560
G 724
P 628 A-50
S 551
T 579 A-70
U 756 A-10
Æ 939
É 560
)";

bool near(float a, float b, float most = 0.0015f) { return std::fabs(a - b) <= most; }

TouchLetters letters() {
    TouchLetters letters;
    letters.read(kLetters);
    return letters;
}

// So wide a browser makes them, with "letter-spacing: .06em".
void check_words() {
    TouchLetters hebrew;
    hebrew.read("ת 600\nי 200\nק 600\n");
    const TouchWord bag = hebrew.write("תיק");
    check(bag.letters.size() == 3 && bag.letters[0].cell == 2 && bag.letters[2].cell == 0, "the bag on the glass reads from right to left");
    const TouchLetters all = letters();
    const TouchWord pause = all.write("Pause");
    check(near(pause.width, 3.435f) && near(all.write("BAG").width, 2.246f) && near(all.write("Status").width, 3.926f), "words are as wide as in a browser");
    check(pause.letters.size() == 5 && pause.letters[0].cell == 4 && near(pause.letters[0].middle, 0.314f), "a word begins with its first letter");
    check(near(pause.letters[1].middle, 0.628f + 0.06f - 0.05f + 0.345f), "A comes closer behind P");
    check(near(all.write("état").width, all.write("etat").width), "an accent changes nothing about that");
    check(near(all.write("Pau\u00adse").width, pause.width), "where a word may break nothing is seen");
    check(near(all.write("Pause Bag").width, pause.width + 0.26f + all.write("Bag").width), "a space");
    check(all.write("Pause").letters[4].cell == 2 && all.write("Æ").letters[0].cell == 8, "in capitals");
    check(all.write("Pausé!").letters.empty() && all.write("").letters.empty() && TouchLetters{}.write("Bag").letters.empty(), "nothing if a letter is not there");
}

float right_of(const Controls& touch, Controls::Control control) { return touch.shape(control).x + touch.shape(control).width; }

void check_buttons() {
    const TouchLetters all = letters();
    const TouchScreen screens[] = {{2400, 1080, 3, 90, 0, 90, 63}, {1080, 2400, 3, 0, 0, 0, 0}, {640, 360, 1, 0, 0, 0, 0}, {360, 640, 1, 0, 0, 0, 0}, {1280, 960, 1, 0, 0, 0, 0}};
    for (const TouchScreen& screen : screens) {
        const std::string on = " on " + std::to_string(screen.width) + "x" + std::to_string(screen.height);
        Controls english, other;
        for (Controls* touch : {&english, &other}) {
            touch->set_screen(screen);
            touch->show();
            touch->set_use(Controls::kPage);
        }
        const Controls::Shape before = english.shape(Controls::kSelect), a = english.shape(Controls::kA);
        english.name({all.write("Pause"), all.write("Bag"), all.write("Status")});
        check(near(before.x, english.shape(Controls::kSelect).x, 0.05f) && near(before.width, english.shape(Controls::kSelect).width, 0.05f), "in English nothing moves" + on);

        // The words of a language with long ones
        other.name({all.write("Pausepause"), all.write("Tasse"), all.write("État")});
        check(near(other.shape(Controls::kStart).x, english.shape(Controls::kStart).x, 0.05f) && near(right_of(other, Controls::kSelect), right_of(english, Controls::kSelect), 0.05f),
              "the gap in the middle stays" + on);
        check(other.shape(Controls::kStart).width > english.shape(Controls::kStart).width && other.shape(Controls::kStatus).width < english.shape(Controls::kStatus).width,
              "a button is as wide as its word needs it" + on);
        check(other.shape(Controls::kSelect).width < 1.25f * english.shape(Controls::kSelect).width, "a word that is too long gets smaller" + on);
        check(other.shape(Controls::kA).same(a), "the others stay" + on);

        // A button that somebody has made larger is as much larger in every language, and what is kept about it is the same
        for (Controls* touch : {&english, &other}) {
            if (screen.width < 1000 || screen.width < screen.height) break;  // there is no room for a larger one
            Controls mine = *touch;
            mine.set_use(Controls::kPlay);
            const float always = mine.shape(Controls::kSelect).width, larger = mine.wide_of(Controls::kSelect, 1.2f * always);
            check(near(larger, english.wide_of(Controls::kSelect, 1.2f * english.shape(Controls::kSelect).width), 0.11f), "a width is kept as in English" + on);
            TouchLayout layout;
            layout.places[Controls::kSelect] = mine.place_of(mine.shape(Controls::kSelect), larger);
            mine.put(false, layout);
            check(near(mine.shape(Controls::kSelect).width, 1.2f * always, 0.01f * always), "a larger button is as much larger in every language" + on);
        }

        // All letters are inside of their buttons, one behind the other, and as high as their middle
        float last = 0;
        int count = 0;
        for (const Controls::Piece& piece : other.pieces(0)) {
            if (!piece.light) continue;
            count++;
            const float middle = piece.x + piece.width / 2, capitals = piece.y + piece.height * (30 - 10) / 40;
            bool inside = false;
            for (const Controls::Control control : {Controls::kSelect, Controls::kStart, Controls::kStatus}) {
                const Controls::Shape& shape = other.shape(control);
                if (!shape.contains(middle, capitals)) continue;
                inside = piece.x > shape.x && piece.x + piece.width < shape.x + shape.width && near(capitals, shape.y + shape.height / 2, 0.02f * shape.height);
            }
            check(inside, "letter " + std::to_string(count) + " is in its button" + on);
            check(middle > last || count == 11 || count == 16, "letter " + std::to_string(count) + " is behind the one before" + on);
            check(piece.top >= 0 && piece.left >= 0 && piece.right <= 1 && piece.place < 8, "and in the picture" + on);
            last = middle;
        }
        check_same(count, 10 + 5 + 4, "so many letters" + on);
    }
}

}  // namespace

int main() {
    check_words();
    check_buttons();
    return result();
}
