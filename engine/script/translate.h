// Only for the files of this folder: turns GameMaker's stack code into the instructions of script/code.h.
//
// The translator follows the code block by block and keeps in mind what stands on GameMaker's stack: a constant, a local
// variable, `self` or the result of an instruction in a temporary register. Pushing a local variable or a constant therefore
// takes no instruction of its own, the one that uses it finds it where it is.
//
// Where paths meet, all of them must have left the same things in the same places. A block takes over what the first path
// brings. When another one brings something else, that value moves to a register that belongs to its place on the stack, and
// everything is translated once more with that knowledge, until nothing changes. The same goes for all other things that the
// translator assumes at first and finds wrong later (changed_). Whatever it learns only ever becomes more careful, so it ends.
#pragma once

#include <map>
#include <set>
#include <string>
#include <vector>

#include "script/bytecode.h"
#include "script/program.h"

namespace beyond {

class Translator {
public:
    Translator(Program& program, Routine& routine);

    // False if there is something in the code that nobody has seen before. `error` then says what.
    bool run(std::string& error);

private:
    // A value on GameMaker's stack.
    struct Entry {
        enum Where : uint8_t { kConstant, kTemporary, kLocal, kInSelf, kInOther, kInGlobals };
        Where where = kConstant;
        char kind = 'v';       // as GameMaker's instructions see it
        bool uncut = false;    // an 'i' that still has decimals. Whoever does not cut by itself calls `cut`
        int16_t place = 0;     // the register of a temporary value, or the number of a local variable
        Slot constant = slot_of(Kind::kUndefined);  // not counted: texts belong to the program
    };
    // What a temporary register holds. See code.h for plain, owned and lent.
    struct Temporary {
        int uses = 0;          // how many entries of the stack mean it
        bool owned = false;    // may hold something that has to be let go of
        int lent_by = -1;      // the instruction that loaded it without counting
    };
    enum Knowledge : uint8_t {
        kSet = 1,              // the variable certainly has a value
        kMayBeCounted = 2,     // it may hold something that has to be let go of before it changes
    };
    struct State {
        std::vector<Entry> stack;
        std::vector<Temporary> temporaries;  // from first_temporary_ on
        std::vector<uint8_t> locals;         // Knowledge, by the order in which they appear
        std::vector<uint8_t> arguments;
        int tries = 0;                       // `try` blocks around this place
    };
    struct Block {
        bool known = false;
        State state;                         // at its beginning
    };
    // An instruction that jumps when something is true, not yet emitted.
    struct Condition {
        Op jump;
        Op set = Op::kCount;                 // the instruction that gives the answer as a value instead
        int a = 0, b = 0;
        bool has_real = false;
        double real = 0;
        uint8_t flags = 0;
    };
    struct Fate {
        bool jumps = false;                  // the condition on the stack only decides where to go on
        uint32_t if_true = 0, if_false = 0;
    };

    // --- translate.cpp: the way through the code ---------------------------------------------------------------------
    void find_blocks();
    void start_round();
    void translate_block(uint32_t address);
    bool translate(const Original& original);  // false: the block ends here
    // These say as well whether the block goes on.
    bool push_value(const Original& original);
    static void be_bool(Entry& entry);
    bool convert(const Original& original);
    bool calculate(const Original& original);
    bool negate_or_invert(const Original& original);
    bool newer(const Original& original);
    bool with_next(const Original& original);
    void with(const Original& original);   // the block ends with this
    void leave(const Original& original);  // and this
    void duplicate(const Original& original);
    Slot function_slot(int function) const;

    // --- translate_jumps.cpp: conditions, jumps and the end ----------------------------------------------------------
    bool compare(const Original& original);    // whether the block goes on
    bool decide(const Condition& condition);   // the same
    Fate fate_of_condition(uint32_t at) const;
    void branch(const Condition& condition, uint32_t if_true, uint32_t if_false);
    void jump_if(const Original& original);
    void finish();

    // --- translate_access.cpp: variables, arrays and calls -----------------------------------------------------------
    const Game::Variable& variable(int number) const;
    bool is_own(int number) const;
    bool is_plain_float(int number, bool to_write) const;
    int object_of(const Entry& entry) const;
    void push_variable(const Original& original);
    void pop_variable(const Original& original);
    Entry pop_owner();
    bool push_known_name(std::string_view name);
    static Entry entry_of_local(int local);
    void push_local(int local);
    void push_loaded(int place, int load, bool counted);
    bool is_last_owner(const Entry& entry);
    void load_member(Entry& owner, int number, bool keeps_owner);
    void store_member(Entry owner, int number, Entry value);
    int global_place(int number);
    void load_global(int number);
    int static_place(int number) const;
    void load_static(int number);

