#include "script/shape.h"

#include <algorithm>

#include "script/now.h"
#include "script/struct.h"

namespace beyond {

namespace {

// Short lists are searched from the start, longer ones have a table.
constexpr size_t kShort = 8;
// With more shapes than this, new ones are no longer shared. It takes scripts that use structs with ever new names.
constexpr size_t kMostShared = 50000;

size_t hash(Name name) { return static_cast<uint32_t>(name) * 0x9E3779B1u >> 8; }

}  // namespace

int Shape::NameList::find(Name name) const {
    if (table.empty()) {
        for (size_t place = 0; place < list.size(); place++) {
            if (list[place] == name) return static_cast<int>(place);
        }
        return -1;
    }
    for (size_t at = hash(name) & (table.size() - 1);; at = (at + 1) & (table.size() - 1)) {
        if (table[at] == 0) return -1;
        if (list[table[at] - 1] == name) return static_cast<int>(table[at]) - 1;
    }
}

void Shape::NameList::add(Name name) {
    list.push_back(name);
    if (list.size() <= kShort) return;
    if (list.size() * 2 > table.size()) {
        index();
        return;
    }
    size_t at = hash(name) & (table.size() - 1);
    while (table[at] != 0) at = (at + 1) & (table.size() - 1);
    table[at] = static_cast<uint32_t>(list.size());
}

void Shape::NameList::index() {
    table.clear();
    if (list.size() <= kShort) return;
    size_t size = 32;
    while (size < list.size() * 3) size *= 2;
    table.assign(size, 0);
    for (size_t place = 0; place < list.size(); place++) {
        size_t at = hash(list[place]) & (size - 1);
        while (table[at] != 0) at = (at + 1) & (size - 1);
        table[at] = static_cast<uint32_t>(place + 1);
    }
}

Shapes::Shapes() : last_number_(native::now.last_shape) {}
Shapes::~Shapes() { native::now.last_shape = std::max(native::now.last_shape, last_number_); }

Shape& Shapes::make(const Origin* origin) {
    shared_.push_back(std::make_unique<Shape>());
    Shape& shape = *shared_.back();
    shape.origin_ = origin;
    shape.number_ = ++last_number_;
    return shape;
}

Shape& Shapes::empty(const Origin* origin) {
    Shape*& shape = empty_[origin];
    if (!shape) {
        shape = &make(origin);
        shape->names_ = std::make_shared<Shape::NameList>();
    }
    return *shape;
}

Shape& Shapes::add(Shape& shape, Name name) {
    if (shape.single_) {
        shape.names_->add(name);
        shape.size_++;
        // What an instruction has remembered about it stays right, except that a static variable of this name was read so far.
        if (shape.origin_) shape.number_ = ++last_number_;
        return shape;
    }
    if (shape.longer_ && shape.longer_->names_->list[shape.size_] == name) return *shape.longer_;
    const uint64_t branch = static_cast<uint64_t>(shape.number_) << 32 | static_cast<uint32_t>(name);
    if (shape.longer_) {
        const auto found = branches_.find(branch);
        if (found != branches_.end()) return *found->second;
    }
    if (shared_.size() >= kMostShared) return add(separate(shape), name);

    Shape& longer = make(shape.origin_);
    longer.size_ = shape.size_ + 1;
    if (shape.longer_) {
        longer.names_ = std::make_shared<Shape::NameList>();
        longer.names_->list.assign(shape.names_->list.begin(), shape.names_->list.begin() + static_cast<ptrdiff_t>(shape.size_));
        longer.names_->index();
        branches_.emplace(branch, &longer);
    } else {
        longer.names_ = shape.names_;
        shape.longer_ = &longer;
    }
    longer.names_->add(name);
    return longer;
}

Shape& Shapes::separate(const Shape& shape) {
    Shape* single = new Shape(shape);
    single->names_ = std::make_shared<Shape::NameList>();
    single->names_->list.assign(shape.names_->list.begin(), shape.names_->list.begin() + static_cast<ptrdiff_t>(shape.size_));
    single->names_->index();
    single->longer_ = nullptr;
    single->single_ = true;
    single->number_ = ++last_number_;
    return *single;
}

Shape& Shapes::remove(Shape& shape, size_t place) {
    Shape& single = shape.single_ ? shape : separate(shape);
    single.names_->list.erase(single.names_->list.begin() + static_cast<ptrdiff_t>(place));
    single.names_->index();
    single.size_--;
    single.number_ = ++last_number_;
    return single;
}

void Shapes::free_single(Shape& shape) { delete &shape; }

}  // namespace beyond
