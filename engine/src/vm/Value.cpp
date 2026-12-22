#include "Value.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <strings.h>

#include "runtime/Instance.h"

namespace gm {

static const std::string kEmpty;

Value::Value(std::string_view s) : t_(VT::String) {
    u_.s = new GMString{1, std::string(s)};
}

Value Value::fromString(GMString* s) {
    Value v;
    v.t_ = VT::String;
    v.u_.s = s;
    s->rc++;
    return v;
}

Value Value::newArray() {
    Value v;
    v.t_ = VT::Array;
    v.u_.a = new GMArray();
    v.u_.a->rc = 1;
    v.u_.a->owner = ArrayOwnership::current;
    return v;
}

Value Value::fromArray(GMArray* a) {
    Value v;
    v.t_ = VT::Array;
    v.u_.a = a;
    a->rc++;
    return v;
}

Value Value::fromObject(GMObject* o) {
    Value v;
    v.t_ = VT::Object;
    v.u_.o = o;
    o->rc++;
    return v;
}

Value Value::fromMethod(GMMethod* m) {
    Value v;
    v.t_ = VT::Method;
    v.u_.m = m;
    m->rc++;
    return v;
}

GMObject::~GMObject() {
    if (alive) *alive = false;
    delete inst;
}

static_assert(static_cast<int>(VT::String) == 1 && static_cast<int>(VT::Array) == 2 &&
                  static_cast<int>(VT::Object) == 8 && static_cast<int>(VT::Method) == 9,
              "Value::counted() assumes these type numbers");

void Value::retainCounted() const {
    switch (t_) {
        case VT::String: u_.s->rc++; break;
        case VT::Array: u_.a->rc++; break;
        case VT::Object: u_.o->rc++; break;
        case VT::Method: u_.m->rc++; break;
        default: break;
    }
}

void Value::releaseCounted() {
    switch (t_) {
        case VT::String:
            if (--u_.s->rc == 0) delete u_.s;
            break;
        case VT::Array:
            if (--u_.a->rc == 0) delete u_.a;
            break;
        case VT::Object:
            if (--u_.o->rc == 0) delete u_.o;
            break;
        case VT::Method:
            if (--u_.m->rc == 0) delete u_.m;
            break;
        default: break;
    }
    t_ = VT::Undefined;
}

int64_t Value::toInt64() const {
    switch (t_) {
        case VT::Real: {
            constexpr double kEnd = 9223372036854775808.0;  // 2^63: everything beyond stops at the ends
            const double d = u_.r;
            if (d >= kEnd) return INT64_MAX;
            if (d <= -kEnd) return INT64_MIN;
            return d == d ? static_cast<int64_t>(d) : 0;
        }
        case VT::Int32: case VT::Int64: case VT::Bool: return u_.i;
        default: return 0;
    }
}

const std::string& Value::str() const { return t_ == VT::String ? u_.s->s : kEmpty; }

std::string formatReal(double d) {
    if (std::isnan(d)) return "NaN";
    if (std::isinf(d)) return d > 0 ? "inf" : "-inf";
    // Whole numbers without decimals, all others with two, also when these are zeros.
    char buf[400];
    const bool whole = d == std::floor(d) && std::fabs(d) < 1e18;
    snprintf(buf, sizeof buf, whole ? "%.0f" : "%.2f", d == 0 ? 0.0 : d);
    return buf;
}

std::string_view (*gVarNameForString)(int32_t id) = nullptr;

// GML text for a value inside an array or struct: strings are quoted there.
static std::string nestedString(const Value& v, int depth);

static std::string containerString(const Value& v, int depth) {
    if (depth > 16) return "...";
    if (GMArray* a = v.arr()) {
        std::string out = "[ ";
        if (!a->rows.empty()) {
            auto& row = a->rows[0];
            for (size_t i = 0; i < row.size(); i++) out += (i ? "," : "") + nestedString(row[i], depth + 1);
        }
        return out + " ]";
    }
    GMObject* o = v.obj();
    std::string out = "{ ";
    bool first = true;
    o->inst->vars.forEachInOrder([&](int32_t id, const Value& x) {
        if (!first) out += ", ";
        first = false;
        out += gVarNameForString ? std::string(gVarNameForString(id)) : std::to_string(id);
        out += " : " + nestedString(x, depth + 1);
    });
    return out + (first ? "}" : " }");
}

static std::string nestedString(const Value& v, int depth) {
    if (v.isString()) return "\"" + v.str() + "\"";
    if (v.isArray() || v.isObject()) return containerString(v, depth);
    return v.toString();
}

// The number a string starts with, if there is one.
static bool leadingNumber(const std::string& s, double& out) {
    char* end = nullptr;
    out = std::strtod(s.c_str(), &end);
    return end != s.c_str();
}

// Next to an int64 only the whole number at the start counts: "9.5" is 9, "1e1" is 1, "0xA" is 10.
static bool leadingWhole(const std::string& s, int64_t& out) {
    size_t i = s.find_first_not_of(" \t\r\n");
    if (i != std::string::npos && (s[i] == '+' || s[i] == '-')) i++;
    const bool hex = i != std::string::npos && s[i] == '0' && i + 1 < s.size() && (s[i + 1] | 32) == 'x';
    char* end = nullptr;
    out = std::strtoll(s.c_str(), &end, hex ? 16 : 10);
    return end != s.c_str();
}

static Order orderWhole(int64_t x, int64_t y) { return x == y ? Order::Equal : x < y ? Order::Less : Order::Greater; }

Order order(const Value& a, const Value& b, double epsilon) {
    if (a.isNumeric() && b.isNumeric()) {
        if (a.type() == VT::Int64 && b.type() == VT::Int64) return orderWhole(a.rawInt(), b.rawInt());
        return orderNumbers(a.num(), b.num(), epsilon);
    }
    if (a.isString() && b.isString()) {
        const int r = a.str().compare(b.str());
        return r == 0 ? Order::Equal : r < 0 ? Order::Less : Order::Greater;
    }
    if ((a.isString() && b.isNumeric()) || (a.isNumeric() && b.isString())) {
        const bool first = a.isString();
        const std::string& text = first ? a.str() : b.str();
        const Value& number = first ? b : a;
        if (number.type() == VT::Int64) {
            int64_t whole;
            if (!leadingWhole(text, whole)) return Order::Unequal;
            return first ? orderWhole(whole, number.rawInt()) : orderWhole(number.rawInt(), whole);
        }
        double value;
        if (!leadingNumber(text, value)) return Order::Unequal;
        return first ? orderNumbers(value, number.num(), epsilon) : orderNumbers(number.num(), value, epsilon);
    }
    if (a.type() != b.type()) return Order::Unequal;
    switch (a.type()) {
        case VT::Undefined: return Order::Equal;
        case VT::Array: return a.arr() == b.arr() ? Order::Equal : Order::Unequal;
        case VT::Object: return a.obj() == b.obj() ? Order::Equal : Order::Unequal;
        case VT::Method: {
            const GMMethod *x = a.method(), *y = b.method();
            return x == y || (x && y && x->code == y->code && x->builtin == y->builtin) ? Order::Equal : Order::Unequal;
        }
        case VT::Ptr: return a.rawPtr() == b.rawPtr() ? Order::Equal : a.rawPtr() < b.rawPtr() ? Order::Less : Order::Greater;
        default: return Order::Unequal;
    }
}

bool same(const Value& a, const Value& b, double epsilon) {
    if ((a.type() == VT::Bool && b.isString()) || (a.isString() && b.type() == VT::Bool)) {
        const std::string& text = a.isString() ? a.str() : b.str();
        const bool want = (a.isString() ? b : a).truthy();
        if (strcasecmp(text.c_str(), "true") == 0) return want;
        if (strcasecmp(text.c_str(), "false") == 0) return !want;
        double value;
        return leadingNumber(text, value) && (value > 0.5) == want;
    }
    return order(a, b, epsilon) == Order::Equal;
}

std::string Value::toString() const {
    switch (t_) {
        case VT::Real: return formatReal(u_.r);
        case VT::String: return u_.s->s;
        case VT::Int32: case VT::Int64: case VT::Bool: return std::to_string(u_.i);
        case VT::Undefined: return "undefined";
        case VT::Array: case VT::Object: return containerString(*this, 0);
        case VT::Method: return "function";
        case VT::Ptr: {
            char buf[32];
            snprintf(buf, sizeof buf, "%p", u_.p);
            return buf;
        }
    }
    return "";
}

std::string Value::repr() const {
    if (t_ == VT::String) return "\"" + u_.s->s + "\"";
    if (t_ == VT::Array) {
        std::string s = "[";
        if (!u_.a->rows.empty()) {
            auto& row = u_.a->rows[0];
            for (size_t i = 0; i < row.size() && i < 16; i++) s += (i ? "," : "") + row[i].repr();
            if (row.size() > 16) s += ",...";
        }
        return s + "]";
    }
    return toString();
}

GMArray* Value::writableArray() {
    if (t_ != VT::Array) {
        *this = newArray();
        return u_.a;
    }
    bool copy = false;
    switch (ArrayOwnership::mode) {
        case ArrayCopy::WhenShared: copy = u_.a->rc > 1; break;
        case ArrayCopy::OtherOwner: copy = u_.a->rc > 1 && u_.a->owner != ArrayOwnership::current; break;
        case ArrayCopy::Never: break;
    }
    if (copy) {
        GMArray* c = new GMArray();
        c->rc = 1;
        c->rows = u_.a->rows;
        u_.a->rc--;
        u_.a = c;
    }
    u_.a->owner = ArrayOwnership::current;
    return u_.a;
}

Value GMArray::get(int64_t index) const {
    if (index < 0) return Value();
    size_t row = static_cast<size_t>(index / kArrayRowStride);
    size_t col = static_cast<size_t>(index % kArrayRowStride);
    if (row >= rows.size() || col >= rows[row].size()) return Value();
    return rows[row][col];
}

Value& GMArray::at(int64_t index) {
    if (index < 0) index = 0;
    size_t row = static_cast<size_t>(index / kArrayRowStride);
    size_t col = static_cast<size_t>(index % kArrayRowStride);
    if (row >= rows.size()) rows.resize(row + 1);
    auto& r = rows[row];
    if (col >= r.size()) r.resize(col + 1, Value(0.0));
    return r[col];
}

void GMArray::set(int64_t index, Value v) {
    if (index < 0) return;
    size_t row = static_cast<size_t>(index / kArrayRowStride);
    size_t col = static_cast<size_t>(index % kArrayRowStride);
    if (row >= rows.size()) rows.resize(row + 1);
    auto& r = rows[row];
    if (col >= r.size()) r.resize(col + 1, Value(0.0));  // GML pads new array slots with 0
    r[col] = std::move(v);
}

}  // namespace gm