    Entry array_in(const Original& original, Entry& owner, bool to_write);
    bool is_argument_array(const Original& original, const Entry& owner) const;
    bool is_own_element(const Original& original, const Entry& owner) const;
    static bool is_plain_index(const Entry& index);
    Entry argument_element(Entry index);
    void own_element(Entry owner, int number, Entry index, Entry* value);
    void read_element(Entry array, Entry index);
    void write_element(Entry array, Entry index, Entry value);
    void inner_array(Entry array, Entry index);
    void array_may_be_new(const Entry& array);

    int place_arguments(int count, uint16_t* owned = nullptr);
    void finish_call(Op op, int base, int count, int number);
    void call_function(int function, int count);
    bool call(const Original& original);
    bool special_call(Special special, int count);
    void call_value(int count);

    // --- translate_stack.cpp: registers, the stack and the instructions ----------------------------------------------
    Entry pop();
    void push(const Entry& entry) { state_.stack.push_back(entry); }
    void push_constant(char kind, const Slot& constant);
    void push_temporary(int place, char kind, bool owned, int lent_by = -1);
    Temporary& temporary(int place);
    int home(size_t depth) const { return first_temporary_ + static_cast<int>(depth); }
    int take_register() { return take_register(state_.stack.size()); }
    int take_register(size_t depth);
    int above_all();

    void cut(Entry& entry);
    int read(Entry& entry);                    // a register with the value, only to look at it
    int own(Entry& entry, int target = -1);    // a temporary register that owns the value
    bool pass(Entry& entry, int place);        // the same for an argument that may be lent. True if the register owns it
    void own_lent(int place);
    void keep(int load);
    static uint32_t key(uint32_t address, bool element) { return address * 2 + element; }
    bool is_kept(bool element) const { return keep_.count(key(at_, element)) > 0; }
    bool drop(const Entry& entry);             // the entry is used up. True: somebody has to let go of the value
    void release(const Entry& entry);          // lets go of it if necessary

    // Local variables have numbers from 0 on in the order in which they appear, argument n is -1 - n.
    int local(int variable);
    int argument(int number);
    int place_of(int local) const;
    uint8_t& knowledge(int local);
    void know(int local, bool counted);
    void store_local(int local, Entry value);
    void keep_aliases(int local);              // the stack may still mean the old value of a variable that changes now
    void keep_scopes();                        // the same for `self` and `other`

    int emit(Op op, int a = 0, int b = 0);
    Instruction& last() { return routine_.instructions.back(); }
    void flag(int instruction, uint8_t flags) { routine_.notes[static_cast<size_t>(instruction)].flags |= flags; }
    void emit_constant(int place, const Slot& constant, bool counted);
    void emit_name(Op op, int a, int b, int variable);
    void emit_failure(const std::string& message);
    uint16_t live_now();
    uint16_t live_with(uint16_t live, int place);

    void merge(uint32_t target);               // tells a block what this path brings
    void settle(uint32_t target);              // moves everything to where the block expects it
    bool is_settled(uint32_t target);
    void go_to(uint32_t target);
    void jump_from(int instruction, uint32_t target);

    void fail(const std::string& reason);

    Program& program_;
    Routine& routine_;
    const Game::Code& code_;

    // What stays from round to round.
    std::vector<Original> originals_;
    std::vector<int> original_at_;             // by address / 4, -1 where nothing begins that is ever reached
    std::map<uint32_t, Block> blocks_;         // by address
    std::map<Name, int> local_numbers_;
    std::vector<bool> counted_locals_;         // those that ever hold something counted. They get the first registers
    std::set<uint32_t> keep_;                  // loads whose value must be counted at once, by their `key`

    // What each round makes anew.
    State state_;
    uint32_t block_ = 0;                       // the block that is translated
    uint32_t at_ = 0, next_ = 0;               // the instruction in it, and the one behind that
    int first_temporary_ = 0;
    int registers_ = 0;
    std::vector<int> local_places_;            // the register of each local variable
    std::map<uint32_t, int> labels_;           // where a block begins in the new code
    struct Jump { int instruction; uint32_t target; };
    std::vector<Jump> jumps_;
    std::vector<std::pair<int, int>> inner_jumps_;  // an instruction, and the one that it leads to
    std::set<int> leaving_;                    // registers that a call empties before anything else
    int unsafe_at_ = -1;                       // the last instruction that could have freed something that is lent
    bool changed_ = false;
    std::string error_;
};

}  // namespace beyond
