#include "view/forms.h"

#include <algorithm>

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

constexpr Solid from(int left, Solid part) {
    part.left = static_cast<uint8_t>(left);
    return part;
}

}  // namespace

const Form kFormTable[kForms] = {
    {"oPot", 16, 16, 0, {ball(Matter::kClay, 2, 14, 0, 6, 13)}},
    {"oBush", 16, 16, 0, {ball(Matter::kLeaves, 0, 16, 0, 7, 15)}},
    {"oBomb", 13, 14, 0, {ball(Matter::kIron, 0, 13, 0, 5, 14)}},
    {"oOrb", 14, 13, 0, {ball(Matter::kGlass, 0, 14, 0, 6, 13)}},
    {"oGemRock", 16, 16, 0, {ball(Matter::kCrystal, 1, 15, 2, 5, 15)}},
    {"oCrystalSwitch", 16, 16, 0, {ball(Matter::kCrystal, 0, 16, 0, 6, 16)}},
    {"oItem_Treasure", 16, 16, 0, {box(Matter::kGold, 16, 10, 16, 11)}},
    {"oItem_Treasure", 32, 24, 0, {box(Matter::kGold, 32, 14, 24, 17)}},
    {"oItem_TreasureBlock", 16, 16, 0, {box(Matter::kStone, 16, 11, 16, 12)}},
    {"oPushBlock", 16, 16, 0, {box(Matter::kStone, 16, 11, 16, 12)}},
    {"oSpikeBlock", 16, 16, 0, {box(Matter::kIron, 16, 12, 16, 8)}},
    {"oEnemy_MovingSpikeBlock", 16, 16, 0, {box(Matter::kSteel, 16, 12, 16, 8)}},
    {"oEnemy_Guru_Bar", 16, 16, 0, {box(Matter::kStone, 16, 11, 16, 12)}},
    // Its feet are a little wider than its bowl
    {"oTorch", 16, 16, kFlames, {from(1, box(Matter::kIron, 15, 11, 16, 10)), lower(box(Matter::kIron, 16, 14, 16, 4), 13)}},
    {"oMineCart", 16, 20, 0, {lower(box(Matter::kIron, 16, 10, 20, 14), 1)}},
    {"oBook", 14, 16, 0, {box(Matter::kVarnish, 14, 13, 16)}},
    {"oSaveTent", 32, 32, 0, {ball(Matter::kCloth, 0, 32, 0, 10, 32)}},
    {"oPopMachine", 24, 40, 0, {box(Matter::kGlaze, 24, 6, 40, 36)}},
    {"oClawMachine", 24, 43, 0, {box(Matter::kGlaze, 24, 6, 43, 36)}},
    {"oPoolTable", 30, 43, 0, {box(Matter::kCloth, 28, 38, 43, 11)}},
    {"oArcades", 24, 40, 0, {box(Matter::kGlaze, 24, 5, 40, 34)}},
    // With a stool in front of it
    {"oArcades", 23, 47, 0, {box(Matter::kGlaze, 23, 4, 31, 34), ball(Matter::kCloth, 0, 23, 31, 4, 47)}},
};

int Form::count_parts() const {
    int count = 0;
    while (count < kParts && parts[count].right) count++;
    return count;
}

int Form::rows() const {
    int lowest = 0;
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

Form form_of_roller(int wide, int deep) {
    Form form;
    form.width = static_cast<uint8_t>(wide);
    form.height = static_cast<uint8_t>(deep);
    form.parts[0] = box(Matter::kSteel, wide, deep, deep);
    form.parts[0].body = Solid::kRoll;
    return form;
}

}  // namespace beyond
