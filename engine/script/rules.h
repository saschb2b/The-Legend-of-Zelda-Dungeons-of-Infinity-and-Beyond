// Only for the files of this folder: what scripts do with owners, variables, arrays and numbers whenever the quick way does not fit.
//
// The interpreter and the C++ code of the scripts (script/native.h) share all of it, so both follow the same rules and report the same
// errors. docs/LANGUAGE.md describes them.
#pragma once

#include <vector>

#include "script/convert.h"
#include "script/now.h"
#include "script/program.h"
#include "script/scripts.h"

namespace beyond {

class Rules {
public:
    Rules(Scripts& scripts, Program& program);

    // Reports an error in the script. Always false.
    bool fail(const char* format, ...)
#if defined(__MINGW_PRINTF_FORMAT)  // see core/log.h
        __attribute__((format(__MINGW_PRINTF_FORMAT, 2, 3)))
#elif defined(__GNUC__)
        __attribute__((format(printf, 2, 3)))
#endif
        ;

    // --- Owners ------------------------------------------------------------------------------------------------------
    void set_instances(Instances& instances);
    Instance* first_of(int object);
    // The struct or instance that a value stands for, nullptr if there is none.
    Struct* find_owner(const Value& value, Struct* self, Struct* other);
    // Whether a value stands for all instances of an object or for `all`. Then it appends them.
    bool find_all(const Value& value, std::vector<Instance*>& into);
    // Appends everybody that `with` goes through.
    bool find_for_with(const Value& value, Struct* self, Struct* other, std::vector<Struct*>& into);
    // Those of all `with` blocks that are going on, counted.
    std::vector<Struct*> present;
    // Reports that a value stands for nobody who could have this variable.
    void name_missing_owner(const Value& owner, Name name);  // kNoName if any variable would do

    // --- Variables by their name -------------------------------------------------------------------------------------
    enum class Found { kYes, kNo, kFailed };
    // Also GameMaker's own ones and the static ones of a struct's constructor.
    Found read(Struct& owner, Name name, Value& value);
    // Makes the variable if it is not there. `place` is where it lies now, if it may be remembered for all owners of this shape, or -1.
    Found write(Struct& owner, Name name, Value value, int& place);
    bool write_or_fail(Struct& owner, Name name, Value value, int& place);
    // An element of one of GameMaker's own variables has an index.
    Found read_own(const OwnVariable& variable, Struct& owner, const Value* index, Value& value);
    Found write_own(const OwnVariable& variable, Struct& owner, const Value& value, const Value* index);
    // The same for a name that a struct may have given to a variable of its own: alarm[2].
    bool read_own_element(Struct& owner, Name name, const Value& index, Value& value);
    bool write_own_element(Struct& owner, Name name, const Value& index, const Value& value);
    const OwnVariable* own(Name name) const { return own_variables_.find(name); }
    std::string name_of(Name name) const { return std::string(program_.memory.names.text(name)); }

    // --- Arrays ------------------------------------------------------------------------------------------------------
    bool find_index(const Value& index, size_t& place);
    bool check_index(const Array& array, size_t place);
    // The array in a variable or an element that is about to be written into. Anything but a struct or a method gives way to a new one.
    Array* array_in(Value& variable);

    // --- Calculating -------------------------------------------------------------------------------------------------
    // `small_constant`: one operand is a whole number that stands in the text of the script. It counts as an int32.
    bool calculate(Sign sign, const Value& left, const Value& right, bool small_constant, Slot& result);
    bool negate(const Value& value, Slot& result);
    static bool compare(Comparison form, const Value& left, const Value& right);

    // --- For the C++ code --------------------------------------------------------------------------------------------
    Instance& nobody();       // stands in for everybody who is not there, after an error
    Array& nothing();         // the same for an array
    Value& park(Value value);  // keeps a value that belongs to nobody for as long as an expression can need it
    static constexpr int kParkingPlaces = 64;

protected:
    Scripts& scripts_;
    Program& program_;
    OwnVariables& own_variables_;
    Struct& globals_;

private:
    struct Nobody final : Instances {  // stands in as long as there is no world
        Instance* first(int) override { return nullptr; }
        void list(int, std::vector<Instance*>&) override {}
    };
    Nobody nobody_;
    Ref<Instance> no_instance_;
    Ref<Array> no_array_;
    Value parked_[kParkingPlaces];
    size_t next_parked_ = 0;

protected:
    Instances* instances_ = &nobody_;
    std::vector<FirstInstance> firsts_;  // by the number of the object
    std::vector<Instance*> found_;       // for Instances::list
};

// Whole numbers of 64 bits, which run over at their ends. `/`, `div` and `%` need a `y` that is not 0.
int64_t calculate_whole(Sign sign, int64_t x, int64_t y);

}  // namespace beyond
