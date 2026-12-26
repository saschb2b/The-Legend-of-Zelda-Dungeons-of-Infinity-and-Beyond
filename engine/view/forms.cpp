#include "view/forms.h"

#include <algorithm>
#include <cmath>

namespace beyond {

namespace {

constexpr Solid box(Matter::Kind matter, int right, int front, int foot, int high = 0) {
    Solid part;
    part.body = Solid::kBox;
    part.matter = matter;
    part.right = static_cast<uint8_t>(right);
    part.front = static_cast<uint8_t>(front);
    part.foot = static_cast<uint8_t>(foot);
    part.high = static_cast<uint8_t>(high);
    return part;
}

constexpr Solid ball(Matter::Kind matter, int left, int right, int top, int front, int foot) {
    Solid part;
    part.body = Solid::kBall;
    part.matter = matter;
    part.left = static_cast<uint8_t>(left);
    part.right = static_cast<uint8_t>(right);
    part.back = part.top = static_cast<uint8_t>(top);
    part.front = static_cast<uint8_t>(front);
    part.foot = static_cast<uint8_t>(foot);
    return part;
}

constexpr Solid lower(Solid part, int top) {
    part.back = part.top = static_cast<uint8_t>(top);
    return part;
}

constexpr Form shaped(const char* object, int size, ThingShape shape, int foot = 16, int frame = -1, uint8_t flags = 0) {
    Form form;
    form.object = object;
    form.width = form.height = static_cast<uint8_t>(size);
    form.flags = flags;
    form.shape = shape;
    form.foot = static_cast<uint8_t>(foot);
    form.frame = static_cast<int8_t>(frame);
    return form;
}
constexpr Form pot(int frame, ThingShape shape) {
    Form form = shaped("oPot", 16, shape, 13, frame);
    form.numbered = true;
    return form;
}
// A bush, or flowers, which are the other frame of the same sprite (plants.h)
constexpr Form plant(int frame) {
    Form form;
    form.object = "oBush";
    form.width = form.height = 16;
    form.parts[0] = ball(Matter::kLeaves, 0, 16, 0, 7, 15);
    form.frame = static_cast<int8_t>(frame);
    return form;
}
constexpr Form with_height(Form form, int height) {
    form.height = static_cast<uint8_t>(height);
    return form;
}
// Each has a body of its own (village_signs.h).
constexpr Form sign(int frame) { return with_height(shaped("oStoreSign", 32, ThingShape::kStoreSign, 24, frame), 24); }
constexpr Form rock(int frame) { return shaped("oGemRock", 16, ThingShape::kGemRock, 16, frame); }  // with other gems
constexpr Form door(int frame) { return shaped("oHouseDoor", 16, ThingShape::kHouseDoor, 16, frame); }
// What stands in the hall of the arcade (arcade_shapes.h)
constexpr Form in_hall(int width, int height, ThingShape shape) { return with_height(shaped("oNovaArcade", width, shape, height), height); }

}  // namespace

const Form kFormTable[kForms] = {
    pot(0, ThingShape::kPot),
    pot(1, ThingShape::kSkull),
    pot(2, ThingShape::kSnowmanGlobe),
    pot(3, ThingShape::kTreeGlobe),
    plant(kFlowersFrame),
    plant(-1),
    with_height(shaped("oOrb", 14, ThingShape::kOrb, 13), 13),
    shaped("oRodCharger", 10, ThingShape::kEye, 10),
    rock(0), rock(1), rock(2), rock(3), rock(4), rock(5), rock(6), rock(7), rock(8), rock(9),
    shaped("oKeyBlock", 16, ThingShape::kKeyBlock, 16, 0),
    shaped("oKeyBlock", 16, ThingShape::kKeyBlock, 16, 1),
    shaped("oCrystalSwitch", 16, ThingShape::kSwitch),
    shaped("oFloorSwitch", 16, ThingShape::kKnob, 16, 0),
    shaped("oFloorSwitch", 16, ThingShape::kKnob, 16, 1),
    with_height(shaped("oItem_Treasure", 16, ThingShape::kNone, 16), 16),  // their bodies are in chest.h
    with_height(shaped("oTreasureLarge", 32, ThingShape::kNone, 24), 24),
    shaped("oItem_TreasureBlock", 16, ThingShape::kBlock),
    shaped("oPushBlock", 16, ThingShape::kBlock),
    shaped("oSpikeBlock", 16, ThingShape::kSpikes),
    shaped("oEnemy_MovingSpikeBlock", 16, ThingShape::kSpikes),
    shaped("oEnemy_Guru_Bar", 16, ThingShape::kBlock),
    shaped("oTorch", 16, ThingShape::kTorch, 16, -1, kFlames),
    shaped("oEnemy_Medusa", 16, ThingShape::kMedusa),
    shaped("oEnemy_Cannon", 16, ThingShape::kCannon),
    with_height(shaped("oEnemy_Beamos", 16, ThingShape::kBeamos, 32), 32),
    {"oBook", 14, 16, 0, {box(Matter::kVarnish, 14, 13, 16)}},
    shaped("oSaveTent", 32, ThingShape::kTent, 31),
    shaped("oSaveTentFire", 16, ThingShape::kFirewood),
    shaped("oSign", 16, ThingShape::kSign),
    with_height(shaped("oPopMachine", 24, ThingShape::kPopMachine, 40), 40),
    with_height(shaped("oClawMachine", 24, ThingShape::kClawMachine, 43), 43),
    with_height(shaped("oPoolTable", 30, ThingShape::kPoolTable, 43), 43),
    with_height(shaped("oArcades", 24, ThingShape::kCabinet, 40), 40),
    with_height(shaped("oArcades", 23, ThingShape::kPokerCabinet, 47), 47),
    shaped("oArcades", 32, ThingShape::kTelevision, 32),
    sign(0), sign(1), sign(2), sign(3), sign(4), sign(5), sign(6), sign(7), sign(8), sign(9),
    door(0), door(1), door(2),
    in_hall(24, 56, ThingShape::kPinball),
    in_hall(32, 48, ThingShape::kRacer),
    in_hall(20, 22, ThingShape::kRacerSeat),
    in_hall(80, 54, ThingShape::kDanceStage),
    in_hall(16, 44, ThingShape::kBallRain),
    in_hall(44, 38, ThingShape::kRoundTable),
    in_hall(26, 26, ThingShape::kSmallTable),
    in_hall(12, 14, ThingShape::kStool),
    in_hall(104, 46, ThingShape::kPrizes),
    in_hall(14, 28, ThingShape::kFairyPost),
    with_height(shaped("oNovaArcadePorch", 28, ThingShape::kArcadePorch, 22), 22),
};

int Form::count_parts() const {
    int count = 0;
    while (count < kParts && parts[count].right) count++;
    return count;
}

int Form::rows() const {
    int lowest = foot;
    for (int i = 0; i < count_parts(); i++) {
        if (!parts[i].on) lowest = std::max<int>(lowest, parts[i].foot);
    }
    return lowest;
}

Form form_with_price(const Form& form) {
    constexpr int kBelow = 16;
    Form wide = form;
    for (int i = 0; i < form.count_parts(); i++) {
        wide.parts[i].left = static_cast<uint8_t>(form.parts[i].left + Form::kAside);
        wide.parts[i].right = static_cast<uint8_t>(form.parts[i].right + Form::kAside);
    }
    wide.aside = Form::kAside;
    wide.width = static_cast<uint8_t>(form.width + 2 * Form::kAside);
    wide.height = static_cast<uint8_t>(form.rows() + kBelow);
    wide.below = kBelow;
    return wide;
}

// The frame lies on the floor, and the block stands in it.
Form form_of_ring(int wide, int deep, bool first, bool last, int raised) {
    const int back = first ? 0 : 4, front = deep + 4 + (last ? 0 : 2), rows = last ? deep + 7 : front;
    Form form;
    form.width = static_cast<uint8_t>(wide);
    form.height = static_cast<uint8_t>(rows);
    const int edge = last ? rows : deep + 4;
    Solid& frame = form.parts[0];
    frame.body = Solid::kFlat;
    frame.right = static_cast<uint8_t>(wide);
    frame.back = frame.top = static_cast<uint8_t>(back);
    frame.front = frame.foot = static_cast<uint8_t>(edge);
    Solid& block = form.parts[1];
    block = lower(box(Matter::kStone, wide - 2, front - raised, front, 1 + 2 * raised), 4 - raised);
    block.left = 2;
    return form;
}

Form form_of_cart(bool across, const MineCart& cart) {
    return with_height(shaped("", 16, across ? ThingShape::kCartAcross : ThingShape::kCartAlong, 20, cart.number()), 20);
}

Form form_of_eye(int step) { return shaped("", 8, ThingShape::kBeamosEye, 8, step); }
Form form_of_gate_post() { return with_height(shaped("", 7, ThingShape::kGatePost, 16), 16); }
Form form_of_rod(int which) { return with_height(shaped("", 16, ThingShape::kRod, 17, which), 17); }

Form form_of_roller(int wide, int deep, double rolled, int frame) {
    constexpr double kQuarter = 5.3 * 1.5708;  // of the way around it
    Form form;
    form.width = static_cast<uint8_t>(wide);
    form.height = form.foot = static_cast<uint8_t>(deep);
    form.shape = ThingShape::kRoller;
    form.frame = static_cast<int8_t>(frame);
    // Its spikes are counted from the front over the top, or from the top to the right.
    const double turned = rolled / kQuarter * (wide >= deep ? -1 : 1);
    form.turned = static_cast<uint8_t>((turned - std::floor(turned)) * Form::kTurns) % Form::kTurns;
    return form;
}

}  // namespace beyond
