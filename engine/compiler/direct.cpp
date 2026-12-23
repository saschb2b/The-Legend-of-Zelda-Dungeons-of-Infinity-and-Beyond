#include "compiler/direct.h"

#include "library/engine.h"

namespace beyond {

using native::now;

void start_direct(Engine& engine) {
    now.data = &engine.data;
    now.lists = &engine.world.lists;
    now.random = &engine.random;
}

namespace native::inside {

Value ask(const char* function, Struct& self, std::initializer_list<Value> arguments) {
    const Value found = Value::reference(Thing::kScript, now.scripts->find_function(function));
    return now.scripts->call(found, &self, &self, arguments);
}
Value ask(const char* function, std::initializer_list<Value> arguments) { return ask(function, global_struct(), arguments); }

}  // namespace native::inside
}  // namespace beyond
