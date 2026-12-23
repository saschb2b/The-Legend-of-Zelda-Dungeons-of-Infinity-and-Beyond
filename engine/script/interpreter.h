// Only for the files of this folder: runs the instructions of script/code.h.
#pragma once

#include <memory>
#include <string>
#include <vector>

#include "script/program.h"
#include "script/scripts.h"

namespace beyond {

class Interpreter {
public:
    Interpreter(Scripts& scripts, Program& program);

    // Runs a routine from the outside or from a function that a script has called. The arguments are copied. If it runs as a
    // constructor, `self` is the new struct, and the answer too.
    Value run(Routine& routine, Struct& self, Struct& other, const Value* arguments, int count, bool as_constructor = false);
    Value run_function(const Function& function, Struct& self, Struct& other, const Value* arguments, int count);

    // After the game is known.
    void start();
    void set_instances(Instances& instances) { instances_ = &instances; }
    // The struct or instance that a value stands for, nullptr if there is none.
    Struct* find_owner(const Value& value, Struct* self, Struct* other);
    // Reads and writes a variable by its name, without remembering where it was.
    enum class Found { kYes, kNo, kFailed };
    Found read(Struct& owner, Name name, Value& value);
    Found write(Struct& owner, Name name, const Value& value);

    // The functions that are running, the innermost first, with the address in the game file of what they are doing.
    std::vector<std::string> trace() const;
    // The routine that has called a function of the library. nullptr if no script did.
    Routine* running() const { return frame_->routine; }
    // Makes the instructions of a routine ready to run. False after an error in the translation, which is reported.
    bool prepare(Routine& routine);
    // Counting how often each instruction runs costs nothing while it is off.
    void count(bool on);
    const std::vector<uint64_t>& counts() const { return counts_; }         // by the number of the Op
    const std::vector<uint64_t>& call_counts() const { return call_counts_; }  // by the number of the library's function

private:
    // One call that is going on.
    struct Frame {
        Routine* routine;
        Slot* registers;
        Instruction* next;     // what it is doing: a call, or the instruction that has just failed
        Struct* self;
        Struct* other;
        int32_t arguments;     // so many places below its registers belong to it
        int32_t passed;        // argument_count
        uint32_t flags;
    };
    enum : uint32_t {
        kFirst = 1,            // `run` has started it and gets the answer
        kHoldsSelf = 2,        // it has counted `self`
        kConstructs = 4,       // the answer is `self`, which it has counted
    };
    struct With {              // a `with` block that is going on
        Frame* frame;
        Struct* self;          // outside of the block
        Struct* other;
        size_t first, next;    // places in with_list_
    };
    struct Try {               // a `try` block that is going on
        Frame* frame;
        Instruction* start;
        size_t withs;
        Struct* self;
        Struct* other;
    };
    struct First {             // the first instance of an object, as long as Instances::version stays the same
        uint32_t version = 0;
        Instance* instance = nullptr;
    };
    struct Nobody final : Instances {  // stands in as long as there is no world
        Instance* first(int) override { return nullptr; }
        void list(int, std::vector<Instance*>&) override {}
    };

    // --- run.cpp -----------------------------------------------------------------------------------------------------
    // Runs until the frame with kFirst that is on top now ends. Gives its answer, for which the caller counts down.
    // Without an instruction it only fills in where the code for each of them lies.
    Slot loop(Instruction* i);

    // --- interpreter.cpp ---------------------------------------------------------------------------------------------
    // Makes room for a call: `first` lies behind the last register that is in use, with the arguments below.
    Frame* enter(Routine& routine, Slot* first, int count, Struct* self, Struct* other, uint32_t flags);
    void release_arguments(Slot* first, int count);
    void release_frame(Frame& frame);
    // Looks for a `catch` after an error. False if the frame with kFirst has ended, otherwise frame_ goes on.
    bool unwind();
    bool start_with(Instruction* i, Slot* r);
    bool next_with();
    void end_with();
    void start_try(Instruction* i);
    Frame* call_value(Instruction* i, Slot* r, Struct* self);  // nullptr: it was a function of the library, or it failed
    Frame* construct(Instruction* i, Slot* r, Struct* self);
    bool call_function(int number, Slot* first, int count, Struct* self, Struct* other, Slot& result);
    Slot make_array(Slot* first, int count);
    Note& note(const Instruction* i) const { return frame_->routine->notes[static_cast<size_t>(i - frame_->routine->code)]; }
    void set_op(Instruction* i, Op op);
    int32_t place_for(Op op) const { return places_[counting_ ? kOpCount : static_cast<int>(op)]; }
    // Copies arguments behind everything that is in use, for `run` and `run_function`. nullptr if there is no room.
    Slot* pass(const Value* arguments, int count);

