#include "world/time_sources.h"

#include "script/array.h"
#include "world/world.h"

namespace beyond {

TimeSource& TimeSources::make() {
    TimeSource& source = *sources_.emplace_back(std::make_unique<TimeSource>());
    source.id = static_cast<int>(sources_.size()) - 1;
    return source;
}

TimeSource* TimeSources::find(int id) {
    const size_t place = static_cast<size_t>(id);
    return place < sources_.size() ? sources_[place].get() : nullptr;
}

void TimeSources::start(TimeSource& source) {
    source.done = 0;
    source.left = source.period;
    source.state = TimeSource::kActive;
}

// The functions may make and start others. Those wait for the next step.
void TimeSources::step(World& world) {
    const size_t count = sources_.size();
    for (size_t n = 0; n < count; n++) {
        TimeSource& source = *sources_[n];
        if (source.state != TimeSource::kActive) continue;
        source.left -= source.units == TimeSource::kFrames ? 1 : 1 / world.steps_per_second;
        if (source.left > 1e-9) continue;
        source.left += source.period;
        source.done++;
        if (source.repetitions >= 0 && source.done >= source.repetitions) source.state = TimeSource::kStopped;
        const Value function = source.function, arguments = source.arguments;
        const Array* const given = arguments.array();
        Struct* const globals = &world.scripts.globals();
        const Stopwatch::Lap lap(world.script_time);
        world.scripts.call(function, globals, globals, given ? given->values.data() : nullptr, given ? static_cast<int>(given->values.size()) : 0);
        world.report_error();
    }
}

}  // namespace beyond
