// The boxes of instances: do questions find everybody whom looking at each single instance finds, whatever has happened to them?
// And who comes first in the few cases that a page of paper can hold (docs/WORLD.md, "Which one is hit first")? Is everybody hit in
// the same order in a room that is filled once more after a new start, and after a picture was drawn that asks about them? It needs neither the game nor the
// recordings.
//
//     test_world_bodies [SEED]
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <string>
#include <vector>

#include "core/random.h"
#include "script/memory.h"
#include "world/bodies.h"

using namespace beyond;

namespace {

int mistakes = 0;

void check(bool right, const std::string& what) {
    if (right) return;
    if (mistakes++ < 20) printf("WRONG: %s\n", what.c_str());
}

// Object 0 has the children 1 and 2, and 3 is a child of 2. 4 stands alone, and 5 has no sprite.
Game small_game() {
    Game game;
    for (const int size : {16, 7, 30}) {
        Game::Sprite& sprite = game.sprites.emplace_back();
        sprite.width = sprite.height = size;
        sprite.right = sprite.bottom = size - 1;
        sprite.origin_x = size / 3;
        sprite.pictures = {0};
    }
    for (const auto& [parent, sprite] : std::vector<std::pair<int, int>>{{-100, 0}, {0, 0}, {0, 1}, {2, 2}, {-100, 1}, {-100, -1}}) {
        Game::Object& object = game.objects.emplace_back();
        object.parent = parent;
        object.sprite = sprite;
    }
    return game;
}

// Instances in a room without anything else. The lists are never brought in order: questions do not mind.
class Place final : public Instances {
public:
    explicit Place(const Game& the_game) : game(the_game), sprites(the_game), lists(the_game), bodies(*this, sprites, lists) {}
    ~Place() { clear(); }

    Instance& make(int object, float x, float y, float depth = 0) {
        everybody.push_back(memory.make_instance(object));
        Instance& instance = *everybody.back();
        instance.id = kFirstInstance + made_++;
        instance.x = x, instance.y = y;
        instance.depth = depth;
        instance.sprite = game.objects[static_cast<size_t>(object)].sprite;
        add(instance);
        bodies.add(instance);
        lists.join(instance);
        return instance;
    }
    void move(Instance& instance, float x, float y) {
        instance.x = x, instance.y = y;
        note(instance, kMoved);
    }
    void destroy(Instance& instance) {
        lists.leave(instance);
        bodies.take_out(instance);
        instance.destroyed = true;
    }
    void change_object(Instance& instance, int object) {
        lists.change_object(instance, object);
        bodies.change_object(instance);
    }
    void clear() {
        lists.clear();
        bodies.clear();
        for (const Ref<Instance>& instance : everybody) {
            instance->lies_on = -1;
            remove(*instance);
        }
        everybody.clear();
    }

    // The numbers of all that touch an area, counted from the first one that was ever made, in the order of the answer.
    std::vector<int> ask(int target, const Box& area, const Instance* asker = nullptr) {
        bodies.settle(target);
        std::vector<Instance*> found;
        bodies.all(area, target, asker, found, [&](const Body& body) { return overlap(area, body.box); });
        const Instance* const first = bodies.first(area, target, asker, [&](const Body& body) { return overlap(area, body.box); });
        check(first == (found.empty() ? nullptr : found.front()), "the first one is not the first of all");
        std::vector<int> numbers;
        for (const Instance* const instance : found) numbers.push_back(instance->id - kFirstInstance);
        return numbers;
    }

    Instance* first(int) override { return nullptr; }
    void list(int, std::vector<Instance*>&) override {}

