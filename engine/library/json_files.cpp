#include "library/json_files.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <utility>

#include "core/log.h"
#include "core/zip.h"
#include "library/engine.h"
#include "library/library.h"
#include "script/json.h"
#include "script/packed.h"
#include "system/clock.h"
#include "system/real_files.h"

namespace beyond {

// One file. The work for it comes in parts, and a slow handheld needs a few milliseconds for each of them.
class JsonFiles::Reading {
public:
    Reading(const JsonFiles& all, std::string_view name) : memory_(all.memory_), files_(all.files_), options_(all.options_), name_(name) {}

    const std::string& name() const { return name_; }
    // Does the next part. False if there is none left.
    bool work() {
        switch (next_) {
            case Part::kFind: next_ = find(); break;
            case Part::kTake: next_ = take_kept(); break;
            case Part::kRead: next_ = read(); break;
            case Part::kUnderstand: next_ = understand(); break;
            case Part::kKeep: next_ = keep(); break;
            case Part::kNone: break;
        }
        return next_ != Part::kNone;
    }
    bool take(Value& value, std::string& error) {
        while (work()) {}
        value = std::move(value_);
        error = error_;
        return error_.empty();
    }

private:
    // Finds the file, and what came of it the last time. Takes that, or reads the file, understands it and keeps what comes of it.
    enum class Part { kFind, kTake, kRead, kUnderstand, kKeep, kNone };

    Part fail(const std::string& why) {
        error_ = "\"" + name_ + "\" " + why;
        text_.reset();
        return Part::kNone;
    }

    Part find() {
        // A build with its own levels never opens the original JSON or a previous version's cache.
        std::vector<uint8_t> level;
        std::string reason;
        if (!files_.read_level(name_, level, reason)) return fail(reason);
        if (!level.empty()) {
            if (level.front() != kPackedForm) return fail("has an unknown format");
            kept_reader_ = std::make_unique<PackedReader>(memory_, std::move(level), 1);
            return Part::kTake;
        }
        if (!files_.find_size(name_, size_)) return fail("is not there");
        knows_checksum_ = files_.find_checksum(name_, checksum_);
        if (knows_checksum_ && !options_.keep.empty()) {
            char made_of[100];
            snprintf(made_of, sizeof made_of, "beyond, form %d, of %zu bytes with the checksum %08x\n", kPackedForm, size_, static_cast<unsigned>(checksum_));
            line_ = made_of;
            kept_ = options_.keep + "/" + name_.substr(name_.find_last_of("/\\") + 1) + ".cache";  // all of the name if it is in no folder
            std::vector<uint8_t> file;
            // After a crash it is made again: nobody knows whether something in it was the reason.
            if (!options_.crashed && read_file(kept_, file) && file.size() > line_.size() && memcmp(file.data(), line_.data(), line_.size()) == 0) {
                kept_reader_ = std::make_unique<PackedReader>(memory_, std::move(file), line_.size());
                return Part::kTake;
            }
        }
        return Part::kRead;
    }

    Part take_kept() {
        if (kept_reader_->work()) return Part::kTake;
        const bool good = kept_reader_->finish(value_);
        kept_reader_.reset();
        if (good) return Part::kNone;
        return kept_.empty() ? fail("is damaged") : Part::kRead;
    }

    Part read() {
        constexpr size_t kPart = 1 << 17;
        if (!text_) {
            text_.reset(new char[size_ + 1]);
            parts_ = files_.find_parts(name_);
        }
        uint8_t* const to = reinterpret_cast<uint8_t*>(text_.get()) + there_;
        const size_t count = parts_ ? std::min(kPart, size_ - there_) : size_;
        if (!(parts_ ? parts_(there_, to, count) : files_.read(name_, to, size_))) return fail("cannot be read");
        found_ = crc32({to, count}, found_);
        there_ += count;
        // The text ends with the first 0. One of the game's files has that behind it, the other has not.
        const char* const end = static_cast<const char*>(memchr(text_.get() + length_, 0, there_ - length_));
        length_ = end ? static_cast<size_t>(end - text_.get()) : there_;
        if (there_ < size_) return Part::kRead;
        if (knows_checksum_ && found_ != checksum_) return fail("is damaged");
        text_[length_] = 0;
        reader_ = std::make_unique<JsonReader>(memory_, std::string_view(text_.get(), length_));
        return Part::kUnderstand;
    }