    // --- access.cpp: variables and arrays, when the quick way does not fit -------------------------------------------
    // Each of them does what the instruction says, and is false after an error.
    bool load(Instruction* i, Slot* r);
    bool load_own(Instruction* i, Slot* r, Instance& owner);  // one of GameMaker's own variables
    bool store(Instruction* i, Slot* r);
    bool load_element(Instruction* i, Slot* r);
    bool store_element(Instruction* i, Slot* r);
    bool inner_array(Instruction* i, Slot* r);
    bool load_own_element(Instruction* i, Slot* r);
    bool store_own_element(Instruction* i, Slot* r);
    bool get_argument(Instruction* i, Slot* r);

    bool load_from(Struct& owner, Instruction* i, Slot* r);
    Found store_into(Struct& owner, Name name, Value value, Instruction* cache);
    bool store_or_fail(Struct& owner, Name name, Value value, Instruction* cache);
    bool deliver(const Instruction* i, Slot* r, const Slot& value);
    bool deliver_new(const Instruction* i, Slot* r, Value value);
    Found read_own(const OwnVariable& variable, Struct& owner, const Value* index, Value& value);
    Found write_own(const OwnVariable& variable, Struct& owner, const Value& value, const Value* index);
    bool is_written_into(const Instruction* i) const;
    Array* array_for_writing(Instruction* i, Slot* r);
    bool put_into_variable(Instruction* load, int place, Slot* r, const Ref<Array>& array);
    bool find_index(const Slot& index, size_t& place);
    bool take_index(const Instruction* i, Slot* r, size_t& place);
    bool check_index(const Array& array, size_t place);
    Instance* first_of(int object);
    Struct* owner_of(const Slot& value) { return find_owner(as_value(value), frame_->self, frame_->other); }
    void name_missing_owner(const Slot& owner, Name name);
    void missing_local(int place);
    std::string name_of(Name name) const { return std::string(program_.memory.names.text(name)); }

    // What scripts ask most often has a quick answer. nullptr if it takes a closer look.
    Instance* remembered_first_of(int object) const {
        const First& first = firsts_[static_cast<size_t>(object)];
        return first.version == instances_->version ? first.instance : nullptr;
    }
    Instance* instance_of(const Slot& value) const {
        if (value.kind == Kind::kReference && value.reference.thing == Thing::kInstance) return instances_->find(value.reference.number);
        if (value.holds_real() && value.real >= kFirstInstance && value.real < 0x1p31) return instances_->find(static_cast<int>(value.real));
        return nullptr;
    }

    // --- calculate.cpp: arithmetic and comparisons of anything else than two doubles ---------------------------------
    bool calculate(Instruction* i, Slot* r);
    bool convert(Instruction* i, Slot* r);
    bool compare(const Instruction* i, const Slot& left, const Slot& right);  // the answer of a comparison
    bool is_taken(const Instruction* i, const Slot& value);  // whether JumpIf and JumpUnless jump
    static bool is_nullish(const Slot& value) { return value.kind == Kind::kUndefined || (value.kind == Kind::kPointer && value.whole == 0); }

    bool fail(const char* format, ...)
#if defined(__GNUC__)
        __attribute__((format(printf, 2, 3)))
#endif
        ;

    Scripts& scripts_;
    Program& program_;
    Struct& globals_;
    Nobody nobody_;
    Instances* instances_ = &nobody_;

    std::unique_ptr<Slot[]> registers_;
    std::unique_ptr<Frame[]> frames_;
    Slot* top_;                       // the first register that nobody uses, while a function of the library runs
    Frame* frame_;                    // the newest call
    int depth_ = 0;                   // how many `run` are going on inside of each other
    std::vector<With> withs_;
    std::vector<Struct*> with_list_;  // the instances of all of them, counted
    std::vector<Instance*> found_;    // for Instances::list
    std::vector<Try> tries_;
    std::vector<First> firsts_;       // by the number of the object
    std::vector<Value> parked_;       // values that were lent although nobody holds them. Kept until `run` ends
    int32_t places_[kOpCount + 1] = {};  // where the code for each instruction lies, for Instruction::run. Then that for counting
    bool counting_ = false;
    std::vector<uint64_t> counts_;    // how often each instruction ran
    std::vector<uint64_t> call_counts_;
};

}  // namespace beyond
