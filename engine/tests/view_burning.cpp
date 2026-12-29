// How fires burn (view/burning.h): each has a course of its own, a room with several of them stays calm, nothing flashes, and what goes through the air makes them duck.
#include <algorithm>
#include <cmath>
#include <vector>

#include "system_checks.h"
#include "view/burning.h"
#include "view/flames.h"

using namespace beyond;

namespace {

constexpr int kAround = 100000, kSecond = 60;  // steps

std::vector<float> light_of(Burning::Kind kind, int own) {
    std::vector<float> all;
    for (int time = 0; time < kAround; time++) all.push_back(Burning::course(kind, own, static_cast<float>(time)).light);
    return all;
}
float mean_of(const std::vector<float>& all) {
    double sum = 0;
    for (const float one : all) sum += static_cast<double>(one);
    return static_cast<float>(sum / static_cast<double>(all.size()));
}
// How often within one second it turns after having gone by more than a tenth of its brightest one way. Two of them are a flash: there and back.
int most_turns(const std::vector<float>& all) {
    std::vector<int> turns;
    float end = all.front();
    int way = 0, at = 0, most = 0;
    for (int time = 0; time < static_cast<int>(all.size()); time++) {
        const float now = all[static_cast<size_t>(time)];
        if (way != 0 && (now - end) * static_cast<float>(way) >= 0) {
            end = now;
            at = time;
        } else if (std::fabs(now - end) > 0.1f * std::max(now, end)) {
            if (way != 0) turns.push_back(at);
            way = now > end ? 1 : -1;
            end = now;
            at = time;
        }
    }
    size_t first = 0;
    for (size_t i = 0; i < turns.size(); i++) {
        while (turns[i] - turns[first] >= kSecond) first++;
        most = std::max(most, static_cast<int>(i - first) + 1);
    }
    return most;
}

void test_courses() {
    const struct {
        Burning::Kind kind;
        float deepest, highest, usual;  // of its light, and how far it is mostly from the middle
        const char* what;
    } known[] = {
        {Burning::kCandle, 0.78f, 1.08f, 0.03f, "a candle is calm"},
        {Burning::kWallLamp, 0.68f, 1.18f, 0.05f, "a lamp on the wall is livelier"},
        {Burning::kBowl, 0.60f, 1.25f, 0.07f, "and a bowl more than that"},
        {Burning::kBehindGlass, 0.92f, 1.04f, 0.015f, "a flame behind glass only breathes"},
        {Burning::kInHand, 0.84f, 1.08f, 0.025f, "and that in his hand hardly does more"},
    };
    for (const auto& one : known) {
        const std::vector<float> all = light_of(one.kind, 17);
        const float mean = mean_of(all);
        double spread = 0;
        for (const float light : all) spread += static_cast<double>((light - mean) * (light - mean)) / static_cast<double>(all.size());
        check(std::fabs(mean - 1) < 0.02f && *std::min_element(all.begin(), all.end()) > one.deepest && *std::max_element(all.begin(), all.end()) < one.highest, one.what);
        check(std::sqrt(spread) < static_cast<double>(one.usual), "and mostly it changes little");
        check(most_turns(all) <= 3, "nothing flashes twice in a second");
    }
}

// Two fires side by side go their own ways.
void test_alone() {
    const int left = Burning::own_at(100, 40), right = Burning::own_at(110, 40);
    check(left != right, "two bowls side by side have different numbers");
    const std::vector<float> one = light_of(Burning::kBowl, left), other = light_of(Burning::kBowl, right);
    const float middle = mean_of(one), its = mean_of(other);
    double both = 0, first = 0, second = 0;
    for (size_t i = 0; i < one.size(); i++) {
        const double a = static_cast<double>(one[i] - middle), b = static_cast<double>(other[i] - its);
        both += a * b;
        first += a * a;
        second += b * b;
    }
    check(std::fabs(both / std::sqrt(first * second)) < 0.1, "and none follows the other");
}

// A room with four lamps, which have two bowls each, keeps its light.
void test_room() {
    std::vector<float> room(kAround);
    for (int i = 0; i < 8; i++) {
        const std::vector<float> one = light_of(Burning::kWallLamp, 2000 + i);
        for (size_t time = 0; time < room.size(); time++) room[time] += one[time] / 8;
    }
    check(*std::min_element(room.begin(), room.end()) > 0.90f && *std::max_element(room.begin(), room.end()) < 1.06f, "a room with four lamps never gets much darker or lighter");
    check(most_turns(room) == 0, "and does not flicker");
    // However many duck at once.
    float last = 0;
    for (float change = 0; change < 0.6f; change += 0.01f) {
        const float all = change * Burning::left_of(change);
        check(all > last - 1e-5f && all < 0.0501f && (change > 0.030f || all == change) && Burning::left_of(-change) == Burning::left_of(change), "what all lamps of a picture do together has an end");
        last = all;
    }
}

// The clock of the view begins anew, and nobody sees it.
void test_around() {
    for (int kind = 0; kind < Burning::kKinds; kind++) {
        const auto at = [&](float time) { return Burning::course(static_cast<Burning::Kind>(kind), 5, time); };
        check(std::fabs(at(kAround - 1).light - at(0).light) < 0.08f, "it goes on when the clock begins anew");
        for (float time = 300; time < 900; time += 0.25f) check(std::fabs(at(time).light - at(time + 0.25f).light) < 0.03f, "and never jumps");
    }
}

// Somebody runs past: the air goes by for some steps.
void test_pushed() {
    Burning burning;
    const auto differs = [&](int own, int time) {
        const Burning::Moment is = burning.at(Burning::kBowl, own, static_cast<float>(time)), alone = Burning::course(Burning::kBowl, own, static_cast<float>(time));
        Burning::Moment by_air{is.light - alone.light, is.high - alone.high, is.across - alone.across};
        by_air.leans = is.leans;
        return by_air;
    };
    float lowest = 0, highest = 0;
    for (int time = 1000; time < 1120; time++) {
        burning.begin(static_cast<float>(time), 1);
        if (time < 1016) burning.push(18, 1.2f, 0);
        const Burning::Moment now = differs(18, time);
        lowest = std::min(lowest, now.high);
        highest = std::max(highest, now.high);
        if (time == 1016) check(now.high < -0.15f && now.light < -0.07f && now.leans > 0.1f, "a flame ducks and leans away when somebody runs past");
        check(differs(20, time).high == 0, "one that is further away does not know of it");
    }
    check(lowest > -0.7f && highest > 0.01f, "it burns up when it comes back");
    check(differs(18, 1119).high == 0, "and is as before");
    // Between two steps it is between them.
    for (int time = 2000; time < 2006; time++) {
        burning.begin(static_cast<float>(time), 1);
        burning.push(18, 2, 0);
    }
    const auto high = [&](float time) { return burning.at(Burning::kBowl, 18, time).high - Burning::course(Burning::kBowl, 18, time).high; };
    check(high(2004.5f) < high(2004) && high(2004.5f) > high(2005), "it glides between two steps");
    burning.calm(0.5f);
    check(std::fabs(burning.at(Burning::kBowl, 40, 500).light - 1 - 0.5f * (Burning::course(Burning::kBowl, 40, 500).light - 1)) < 1e-6f, "for somebody who wants less movement there is half of it");
}

// A steady lamp still burns, also when a player runs past.
void test_steady() {
    Burning burning;
    burning.calm(0);
    burning.light_up(20);
    float previous = 0;
    for (int step = 0; step < 300; ++step) {
        const float time = static_cast<float>(step);
        burning.begin(time, 1);
        burning.push(18, 3, 0);
        const auto lamp = burning.at(Burning::kBowl, 18, time);
        check(lamp.light == 1 && lamp.across == 0 && lamp.down == 0 && lamp.up == 0, "a steady lamp does not flicker or wander");
        const auto starts = burning.at(Burning::kBowl, 20, time);
        check(starts.light >= previous && starts.light <= 1, "a new lamp lights without a flare");
        previous = starts.light;
    }
    check(previous == 1, "the lamp is lit");
}

// Air comes through a wall.
void test_leaning() {
    Burning burning;
    burning.calm(0.5f);
    for (int time = 100; time < 104; time++) {
        burning.begin(static_cast<float>(time), 1);
        burning.lean(18, -0.16f);
        burning.lean(20, 0);
    }
    const auto leans = [&](int own, float time) { return burning.at(Burning::kBowl, own, time).leans; };
    check(leans(18, 103) == -0.16f && leans(19, 103) == -0.16f, "a draught bends both flames of a lamp, and as far for somebody who wants less movement");
    check(leans(20, 103) == 0, "and no other one");
    check(burning.at(Burning::kBehindGlass, 18, 103).leans == 0, "but nothing behind glass");
    burning.begin(104, 1);
    burning.begin(105, 1);
    check(std::fabs(leans(18, 104.5f) + 0.08f) < 1e-4f && leans(18, 105) == 0, "when it is over the flame stands upright again");
    burning.begin(106, 1);
    check(leans(18, 106) == 0 && leans(18, 105.5f) == 0, "and stays so");
}

// Somebody lights a torch. How it grows is asked for without what it does by itself, which is all that is left of it in a dark room.
void test_lit() {
    constexpr int kFirst = 3000, kSteps = 60;
    Burning burning;
    float last = 0, highest = 0;
    int shrinks = 0;
    for (int step = 0; step < kSteps; step++) {
        const float time = static_cast<float>(kFirst + step);
        burning.begin(time, 1);
        if (step == 0) burning.light_up(18);
        const Burning::Moment now = burning.at(Burning::kBowl, 18, time, 0, 0);
        if (step == 0) check(now.high < 0.12f && now.light < 0.12f && now.caught < 0.12f && burning.is_new(18), "a torch begins as a spark");
        shrinks += step < 15 && now.high < last;
        highest = std::max(highest, now.high);
        last = now.high;
        check(burning.at(Burning::kBowl, 20, time, 0, 0).high == 1, "no other one minds");
    }
    check(shrinks == 0 && highest > 1.1f && highest < 1.2f, "it grows, a little too high at first");
    check(last == 1 && !burning.is_new(18), "and burns like all others soon");
}

void test_tongues() {
    float most = 0, last = 0;
    int without = 0, jumps = 0;
    for (int time = 0; time < 20000; time++) {
        const Burning::Tongue tongue = Burning::tongue(3, 1, static_cast<float>(time));
        most = std::max(most, tongue.much);
        without += tongue.much <= 0;
        jumps += std::fabs(tongue.much - last) > 0.14f;
        last = tongue.much;
        check(std::fabs(tongue.across) <= 1 && std::fabs(tongue.down) <= 1, "a tongue stays in its bed");
    }
    check(most > 0.9f && without > 4000 && jumps == 0, "it comes, goes, and there is none for a while");
}

void test_flames() {
    const Burning::Moment low{0.8f, 0.5f}, calm;
    const Flame ducks = Flame::of(Burning::kBowl, 4, low, 16, 500), stands = Flame::of(Burning::kBowl, 4, calm, 16, 500);
    check(ducks.tall < stands.tall && ducks.shape[0] > stands.shape[0], "a flame that ducks gets low and broad");
    for (const float part : stands.flow) check(part >= 0 && part < 1, "what streams through it is counted within one picture of the noise");
}

}  // namespace

int main() {
    test_courses();
    test_alone();
    test_room();
    test_around();
    test_pushed();
    test_steady();
    test_leaning();
    test_lit();
    test_tongues();
    test_flames();
    return result();
}
