// Two changed copies of a shader. They show whether it counts on something that OpenGL leaves open: there one chip gives what its author has seen, and the
// next one bright dots.
#pragma once

#include <algorithm>
#include <string>
#include <string_view>

namespace test {

// Another main() around that of a shader. The line with the version stays the first one, and the name behind it (draw/shader.cpp).
inline std::string with_own_main(const std::string& text, const std::string& before, const std::string& after) {
    const size_t head = text.compare(0, 8, "#version") == 0 ? text.find('\n', text.find("// ")) + 1 : 0;
    return text.substr(0, head) + "#define main whole_of_it\n" + text.substr(head) + "\n#undef main\nvoid main() {\n" + before + "    whole_of_it();\n" + after + "}\n";
}

// For the pixels: every number that the corners send is `times` as much. On the way from there it may change by so much on any chip, also if all corners of a
// face have the same.
inline std::string off_by_a_hair(const std::string& text, const std::string& times) {
    std::string all, begin;
    for (size_t from = 0; from < text.size();) {
        const size_t end = std::min(text.find('\n', from), text.size());
        const std::string line = text.substr(from, end - from), words = line.substr(0, line.find("//"));
        from = end + 1;
        all += line + "\n";
        constexpr std::string_view kBegin = "varying ";
        if (words.compare(0, kBegin.size(), kBegin) != 0) continue;
        const size_t space = words.find(' ', kBegin.size());
        const std::string type = words.substr(kBegin.size(), space - kBegin.size());
        for (size_t at = space; at < words.size() && words[at] != ';';) {
            while (words[at] == ' ' || words[at] == ',') at++;
            const size_t last = words.find_first_of(" ,;", at);
            const std::string name = words.substr(at, last - at);
            at = last;
            all += type + " sent_" + name + "() { return " + name + " * " + times + "; }\n#define SENDS_" + name + "\n#define " + name + " near_" + name + "\n" + type + " " + name + ";\n";
            begin += "#ifdef SENDS_" + name + "\n    near_" + name + " = sent_" + name + "();\n#endif\n";  // `name` may mean something else by the end of the shader
        }
    }
    return with_own_main(all, begin, "");
}

// For both halves: `open_sums` is above 0 after a sum whose result nobody promises, like the root of what is below 0 or the way to where one stands.
inline std::string counting_open_sums(const std::string& text, bool is_for_pixels) {
    constexpr std::string_view kEnd = "precision mediump float;\n#endif\n";
    const size_t at = text.find(kEnd);
    if (at == text.npos) return text;
    // What is divided by 0 is no number, or one without an end. Then max() gives the other one.
    std::string own = "varying float open_corners;\nfloat open_sums = 0.0;\nvoid open_if(bool so) { if (so) open_sums += 1.0; }\n"
                      "float told(float x) { open_if(max(x, -1e30) < -0.9e30 || x > 1e30); return x; }\n"
                      "vec2 told(vec2 x) { return vec2(told(x.x), told(x.y)); }\n"
                      "vec3 told(vec3 x) { return vec3(told(x.xy), told(x.z)); }\n"
                      "vec4 told(vec4 x) { return vec4(told(x.xy), told(x.zw)); }\n";
    const auto each = [&](const std::string& name, const std::string& open) {
        own += "float open_" + name + "(float x) { open_if(" + open + "); return " + name + "(x); }\n";
        own += "vec2 open_" + name + "(vec2 x) { return vec2(open_" + name + "(x.x), open_" + name + "(x.y)); }\n";
        own += "vec3 open_" + name + "(vec3 x) { return vec3(open_" + name + "(x.xy), open_" + name + "(x.z)); }\n";
        own += "vec4 open_" + name + "(vec4 x) { return vec4(open_" + name + "(x.xy), open_" + name + "(x.zw)); }\n";
        own += "#define " + name + " open_" + name + "\n";
    };
    each("sqrt", "x < 0.0");
    each("inversesqrt", "x <= 0.0");
    each("log", "x <= 0.0");
    each("log2", "x <= 0.0");
    each("asin", "abs(x) > 1.0");
    each("acos", "abs(x) > 1.0");
    own += "float open_pow(float x, float y) { open_if(x < 0.0 || (x == 0.0 && y <= 0.0)); return pow(x, y); }\n"
           "vec2 open_pow(vec2 x, vec2 y) { return vec2(open_pow(x.x, y.x), open_pow(x.y, y.y)); }\n"
           "vec3 open_pow(vec3 x, vec3 y) { return vec3(open_pow(x.xy, y.xy), open_pow(x.z, y.z)); }\n"
           "vec4 open_pow(vec4 x, vec4 y) { return vec4(open_pow(x.xy, y.xy), open_pow(x.zw, y.zw)); }\n"
           "#define pow open_pow\n"
           "float open_atan(float x) { return atan(x); }\n"
           "float open_atan(float y, float x) { open_if(x == 0.0 && y == 0.0); return atan(y, x); }\n"
           "#define atan open_atan\n";
    for (const char* const type : {"vec2", "vec3", "vec4"}) {
        const std::string t = type;
        own += t + " open_normalize(" + t + " x) { open_if(!(dot(x, x) > 0.0)); return normalize(x); }\n";
        own += t + " open_mod(" + t + " x, float y) { open_if(y == 0.0); return mod(x, y); }\n";
        own += t + " open_clamp(" + t + " x, float a, float b) { open_if(a > b); return clamp(told(x), a, b); }\n";
        own += t + " open_clamp(" + t + " x, " + t + " a, " + t + " b) { open_if(any(greaterThan(a, b))); return clamp(told(x), a, b); }\n";
        for (const std::string either : {"min", "max"}) {
            own += t + " open_" + either + "(" + t + " x, float y) { return " + either + "(told(x), told(y)); }\n";
            own += t + " open_" + either + "(" + t + " x, " + t + " y) { return " + either + "(told(x), told(y)); }\n";
        }
        own += t + " open_mod(" + t + " x, " + t + " y) { open_if(any(equal(y, " + t + "(0.0)))); return mod(x, y); }\n";
        own += t + " open_smoothstep(float a, float b, " + t + " x) { open_if(a >= b); return smoothstep(a, b, told(x)); }\n";
        own += t + " open_smoothstep(" + t + " a, " + t + " b, " + t + " x) { open_if(any(greaterThanEqual(a, b))); return smoothstep(a, b, told(x)); }\n";
    }
    own += "float open_mod(float x, float y) { open_if(y == 0.0); return mod(x, y); }\n"
           "float open_clamp(float x, float a, float b) { open_if(a > b); return clamp(told(x), a, b); }\n"
           "float open_min(float x, float y) { return min(told(x), told(y)); }\n"
           "float open_max(float x, float y) { return max(told(x), told(y)); }\n"
           "float open_smoothstep(float a, float b, float x) { open_if(a >= b); return smoothstep(a, b, told(x)); }\n"
           "#define normalize open_normalize\n#define mod open_mod\n#define clamp open_clamp\n#define min open_min\n#define max open_max\n";
    if (text.find("#define smoothstep") == text.npos) own += "#define smoothstep open_smoothstep\n";
    std::string all = text;
    all.insert(at + kEnd.size(), own);
    if (!is_for_pixels) return with_own_main(all, "", "    open_corners = open_sums;\n");
    return with_own_main(all, "",
                         "    open_sums += step(0.0001, open_corners);\n"
                         "    told(gl_FragColor);\n"
                         "    if (open_sums > 0.0) gl_FragColor = vec4(1.0, 0.0, 1.0, 1.0);\n");
}

}  // namespace test