    const Game& game;
    Memory memory;
    SpriteTable sprites;
    Lists lists;
    Bodies bodies;
    std::vector<Ref<Instance>> everybody;

private:
    int made_ = 0;
};

// --- Finding ---------------------------------------------------------------------------------------------------------

Box right_box(const Place& place, const Instance& instance) {
    const SpriteFacts* const sprite = place.sprites.find(shape_giver(instance));
    if (!sprite) return {instance.x, instance.y, instance.x, instance.y};
    return box_of(sprite->shape, instance.x, instance.y, instance.image_xscale, instance.image_yscale, instance.image_angle);
}

void test_finding(const Game& game, uint32_t seed) {
    Random dice(seed);
    Place place(game);
    const auto anywhere = [&] { return static_cast<float>(dice.real() * 400); };
    size_t found = 0;
    for (int round = 0; round < 40000; round++) {
        if (round % 8000 == 0) place.clear();
        const auto object = static_cast<int>(dice.below(6));
        if (place.everybody.size() < 40 || dice.below(40) == 0) place.make(object, anywhere(), anywhere(), static_cast<float>(dice.below(3)));
        Instance& instance = *place.everybody[static_cast<size_t>(dice.below(static_cast<int64_t>(place.everybody.size())))];
        switch (dice.below(12)) {
            case 0: place.lists.put_to_sleep(instance); break;
            case 1: place.lists.wake(instance); break;
            case 2: if (dice.below(8) == 0) place.destroy(instance); break;
            case 3: if (!instance.destroyed) place.change_object(instance, object); break;
            case 4: {
                instance.image_xscale = static_cast<float>(dice.below(5)) / 2 - 1;
                instance.image_angle = static_cast<float>(dice.below(4) * 45);
                instance.sprite = static_cast<int>(dice.below(4)) - 1;
                place.note(instance, kReshaped);
                break;
            }
            case 5: {  // a sprite gets another origin while many have it
                if (dice.below(20)) break;
                SpriteFacts facts = *place.sprites.find(static_cast<int>(dice.below(3)));
                facts.origin_x = static_cast<int>(dice.below(20));
                facts.shape.origin_x = facts.origin_x;
                place.sprites.set(static_cast<int>(dice.below(3)), facts);
                break;
            }
            case 6: place.bodies.settle(instance); break;
            case 7: if (!instance.destroyed) place.bodies.wait(instance); break;
            case 8: place.bodies.settle(object, &instance); break;
            default: place.move(instance, dice.below(4) ? instance.x + 1.25f : anywhere(), anywhere()); break;
        }
        const Box box = right_box(place, instance), known = place.bodies.box(instance);
        check(box.left == known.left && box.top == known.top && box.right == known.right && box.bottom == known.bottom, "a box");

        const int target = dice.below(8) == 0 ? kAll : dice.below(8) == 0 ? instance.id : object;
        const float x = anywhere(), y = anywhere();
        const Box area = {x, y, x + anywhere() / 4, y + anywhere() / 4};
        std::vector<int> numbers = place.ask(target, area, &instance), right;
        for (const Ref<Instance>& one : place.everybody) {
            const bool is_asked = target == kAll || one->id == target || (target < kFirstInstance && place.lists.is_a(one->object, target));
            if (one->active && is_asked && one.get() != &instance && overlap(area, right_box(place, *one)) &&
                place.sprites.find(shape_giver(*one))) {
                right.push_back(one->id - kFirstInstance);
            }
        }
        std::sort(numbers.begin(), numbers.end());
        check(numbers == right, "round " + std::to_string(round) + ": " + std::to_string(numbers.size()) + " hits instead of " + std::to_string(right.size()));
        found += right.size();
    }
    printf("%zu hits\n", found);
}

// --- Who comes first -------------------------------------------------------------------------------------------------

std::string shown(const std::vector<int>& numbers) {
    std::string text;
    for (const int number : numbers) text += (text.empty() ? "" : " ") + std::to_string(number);
    return text;
}

// All of them fit into one node of the tree. So who goes in comes last, and who goes out gives its place to the last one.
void test_order(const Game& game) {
    constexpr Box kRoom = {-1000, -1000, 1000, 1000};
    Place place(game);
    const auto same = [&](int target, const char* right, const char* what) {
        const std::string ours = shown(place.ask(target, kRoom));
        check(ours == right, std::string(what) + ": " + ours + " instead of " + right);
    };
    Instance& a = place.make(1, 0, 0, 5);
    Instance& b = place.make(1, 10, 0, 3);
    Instance& c = place.make(1, 20, 0, 3);
    Instance& other = place.make(4, 30, 0, 9);
    same(1, "1 2 0", "new ones by their depth, then by their age");
    same(4, "3", "another object");
    same(kAll, "1 2 0 3", "all, those of the other object went in later");

    place.move(b, 11, 0);
    same(4, "3", "another object");
    same(kAll, "3 2 0 1", "one that has moved goes in with the question about all");
    place.move(c, 21, 0);
    place.move(a, 1, 0);
    same(4, "3", "a question about another object");
    same(0, "0 1 2", "a question about the parent: the oldest goes in first");
    place.move(a, 5, 0);
    place.ask(4, kRoom);
    place.move(a, 1, 0);
    same(1, "2 1 0", "moved away and back, with a question about others in between");
    place.move(b, 5, 0);
    place.move(b, 11, 0);
    same(1, "2 1 0", "moved away and back without any question");

    place.bodies.wait(b);
    same(1, "2 0 1", "has asked for another place");
    place.lists.put_to_sleep(c);
    same(1, "0 1", "one sleeps");
    place.lists.wake(c);
    same(1, "2 0 1", "it has kept its place");
    place.move(c, 22, 0);
    place.move(a, 2, 0);
    place.bodies.settle(c);
    same(1, "1 2 0", "a region function has looked at one");
    place.move(b, 12, 0);
    place.move(other, 31, 0);
    place.bodies.settle(1, &other);
    place.destroy(a);
    same(kAll, "1 3 2", "a distance puts in who asks, and one was destroyed");
}

// --- Once more -------------------------------------------------------------------------------------------------------

// A floor is full of things and then empty again, but for two that go on and a few that were forgotten. The next one is filled in the
// same way, once there and once in a new room, in which only the first two are.
void test_put_back(const Game& game, uint32_t seed) {
    Random dice(seed * 77);
    size_t compared = 0, others = 0;
    for (int round = 0; round < 150; round++) {
        const auto anywhere = [&] { return static_cast<float>(dice.below(400)); };
        const auto area = [&] {
            const float x = anywhere(), y = anywhere();
            return Box{x, y, x + anywhere() / 2, y + anywhere() / 2};
        };
        Place old(game), fresh(game), without(game);
        Instance* const goes_on[] = {&old.make(4, anywhere(), anywhere()), &old.make(4, anywhere(), anywhere())};
        const int64_t things = 20 + dice.below(300), forgotten = dice.below(20);
        for (int64_t n = 0; n < things; n++) {
            old.make(static_cast<int>(dice.below(3)), anywhere(), anywhere());
            if (n < forgotten) old.make(4, anywhere(), anywhere());
            old.move(*goes_on[dice.below(2)], anywhere(), anywhere());
            if (dice.below(3) == 0) old.ask(dice.below(2) ? kAll : 4, area());
        }
        for (const Ref<Instance>& instance : old.everybody) {
            if (instance->object != 4) old.destroy(*instance);
        }
        if (dice.below(2)) old.move(*goes_on[0], anywhere(), anywhere());

        const std::vector<int32_t> told = old.bodies.told();
        check(old.bodies.told() == told, "to tell it changes something");
        for (Place* const place : {&fresh, &without}) {
            place->make(4, 7, 7);
            place->make(4, 9, 9);
            for (size_t n = 0; n < 2; n++) place->move(*place->everybody[n], goes_on[n]->x, goes_on[n]->y);
            if (dice.below(2)) place->ask(kAll, area());
        }
        check(fresh.bodies.put_back(told), "it does not take what the other one has told");

        // From here on the same happens in all of them. Nobody asks for those who were forgotten, as in the game
        const size_t before = old.everybody.size();
        const auto numbers = [](const std::vector<int>& found, size_t first) {
            std::vector<int> moved;
            for (const int number : found) moved.push_back(number - static_cast<int>(first));
            return moved;
        };
        for (int step = 0; step < 300; step++) {
            const auto object = static_cast<int>(dice.below(3));
            const float x = anywhere(), y = anywhere(), depth = static_cast<float>(dice.below(3));
            const auto who = static_cast<size_t>(dice.below(step + 1));
            const int64_t what = dice.below(5);
            const Box where = area();
            for (Place* const place : {&old, &fresh, &without}) {
                place->make(object, x, y, depth);
                const size_t first = place == &old ? before : 2;
                if (what == 0) place->move(*place->everybody[first + who], y, x);
            }
            const std::vector<int> right = numbers(old.ask(object, where), before);
            check(numbers(fresh.ask(object, where), 2) == right, "round " + std::to_string(round) + ", step " + std::to_string(step) + ": another order after a new start");
            others += numbers(without.ask(object, where), 2) != right;
            compared++;
        }
        check(fresh.ask(4, {-1000, -1000, 1000, 1000}).size() == 2, "somebody is found who is not there");
        fresh.ask(kAll, {-1000, -1000, 1000, 1000});
    }
    check(others > 0, "without it nothing is in another order, so this proves nothing");
    printf("%zu answers in the same order, %zu of them would be in another one\n", compared, others);

    Place place(game);
    place.make(1, 5, 5), place.make(1, 6, 6), place.make(2, 7, 7);
    place.ask(kAll, {0, 0, 50, 50});
    const std::vector<int32_t> right = place.bodies.told();
    for (int round = 0; round < 3000; round++) {
        std::vector<int32_t> strange = right;
        strange[static_cast<size_t>(dice.below(static_cast<int64_t>(strange.size())))] = static_cast<int32_t>(dice.below(2) ? dice.below(9) - 3 : dice.below(4000000000) - 2000000000);
        if (dice.below(4) == 0) strange.resize(static_cast<size_t>(dice.below(static_cast<int64_t>(strange.size()))));
        place.bodies.put_back(strange);
        check(place.ask(kAll, {-1000, -1000, 1000, 1000}).size() == 3 && place.ask(1, {-1000, -1000, 1000, 1000}).size() == 2, "somebody is lost after strange numbers");
    }
}

// --- While a picture is drawn ----------------------------------------------------------------------------------------

// The same happens on two devices, and one of them draws it in between. A third one does so without saying that it only looks.
void test_looks(const Game& game, uint32_t seed) {
    Random dice(seed * 131);
    Place draws(game), plays(game), careless(game);
    const auto anywhere = [&] { return static_cast<float>(dice.below(300)); };
    const auto area = [&] {
        const float x = anywhere(), y = anywhere();
        return Box{x, y, x + anywhere() / 3, y + anywhere() / 3};
    };
    const auto anybody = [&] { return static_cast<size_t>(dice.below(static_cast<int64_t>(plays.everybody.size()))); };
    const auto deed = [&]() -> std::function<void(Place&)> {
        const auto object = static_cast<int>(dice.below(6));
        const float x = anywhere(), y = anywhere(), depth = static_cast<float>(dice.below(3)), by = static_cast<float>(dice.below(3) - 1);
        if (plays.everybody.size() < 30 || dice.below(30) == 0) return [=](Place& place) { place.make(object, x, y, depth); };
        const size_t who = anybody();
        const int64_t what = dice.below(24);
        return [=](Place& place) {
            Instance& instance = *place.everybody[who];
            if (instance.destroyed) return;
            if (what == 0) place.destroy(instance);
            else if (what == 1) place.lists.put_to_sleep(instance);
            else if (what < 4) place.lists.wake(instance);
            else if (what == 4) place.change_object(instance, object);
            else if (what == 5) instance.image_xscale = by, place.note(instance, kReshaped);
            else if (what < 8) place.move(instance, x, y);
            else place.move(instance, instance.x + by, instance.y);  // often there and back
        };
    };
    size_t asked = 0, others = 0;
    for (int round = 0; round < 12000; round++) {
        if (round % 3000 == 0) draws.clear(), plays.clear(), careless.clear();
        for (int64_t n = dice.below(5); n >= 0; n--) {
            const auto what = deed();
            for (Place* const place : {&draws, &plays, &careless}) what(*place);
        }
        draws.bodies.look(true);
        for (int64_t n = dice.below(6); n > 0; n--) {
            const size_t who = anybody();
            const int target = dice.below(4) == 0 ? kAll : static_cast<int>(dice.below(6));
            const Box where = area();
            const int64_t what = dice.below(5);
            for (Place* const place : {&draws, &careless}) {
                Instance& instance = *place->everybody[who];
                if (what == 0) place->bodies.settle(instance);
                else if (what == 1 && !instance.destroyed) place->bodies.wait(instance);
                else if (what == 2) {
                    std::vector<int> numbers = place->ask(target, where), right;
                    for (const Ref<Instance>& one : place->everybody) {
                        const bool is_asked = target == kAll || place->lists.is_a(one->object, target);
                        if (one->active && !one->destroyed && is_asked && overlap(where, right_box(*place, *one)) && place->sprites.find(shape_giver(*one))) right.push_back(one->id - kFirstInstance);
                    }
                    std::sort(numbers.begin(), numbers.end());
                    check(numbers == right, "a picture is told " + std::to_string(numbers.size()) + " hits instead of " + std::to_string(right.size()));
                }
                const Box box = right_box(*place, instance), known = place->bodies.box(instance);
                check(box.left == known.left && box.top == known.top && box.right == known.right && box.bottom == known.bottom, "a box in a picture");
            }
            if (dice.below(8) == 0) {  // a picture can also change something itself
                const auto change = deed();
                for (Place* const place : {&draws, &plays, &careless}) change(*place);
            }
        }
        draws.bodies.look(false);
        check(draws.bodies.told() == plays.bodies.told(), "round " + std::to_string(round) + ": a picture has left something");
        if (dice.below(3)) continue;
        const int target = dice.below(4) == 0 ? kAll : static_cast<int>(dice.below(6));
        const Box where = area();
        const std::vector<int> right = plays.ask(target, where);
        check(draws.ask(target, where) == right, "round " + std::to_string(round) + ": another order after a picture");
        others += careless.ask(target, where) != right;
        asked++;
    }
    check(others > 0, "without look() nothing is in another order, so this proves nothing");
    printf("%zu answers in the same order after pictures, %zu of them would be in another one\n", asked, others);
}

}  // namespace

int main(int count, char** arguments) {
    const Game game = small_game();
    const uint32_t seed = count > 1 ? static_cast<uint32_t>(std::atoi(arguments[1])) : 1;
    test_finding(game, seed);
    test_order(game);
    test_put_back(game, seed);
    test_looks(game, seed);
    printf("%s\n", mistakes ? "There are mistakes" : "everything is right");
    return mistakes > 0;
}
