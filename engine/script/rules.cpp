#include "script/rules.h"

#include <cmath>
#include <cstdarg>
#include <cstdio>

#include "script/convert.h"

namespace beyond {

using native::now;

Rules::Rules(Scripts& scripts, Program& program)
    : scripts_(scripts), program_(program), own_variables_(program.own_variables), globals_(program.globals) {
    now.rules = this;
    now.instances = instances_;
}

bool Rules::fail(const char* format, ...) {
    char message[512];
    va_list arguments;
    va_start(arguments, format);
    vsnprintf(message, sizeof message, format, arguments);
    va_end(arguments);
    scripts_.fail(message);
    return false;
}

Instance& Rules::nobody() {
    if (!no_instance_) no_instance_ = program_.memory.make_instance(-1);
    return *no_instance_;
}
Array& Rules::nothing() {
    if (!no_array_) no_array_ = program_.memory.make_array();
    return *no_array_;
}
Value& Rules::park(Value value) {
    Value& place = parked_[next_parked_++ % kParkingPlaces];
    place = std::move(value);
    return place;
}

// --- Owners ----------------------------------------------------------------------------------------------------------

void Rules::set_instances(Instances& instances) { now.instances = instances_ = &instances; }

Instance* Rules::first_of(int object) {
    if (static_cast<size_t>(object) >= firsts_.size()) return nullptr;
    FirstInstance& first = firsts_[static_cast<size_t>(object)];
    first.version = instances_->version;
    first.instance = instances_->first(object);
    return first.instance;
}

Struct* Rules::find_owner(const Value& value, Struct* self, Struct* other) {
    if (Struct* structure = value.structure()) return structure;
    double number;
    if (!to_real(value, number)) return nullptr;
    if (value.is_reference() && value.reference().thing != Thing::kInstance && value.reference().thing != Thing::kObject) return nullptr;
    const int whole = cut_to_int32(number);
    if (whole >= kFirstInstance) return instances_->find(whole);
    if (whole >= 0) return first_of(whole);
    switch (whole) {
        case kSelf: return self;
        case kOther: return other;
        case kGlobal: return &globals_;
        case kAll: {
            std::vector<Instance*> all;
            instances_->list(kAll, all);
            return all.empty() ? nullptr : all.front();
        }
        default: return nullptr;
    }
}

bool Rules::find_all(const Value& value, std::vector<Instance*>& into) {
    double number;
    if (value.kind() == Kind::kStruct || !to_real(value, number)) return false;
    if (number != kAll && !(number >= 0 && number < kFirstInstance)) return false;
    instances_->list(static_cast<int>(number), into);
    return true;
}

bool Rules::find_for_with(const Value& value, Struct* self, Struct* other, std::vector<Struct*>& into) {
    if (Struct* const structure = value.structure()) {
        into.push_back(structure);
        return true;
    }
    if (value.is_undefined()) return true;  // nobody. The game's library for controllers relies on that when the game ends
    double number;
    if (!to_real(value, number)) return fail("with cannot go through %s", kind_name(value));
    found_.clear();
    if (find_all(value, found_)) {
        into.insert(into.end(), found_.begin(), found_.end());
        return true;
    }
    // The number of an instance that sleeps or was destroyed leads nowhere. As a struct it still does.
    Struct* const found = number != kNoone ? find_owner(value, self, other) : nullptr;
    if (found && !(found->is_instance && !static_cast<Instance*>(found)->active)) into.push_back(found);
    return true;
}

void Rules::name_missing_owner(const Value& owner, Name name) {
    const bool is_known = name != kNoName;
    const std::string variable = is_known ? " with a variable " + name_of(name) : "";
    double number;
    if (!to_real(owner, number)) {
        fail("%s has no variable%s", kind_name(owner), is_known ? (' ' + name_of(name)).c_str() : "s");
    } else if (number >= 0 && number < static_cast<double>(program_.game->objects.size())) {
        fail("there is no %s%s", std::string(program_.game->objects[static_cast<size_t>(number)].name).c_str(), variable.c_str());
    } else {
        fail("there is no instance %s%s", to_text(owner).c_str(), variable.c_str());
    }
}

// --- Variables by their name -----------------------------------------------------------------------------------------

Rules::Found Rules::read(Struct& owner, Name name, Value& value) {
    const OwnVariable* const variable = own(name);
    if (variable && owner.is_instance) return read_own(*variable, owner, nullptr, value);
    if (const Value* found = owner.find(name)) {
        value = *found;
        return Found::kYes;
    }
    for (const Origin* origin = owner.origin(); origin; origin = origin->parent) {
        const Value* found = origin->statics ? origin->statics->find(name) : nullptr;
        if (!found) continue;
        value = *found;
        return Found::kYes;
    }
    // Those that belong to nobody, such as `room_width`.
    return variable && variable->field == Field::kNone ? read_own(*variable, owner, nullptr, value) : Found::kNo;
}

Rules::Found Rules::write(Struct& owner, Name name, Value value, int& place) {
    place = -1;
    const OwnVariable* const variable = own(name);
    if (variable && owner.is_instance) return write_own(*variable, owner, value, nullptr);
    int found = owner.shape->find(name);
    if (found >= 0) {
        owner.values[static_cast<size_t>(found)] = std::move(value);
    } else {
        if (variable && variable->field == Field::kNone) return write_own(*variable, owner, value, nullptr);
        found = static_cast<int>(owner.size());
        owner.add(name, std::move(value));
    }
    // The global struct gets places for variables that are not set yet, which the quick way does not look out for.
    if (&owner != &globals_) place = found;
    return Found::kYes;
}

bool Rules::write_or_fail(Struct& owner, Name name, Value value, int& place) {
    const Found found = write(owner, name, std::move(value), place);
    return found == Found::kYes || (found == Found::kNo && fail("%s cannot be changed", name_of(name).c_str()));
}

Rules::Found Rules::read_own(const OwnVariable& variable, Struct& owner, const Value* index, Value& value) {
    if (variable.read) {
        Slot argument = index ? index->slot() : slot_of(Kind::kUndefined);
        Call call(scripts_, variable.name.data(), &argument, index ? 1 : 0, 0, &owner, &owner);
        value = variable.read(call);
        return scripts_.failed() ? Found::kFailed : Found::kYes;
    }
    if (variable.field == Field::kNone || !owner.is_instance) return Found::kNo;
    size_t place = 0;
    if (index && !find_index(*index, place)) return Found::kFailed;
    if (place > 0 && place >= variable.length) {
        fail("%s has no place %d", variable.name.data(), static_cast<int>(place));
        return Found::kFailed;
    }
    value = read_field(variable, static_cast<Instance&>(owner), static_cast<int>(place));
    return Found::kYes;
}

Rules::Found Rules::write_own(const OwnVariable& variable, Struct& owner, const Value& value, const Value* index) {
    if (variable.write) {
        Slot arguments[2] = {index ? index->slot() : slot_of(Kind::kUndefined), value.slot()};  // the last one comes first
        Call call(scripts_, variable.name.data(), arguments + 1, index ? 2 : 1, 0, &owner, &owner);
        variable.write(call);
        return scripts_.failed() ? Found::kFailed : Found::kYes;
    }
    if (!variable.can_write || !owner.is_instance) return Found::kNo;
    double number = 0;
    size_t place = 0;
    if (!to_real(value, number)) fail("%s cannot be %s", variable.name.data(), kind_name(value));
    else if (index && find_index(*index, place) && place > 0 && place >= variable.length) fail("%s has no place %d", variable.name.data(), static_cast<int>(place));
    if (scripts_.failed()) return Found::kFailed;
    write_field(variable, static_cast<Instance&>(owner), instances_, number, static_cast<int>(place));
    return Found::kYes;
}

bool Rules::read_own_element(Struct& owner, Name name, const Value& index, Value& value) {
    const OwnVariable* const variable = own(name);
    if (variable && (owner.is_instance || variable->field == Field::kNone)) {
        const Found found = read_own(*variable, owner, &index, value);
        return found == Found::kYes || (found == Found::kNo && fail("%s cannot be read here", name_of(name).c_str()));
    }
    size_t place = 0;
    const Value* const found = owner.find(name);
    if (!found || !found->array()) return fail("%s is no array", name_of(name).c_str());
    if (!find_index(index, place) || !check_index(*found->array(), place)) return false;
    value = found->array()->values[place];
    return true;
}

bool Rules::write_own_element(Struct& owner, Name name, const Value& index, const Value& value) {
    const OwnVariable* const variable = own(name);
    if (variable && (owner.is_instance || variable->field == Field::kNone)) {
        const Found found = write_own(*variable, owner, value, &index);
        return found == Found::kYes || (found == Found::kNo && fail("%s cannot be changed", name_of(name).c_str()));
    }
    size_t place = 0;
    const Value* const found = owner.find(name);
    if (!found || !found->array()) return fail("%s is no array", name_of(name).c_str());
    if (!find_index(index, place)) return false;
    found->array()->grow_to(place) = value;
    return true;
}

// --- Arrays ----------------------------------------------------------------------------------------------------------

bool Rules::find_index(const Value& index, size_t& place) {
    double number;
    if (!to_real(index, number)) return fail("%s cannot be the index of an array", kind_name(index));
    if (!(number > -1)) return fail("the index %s is below 0", to_text(index).c_str());
    if (number >= kLongestArray) return fail("the index %s is too large", to_text(index).c_str());
    place = static_cast<size_t>(number);
    return true;
}

bool Rules::check_index(const Array& array, size_t place) {
    return place < array.values.size() || fail("the index %d lies behind the end of an array of %d", static_cast<int>(place), static_cast<int>(array.values.size()));
}

Array* Rules::array_in(Value& variable) {
    if (Array* const array = variable.array()) return array;
    if (variable.kind() == Kind::kStruct || variable.kind() == Kind::kMethod) {
        fail("%s is no array", kind_name(variable));
        return nullptr;
    }
    variable = scripts_.memory.make_array();
    return variable.array();
}

// --- Calculating -----------------------------------------------------------------------------------------------------

int64_t calculate_whole(Sign sign, int64_t x, int64_t y) {
    const uint64_t a = static_cast<uint64_t>(x), b = static_cast<uint64_t>(y);
    switch (sign) {
        case Sign::kAdd: return static_cast<int64_t>(a + b);
        case Sign::kSubtract: return static_cast<int64_t>(a - b);
        case Sign::kMultiply: return static_cast<int64_t>(a * b);
        case Sign::kDivide:
        case Sign::kQuotient: return y == -1 ? static_cast<int64_t>(0 - a) : x / y;
        case Sign::kRemainder: return y == -1 ? 0 : x % y;
        case Sign::kAnd: return x & y;
        case Sign::kOr: return x | y;
        case Sign::kXor: return x ^ y;
        case Sign::kShiftLeft: return static_cast<int64_t>(a << (b & 63));
        case Sign::kShiftRight: return x >> (b & 63);
    }
    return 0;
}

bool Rules::calculate(Sign sign, const Value& left, const Value& right, bool small_constant, Slot& result) {
    if (sign == Sign::kAdd && left.text() && right.text()) {
        result = slot_of(join(*left.text(), *right.text()).let_go());
        return true;
    }
    double x, y;
    if (!to_real(left, x) || !to_real(right, y)) {
        const Value& wrong = to_real(left, x) ? right : left;
        if (sign == Sign::kAdd && (left.text() || right.text())) return fail("a text and a %s cannot be added", kind_name(left.text() ? right : left));
        return fail("%s is no number to calculate with", kind_name(wrong));
    }

    const bool int64_left = left.kind() == Kind::kInt64, int64_right = right.kind() == Kind::kInt64;
    const auto is_small = [&](const Value& value) { return value.kind() == Kind::kInt32 || small_constant; };
    bool is_whole = false;
    switch (sign) {
        case Sign::kAdd:
        case Sign::kSubtract:
        case Sign::kMultiply:
        case Sign::kRemainder: is_whole = (int64_left && (int64_right || is_small(right))) || (int64_right && is_small(left)); break;
        case Sign::kDivide: is_whole = int64_left && int64_right; break;
        case Sign::kQuotient: is_whole = int64_right || (int64_left && is_small(right)); break;
        default: is_whole = true;
    }
    int64_t whole_x = 0, whole_y = 0;
    if (is_whole || sign == Sign::kQuotient) to_int64(left, whole_x), to_int64(right, whole_y);
    const bool divides = sign == Sign::kQuotient || sign == Sign::kRemainder || (sign == Sign::kDivide && is_whole);
    if (divides && (is_whole || sign == Sign::kQuotient ? whole_y == 0 : y == 0)) return fail("a division by 0");
    if (is_whole) {
        result = slot_of(Kind::kInt64, calculate_whole(sign, whole_x, whole_y));
        return true;
    }
    result.kind = Kind::kReal;
    switch (sign) {
        case Sign::kAdd: result.real = x + y; break;
        case Sign::kSubtract: result.real = x - y; break;
        case Sign::kMultiply: result.real = x * y; break;
        case Sign::kDivide: result.real = x / y; break;
        case Sign::kQuotient: result.real = static_cast<double>(calculate_whole(sign, whole_x, whole_y)); break;
        default: result.real = std::fmod(x, y);
    }
    return true;
}

// A minus in front keeps the kind, also that of a bool.
bool Rules::negate(const Value& value, Slot& result) {
    double real;
    if (!to_real(value, real)) return fail("%s is no number", kind_name(value));
    if (value.kind() == Kind::kInt64) {
        result = slot_of(Kind::kInt64, calculate_whole(Sign::kSubtract, 0, value.int64()));
        return true;
    }
    result.kind = value.holds_real() ? value.kind() : Kind::kReal;
    result.real = -real;
    return true;
}

bool Rules::compare(Comparison form, const Value& left, const Value& right) {
    const Order order = beyond::compare(left, right, now.epsilon);
    switch (form) {
        case Comparison::kLess: return order == Order::kLess;
        case Comparison::kLessEqual: return order == Order::kLess || order == Order::kEqual;
        case Comparison::kEqual: return order == Order::kEqual;
        case Comparison::kNotEqual: return order != Order::kEqual && order != Order::kUnordered;
        case Comparison::kGreaterEqual: return order == Order::kGreater || order == Order::kEqual;
        default: return order == Order::kGreater;
    }
}

}  // namespace beyond
