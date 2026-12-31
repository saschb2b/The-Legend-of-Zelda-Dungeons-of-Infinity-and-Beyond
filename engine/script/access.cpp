// Variables and arrays, for everything that the quick way in run.cpp leaves over: the first time an instruction runs, owners
// that are numbers, GameMaker's own variables, variables that are not there yet, and errors. The rules themselves are in rules.cpp.
#include "script/convert.h"
#include "script/interpreter.h"

namespace beyond {

namespace {

// The forms of a load, in the order of BEYOND_OPS. Each owner has a counting, a lending and a float one.
bool loads_float(Op op) { return op == Op::kGetSelfFloat || op == Op::kGetMemberFloat || op == Op::kGetInstanceFloat || op == Op::kGetObjectFloat; }

// The first of the three forms for the same owner. kCount for loads that have none.
Op first_form(Op op) {
    if (op == Op::kGetSelfOwn) return Op::kGetSelf;
    if (op == Op::kGetMemberOwn) return Op::kGetMember;
    if (op < Op::kGetSelf || op > Op::kGetObjectFloat) return Op::kCount;
    return at_distance(Op::kGetSelf, (static_cast<int>(op) - static_cast<int>(Op::kGetSelf)) / 3 * 3);
}

}  // namespace

void Interpreter::missing_local(int place) { fail("the local variable %s is not set", name_of(frame_->routine->local_names[static_cast<size_t>(place)]).c_str()); }

// --- Loading and storing variables -----------------------------------------------------------------------------------

// Puts a value that somebody else owns where the instruction wants it.
bool Interpreter::deliver(const Instruction* i, Slot* r, const Slot& value) {
    if (note(i).flags & Note::kCounted) count_up(value);
    r[i->a] = value;
    return true;
}

// The same for a value that nobody else owns.
bool Interpreter::deliver_new(const Instruction* i, Slot* r, Value value) {
    if (value.slot().is_counted() && !(note(i).flags & Note::kCounted)) {
        r[i->a] = value.slot();
        parked_.push_back(std::move(value));
    } else {
        r[i->a] = value.let_go();
    }
    return true;
}

bool Interpreter::load(Instruction* i, Slot* r) {
    top_ = r + frame_->routine->registers;
    const Op op = note(i).op;
    switch (op) {
        case Op::kGetGlobal:
        case Op::kLendGlobal:
        case Op::kGetStatic:
        case Op::kLendStatic: {
            Struct& owner = op == Op::kGetGlobal || op == Op::kLendGlobal ? globals_ : *frame_->routine->origin.statics;
            const size_t place = static_cast<size_t>(i->more.number);
            if (!is_written_into(i)) return fail("the variable %s is not set", std::string(owner.name(place)).c_str());
            owner.values[place] = scripts_.memory.make_array();
            return deliver(i, r, owner.values[place].slot());
        }
        case Op::kGetSelf:
        case Op::kLendFromSelf:
        case Op::kGetSelfFloat:
        case Op::kGetSelfOwn: return load_from(*frame_->self, i, r);
        case Op::kGetObject:
        case Op::kLendObject:
        case Op::kGetObjectFloat:
        case Op::kGetObjectOwn: {
            Instance* const owner = first_of(i->b);
            if (owner) return load_from(*owner, i, r);
            name_missing_owner(static_cast<int>(i->b), Name{i->cache.name});
            return false;
        }
        default: break;
    }
    const Slot from = r[i->b];
    Struct* const owner = owner_of(from);
    if (!owner) {
        name_missing_owner(as_value(from), Name{i->cache.name});
        return false;
    }
    // Structs and numbers of instances have forms of their own.
    if (op != Op::kGetMemberOwn) {
        const bool for_instance = op >= Op::kGetInstance;
        if (for_instance && from.kind == Kind::kStruct) set_op(i, at_distance(op, -3));
        else if (!for_instance && from.kind != Kind::kStruct && instance_of(from)) set_op(i, at_distance(op, 3));
    }
    return load_from(*owner, i, r);
}

bool Interpreter::load_own(Instruction* i, Slot* r, Instance& owner) {
    top_ = r + frame_->routine->registers;
    const OwnVariable& variable = *own(Name{i->cache.name});
    Value value;
    const Found found = read_own(variable, owner, nullptr, value);
    if (found == Found::kNo) return fail("%s cannot be read here", variable.name.data());
    return found == Found::kYes && deliver_new(i, r, std::move(value));
}

bool Interpreter::load_from(Struct& owner, Instruction* i, Slot* r) {
    const Name name{i->cache.name};
    const Op op = note(i).op, form = first_form(op);
    const OwnVariable* const variable = own(name);
    const bool for_everybody = op == Op::kGetSelfOwn && i->b == 1;
    if (variable && (owner.is_instance || for_everybody)) {
        Value value;
        const Found found = read_own(*variable, owner, nullptr, value);
        if (found == Found::kYes && form != Op::kCount && !loads_float(op) && variable->field == Field::kFloat && variable->length == 0 && !variable->read) {
            set_op(i, at_distance(form, 2));
            i->cache.place = variable->offset;
        }
        if (found != Found::kYes) return found == Found::kNo && fail("%s cannot be read here", name_of(name).c_str());
        return deliver_new(i, r, std::move(value));
    }
    if (const Value* found = owner.find(name)) {
        const ptrdiff_t place = found - owner.values.data();
        if (form != Op::kCount && &owner != &globals_ && place <= UINT16_MAX) {
            if (loads_float(op) || op == Op::kGetSelfOwn || op == Op::kGetMemberOwn) set_op(i, at_distance(form, note(i).flags & Note::kCounted ? 0 : 1));
            i->cache.shape = owner.shape_number;
            i->cache.place = static_cast<uint16_t>(place);
        }
        return deliver(i, r, found->slot());
    }
    Value value;
    const Found found = read(owner, name, value);
    if (found == Found::kYes) return deliver_new(i, r, std::move(value));
    if (found == Found::kFailed) return false;
    if (!is_written_into(i)) return fail("the variable %s is not set", name_of(name).c_str());
    const Ref<Array> array = scripts_.memory.make_array();
    int place = 0;
    return write_or_fail(owner, name, array, place) && deliver(i, r, slot_of(array.get()));
}

bool Interpreter::store(Instruction* i, Slot* r) {
    top_ = r + frame_->routine->registers;
    const Note known = note(i);
    const Name name{i->cache.name};
    const bool is_plain = known.op == Op::kSetSelf || known.op == Op::kSetMember || known.op == Op::kSetInstance;
    Value value = is_plain || (known.flags & Note::kUsesUpFirst) ? Value::adopt(r[i->a]) : Value::share(r[i->a]);
    if (known.op == Op::kSetSelf || known.op == Op::kSetSelfFloat || known.op == Op::kSetSelfOwn) return store_into(*frame_->self, std::move(value), i);

    // Through an object all of its instances are changed.
    const Slot to = r[i->b];
    std::vector<Instance*> all = std::move(found_);
    all.clear();
    const bool is_object = find_all(as_value(to), all);
    if (is_object && all.empty()) name_missing_owner(as_value(to), name);
    for (Instance* instance : all) {
        int place = 0;
        if (!write_or_fail(*instance, name, value, place)) break;
    }
    found_ = std::move(all);
    if (is_object) return !scripts_.failed();

    Struct* const owner = owner_of(to);
    if (!owner) {
        name_missing_owner(as_value(to), name);
        return false;
    }
    if (known.op != Op::kSetMemberOwn) {
        const bool for_instance = known.op >= Op::kSetInstance;
        if (for_instance && to.kind == Kind::kStruct) set_op(i, at_distance(known.op, -2));
        else if (!for_instance && to.kind != Kind::kStruct && instance_of(to)) set_op(i, at_distance(known.op, 2));
    }
    return store_into(*owner, std::move(value), i);
}

// Writes the variable that an instruction names, and has it remember the place if it can.
bool Interpreter::store_into(Struct& owner, Value value, Instruction* i) {
    int place = 0;
    if (!write_or_fail(owner, Name{i->cache.name}, std::move(value), place)) return false;
    const Op op = note(i).op;
    if (place >= 0 && place <= UINT16_MAX && (op == Op::kSetSelf || op == Op::kSetMember || op == Op::kSetInstance)) {
        i->cache.shape = owner.shape_number;
        i->cache.place = static_cast<uint16_t>(place);
    }
    return true;
}

// --- Elements of GameMaker's own variables ---------------------------------------------------------------------------

bool Interpreter::load_own_element(Instruction* i, Slot* r) {
    top_ = r + frame_->routine->registers;
    const Note known = note(i);
    const Name name{static_cast<uint32_t>(i->more.number)};
    const Value index = known.flags & Note::kUsesUpSecond ? Value::adopt(r[i->more.c]) : Value::share(r[i->more.c]);
    const Slot from = known.op == Op::kGetSelfOwnElement ? slot_of(frame_->self) : r[i->b];
    Struct* const owner = owner_of(from);
    Value value;
    if (owner) read_own_element(*owner, name, index, value);
    else name_missing_owner(as_value(from), name);
    return !scripts_.failed() && deliver_new(i, r, std::move(value));
}

bool Interpreter::store_own_element(Instruction* i, Slot* r) {
    top_ = r + frame_->routine->registers;
    const Note known = note(i);
    const Name name{static_cast<uint32_t>(i->more.number)};
    const Value value = known.flags & Note::kUsesUpFirst ? Value::adopt(r[i->a]) : Value::share(r[i->a]);
    const Value index = known.flags & Note::kUsesUpSecond ? Value::adopt(r[i->more.c]) : Value::share(r[i->more.c]);
    const Slot to = known.op == Op::kSetSelfOwnElement ? slot_of(frame_->self) : r[i->b];

    std::vector<Struct*> owners;
    std::vector<Instance*> all;
    if (find_all(as_value(to), all)) owners.assign(all.begin(), all.end());
    else if (Struct* owner = owner_of(to)) owners.push_back(owner);
    if (owners.empty()) name_missing_owner(as_value(to), name);
    for (Struct* owner : owners) {
        if (scripts_.failed() || !write_own_element(*owner, name, index, value)) return false;
    }
    return !scripts_.failed();
}

// --- Arrays ----------------------------------------------------------------------------------------------------------

// Whether the next instruction writes into the array that this one loads. Then it is made if there is none.
bool Interpreter::is_written_into(const Instruction* i) const {
    const Op next = note(i + 1).op;
    return (next == Op::kSetElement || next == Op::kSetElementAt || next == Op::kGetInner) && i[1].b == i->a;
}

// The index of an instruction that works with an element. It is used up if the instruction says so.
bool Interpreter::take_index(const Instruction* i, Slot* r, size_t& place) {
    const Note known = note(i);
    if (known.op == Op::kGetElementAt || known.op == Op::kLendElementAt || known.op == Op::kSetElementAt) {
        place = static_cast<size_t>(i->more.number);
        return i->more.number < kLongestArray || fail("the index %d is too large", static_cast<int>(i->more.number));
    }
    const Value index = known.flags & Note::kUsesUpSecond ? Value::adopt(r[i->more.c]) : Value::share(r[i->more.c]);
    return find_index(index, place);
}

bool Interpreter::load_element(Instruction* i, Slot* r) {
    size_t place = 0;
    if (!take_index(i, r, place)) return false;
    const Array* const array = as_value(r[i->b]).array();
    if (!array) return fail("%s is no array", kind_name(as_value(r[i->b])));
    return check_index(*array, place) && deliver(i, r, array->values[place].slot());
}

bool Interpreter::store_element(Instruction* i, Slot* r) {
    Value value = Value::adopt(r[i->a]);
    size_t place = 0;
    if (!take_index(i, r, place)) return false;
    Array* const array = array_for_writing(i, r);
    if (!array) return false;
    array->grow_to(place) = std::move(value);
    return true;
}

bool Interpreter::inner_array(Instruction* i, Slot* r) {
    size_t place = 0;
    if (!take_index(i, r, place)) return false;
    Array* const outer = array_for_writing(i, r);
    if (!outer) return false;
    const Array* const inner = array_in(outer->grow_to(place));
    return inner && deliver(i, r, outer->values[place].slot());
}

// The array in register b, which is about to be written into. Another value gives way to a new array, in the variable that
// it came from too.
Array* Interpreter::array_for_writing(Instruction* i, Slot* r) {
    Slot& place = r[i->b];
    if (Array* const array = as_value(place).array()) return array;
    if (place.kind == Kind::kStruct || place.kind == Kind::kMethod) {
        fail("%s is no array", kind_name(as_value(place)));
        return nullptr;
    }
    const Ref<Array> array = scripts_.memory.make_array();
    const bool is_local = i->b < frame_->routine->locals;  // or an argument
    if (!is_local && !put_into_variable(i - 1, i->b, r, array)) return nullptr;
    if (is_local || (note(i - 1).flags & Note::kCounted)) {
        count_down(place);
        array->references++;
    }
    place = slot_of(array.get());
    return array.get();
}

// Puts a new array into the variable that an instruction has just loaded. Its owner is still where the instruction found it.
bool Interpreter::put_into_variable(Instruction* load, int place, Slot* r, const Ref<Array>& array) {
    const Op op = load >= frame_->routine->code ? note(load).op : Op::kCount;
    const Name name{load->cache.name};
    Struct* owner = nullptr;
    if (op == Op::kCount || load->a != place) {
    } else if (op == Op::kGetGlobal || op == Op::kLendGlobal) {
        globals_.values[static_cast<size_t>(load->more.number)] = array;
        return true;
    } else if (op == Op::kGetStatic || op == Op::kLendStatic) {
        frame_->routine->origin.statics->values[static_cast<size_t>(load->more.number)] = array;
        return true;
    } else if (op == Op::kGetSelf || op == Op::kLendFromSelf) {
        owner = frame_->self;
    } else if (op == Op::kGetObject || op == Op::kLendObject) {
        owner = first_of(load->b);
    } else if (op >= Op::kGetMember && op <= Op::kLendInstance) {
        owner = owner_of(r[load->b]);
    }
    if (!owner) return fail("a value that is no array cannot be written into");
    int unused = 0;
    return write_or_fail(*owner, name, array, unused);
}

// --- argument[n] -----------------------------------------------------------------------------------------------------

bool Interpreter::get_argument(Instruction* i, Slot* r) {
    const Value index = note(i).flags & Note::kUsesUpSecond ? Value::adopt(r[i->b]) : Value::share(r[i->b]);
    size_t number = 0;
    if (!find_index(index, number)) return false;
    if (number >= static_cast<size_t>(frame_->passed)) return fail("there is no argument %d", static_cast<int>(number));
    r[i->a] = Value(as_value(r[-1 - static_cast<ptrdiff_t>(number)])).let_go();
    return true;
}

}  // namespace beyond
