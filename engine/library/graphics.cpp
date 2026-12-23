// What decides how things are drawn: blending, texture filter, shaders with their uniforms and textures, and matrices.
#include <algorithm>

#include "library/draw.h"
#include "library/library.h"
#include "script/convert.h"

namespace beyond {

namespace {

// --- Blending and filter ---------------------------------------------------------------------------------------------

Value gpu_set_blendmode(Call& call) {
    graphics(call).set_blend_mode(call.whole(0));
    return {};
}
Value gpu_set_blendmode_ext(Call& call) {
    const int source = call.whole(0), target = call.whole(1);
    graphics(call).set_blend_factors(source, target, source, target);
    return {};
}
Value gpu_set_blendmode_ext_sepalpha(Call& call) {
    graphics(call).set_blend_factors(call.whole(0), call.whole(1), call.whole(2), call.whole(3));
    return {};
}

Value gpu_set_blendenable(Call& call) {
    graphics(call).set_blending(call.yes(0));
    return {};
}
Value gpu_get_blendenable(Call& call) { return graphics(call).blending() ? 1 : 0; }

Value gpu_set_colorwriteenable(Call& call) {
    graphics(call).set_colour_writes(call.yes(0), call.yes(1), call.yes(2), call.yes(3));
    return {};
}

Value gpu_set_texfilter(Call& call) {
    graphics(call).set_filter(call.yes(0));
    return {};
}
Value gpu_get_texfilter(Call& call) { return graphics(call).filter() ? 1 : 0; }

// --- Shaders ---------------------------------------------------------------------------------------------------------

Value shader_set(Call& call) {
    graphics(call).set_shader(call.whole(0));
    return {};
}
Value shader_reset(Call& call) {
    graphics(call).set_shader(-1);
    return {};
}
Value shader_current(Call& call) {
    const int shader = graphics(call).shader();
    return shader < 0 ? Value(-1) : Value::reference(Thing::kShader, shader);
}
Value shader_is_compiled(Call& call) { return graphics(call).shader_works(call.whole(0)) ? 1 : 0; }

Value shader_get_uniform(Call& call) { return graphics(call).find_uniform(call.whole(0), call.text(1)); }
Value shader_get_sampler_index(Call& call) { return graphics(call).find_sampler(call.whole(0), call.text(1)); }

Value shader_set_uniform_f(Call& call) {
    float numbers[4];
    const int count = call.count() - 1;
    for (int i = 0; i < count; i++) numbers[i] = call.single(i + 1);
    graphics(call).set_uniform(call.whole(0), numbers, static_cast<size_t>(count));
    return {};
}
Value shader_set_uniform_i(Call& call) {
    int numbers[4];
    const int count = call.count() - 1;
    for (int i = 0; i < count; i++) numbers[i] = call.whole(i + 1);
    graphics(call).set_uniform(call.whole(0), numbers, static_cast<size_t>(count));
    return {};
}
Value shader_set_uniform_f_array(Call& call) {
    const Array* array = call.array(1);
    if (!array) return {};
    float numbers[1024];  // more than OpenGL ES promises for all uniforms of a shader
    const size_t count = std::min(array->values.size(), std::size(numbers));
    for (size_t i = 0; i < count; i++) {
        const Value& value = array->values[i];
        double number = value.holds_real() ? value.real() : 0;  // nearly always. The game hands over all lights for every layer
        if (!value.holds_real() && !to_real(value, number)) return call.fail("the array has something that is no number");
        numbers[i] = static_cast<float>(number);
    }
    graphics(call).set_uniform(call.whole(0), numbers, count);
    return {};
}

// --- Textures --------------------------------------------------------------------------------------------------------
// For the scripts a texture is its number in Graphics, which sprite_get_texture gives them.

Value texture_set_stage(Call& call) {
    graphics(call).set_stage(call.whole(0), call.whole(1));
    return {};
}
Value texture_get_texel_width(Call& call) {
    const int width = graphics(call).width(call.whole(0));
    return width > 0 ? 1 / static_cast<float>(width) : 0;
}
Value texture_get_texel_height(Call& call) {
    const int height = graphics(call).height(call.whole(0));
    return height > 0 ? 1 / static_cast<float>(height) : 0;
}

// --- Matrices --------------------------------------------------------------------------------------------------------
// For the scripts a matrix is an array of 16 numbers.

Value array_of(Call& call, const Matrix& matrix) {
    const Ref<Array> array = call.memory().make_array();
    array->values.assign(std::begin(matrix.at), std::end(matrix.at));
    return array;
}

bool read_matrix(Call& call, int i, Matrix& matrix) {
    const Array* array = call.array(i);
    if (!array) return false;
    for (size_t place = 0; place < std::size(matrix.at); place++) {
        double number = 0;
        if (place >= array->values.size() || !to_real(array->values[place], number)) return call.fail("a matrix has 16 numbers"), false;
        matrix.at[place] = static_cast<float>(number);
    }
    return true;
}

bool read_kind(Call& call, Graphics::MatrixKind& kind) {
    constexpr Graphics::MatrixKind kKinds[] = {Graphics::kView, Graphics::kProjection, Graphics::kWorld};
    const int number = call.whole(0);
    if (number < 0 || static_cast<size_t>(number) >= std::size(kKinds)) return call.fail("there is no matrix %d", number), false;
    kind = kKinds[number];
    return true;
}

Value matrix_get(Call& call) {
    Graphics::MatrixKind kind = Graphics::kWorld;
    return read_kind(call, kind) ? array_of(call, graphics(call).matrix(kind)) : Value();
}
Value matrix_set(Call& call) {
    Graphics::MatrixKind kind = Graphics::kWorld;
    Matrix matrix;
    if (read_kind(call, kind) && read_matrix(call, 1, matrix)) graphics(call).set_matrix(kind, matrix);
    return {};
}

Value matrix_build_identity(Call& call) { return array_of(call, {}); }
Value matrix_build(Call& call) {
    return array_of(call, build_matrix(call.single(0), call.single(1), call.single(2), call.single(3), call.single(4), call.single(5),
                                       call.single(6), call.single(7), call.single(8)));
}
Value matrix_multiply(Call& call) {
    Matrix first, second;
    return read_matrix(call, 0, first) && read_matrix(call, 1, second) ? array_of(call, first * second) : Value();
}

const Function graphics_functions[] = {
    {"gpu_set_blendmode", 1, 1, gpu_set_blendmode},
    {"gpu_set_blendmode_ext", 2, 2, gpu_set_blendmode_ext},
    {"gpu_set_blendmode_ext_sepalpha", 4, 4, gpu_set_blendmode_ext_sepalpha},
    {"gpu_set_blendenable", 1, 1, gpu_set_blendenable},
    {"gpu_get_blendenable", 0, 0, gpu_get_blendenable},
    {"gpu_set_colorwriteenable", 4, 4, gpu_set_colorwriteenable},
    {"gpu_set_texfilter", 1, 1, gpu_set_texfilter},
    {"gpu_get_texfilter", 0, 0, gpu_get_texfilter},
    {"shader_set", 1, 1, shader_set},
    {"shader_reset", 0, 0, shader_reset},
    {"shader_current", 0, 0, shader_current},
    {"shader_is_compiled", 1, 1, shader_is_compiled},
    {"shader_get_uniform", 2, 2, shader_get_uniform},
    {"shader_get_sampler_index", 2, 2, shader_get_sampler_index},
    {"shader_set_uniform_f", 2, 5, shader_set_uniform_f},
    {"shader_set_uniform_i", 2, 5, shader_set_uniform_i},
    {"shader_set_uniform_f_array", 2, 2, shader_set_uniform_f_array},
    {"texture_set_stage", 2, 2, texture_set_stage},
    {"texture_get_texel_width", 1, 1, texture_get_texel_width},
    {"texture_get_texel_height", 1, 1, texture_get_texel_height},
    {"matrix_get", 1, 1, matrix_get},
    {"matrix_set", 2, 2, matrix_set},
    {"matrix_build", 9, 9, matrix_build},
    {"matrix_build_identity", 0, 0, matrix_build_identity},
    {"matrix_multiply", 2, 2, matrix_multiply},
};

}  // namespace

void add_graphics_functions(Scripts& scripts) { scripts.add(graphics_functions); }

}  // namespace beyond