    Part understand() {
        constexpr size_t kPart = 1 << 16;
        if (reader_->read(kPart)) return Part::kUnderstand;
        std::string why;
        const bool good = reader_->finish(value_, why);
        reader_.reset();
        if (!good) return fail("is no JSON: " + why);
        text_.reset();
        const std::shared_ptr<const Packed> packed = kept_.empty() ? nullptr : memory_.find_packed(value_);
        if (!packed) return Part::kNone;
        writer_ = std::make_unique<PackedWriter>(packed);
        return Part::kKeep;
    }

    Part keep() {
        if (writer_->work()) return Part::kKeep;
        std::vector<uint8_t> file = writer_->finish();
        writer_.reset();
        file.insert(file.begin(), line_.begin(), line_.end());
        std::string error;
        if (!write_quickly(kept_, {file.data(), file.size()}, error)) {
            log_line("%s cannot be kept for the next start: %s", kept_.c_str(), error.c_str());
            remove_file(kept_);
        }
        return Part::kNone;
    }

    Memory& memory_;
    const Files& files_;
    const Options& options_;
    const std::string name_;
    Part next_ = Part::kFind;

    std::string kept_, line_;  // the file with what came of it, and how that begins. Empty if nothing is to be kept
    std::unique_ptr<PackedReader> kept_reader_;
    std::unique_ptr<PackedWriter> writer_;
    size_t size_ = 0;
    uint32_t checksum_ = 0;
    bool knows_checksum_ = false;

    Archive::Read parts_;
    std::unique_ptr<char[]> text_;  // `there_` bytes of the file are there, with the checksum `found_`, and `length_` of them belong to the text
    size_t there_ = 0, length_ = 0;
    uint32_t found_ = 0;
    std::unique_ptr<JsonReader> reader_;
    Value value_;
    std::string error_;
};

JsonFiles::JsonFiles(Memory& memory, const Files& files, const Options& options) : memory_(memory), files_(files), options_(options) {}
JsonFiles::~JsonFiles() = default;

void JsonFiles::expect(std::string_view name) { readings_.push_back(std::make_unique<Reading>(*this, name)); }

bool JsonFiles::work(double seconds) {
    const double end = Clock::now() + seconds;
    for (const std::unique_ptr<Reading>& reading : readings_) {
        while (reading->work()) {
            if (Clock::now() >= end) return true;
        }
    }
    return false;
}

bool JsonFiles::take(std::string_view name, Value& value, std::string& error) {
    const auto expected = std::find_if(readings_.begin(), readings_.end(), [&](const auto& reading) { return reading->name() == name; });
    if (expected == readings_.end()) return Reading(*this, name).take(value, error);
    const std::unique_ptr<Reading> reading = std::move(*expected);
    readings_.erase(expected);
    return reading->take(value, error);
}

namespace {

// beyond_expect_json(file): it will be wanted, so it can be read as soon as there is time for that.
Value beyond_expect_json(Call& call) {
    call.engine().json_files.expect(call.text(0));
    return {};
}

// beyond_read_json(file): what json_parse makes of all of it.
Value beyond_read_json(Call& call) {
    Value value;
    std::string error;
    if (!call.engine().json_files.take(call.text(0), value, error)) return call.fail("%s", error.c_str());
    return value;
}

const Function json_file_functions[] = {
    {"beyond_expect_json", 1, 1, beyond_expect_json},
    {"beyond_read_json", 1, 1, beyond_read_json},
};

}  // namespace

void add_json_file_functions(Scripts& scripts) { scripts.add(json_file_functions); }

}  // namespace beyond
