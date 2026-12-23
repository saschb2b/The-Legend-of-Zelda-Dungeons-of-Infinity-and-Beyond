#include "draw/matrix.h"

#include "core/single.h"

namespace beyond {

Matrix operator*(const Matrix& first, const Matrix& second) {
    Matrix result;
    for (int row = 0; row < 16; row += 4) {
        for (int column = 0; column < 4; column++) {
            float sum = first.at[row + 3] * second.at[12 + column];
            for (int i = 2; i >= 0; i--) sum = single::fused(first.at[row + i], second.at[4 * i + column], sum);
            result.at[row + column] = sum;
        }
    }
    return result;
}

Matrix build_matrix(float x, float y, float z, float turn_x, float turn_y, float turn_z, float scale_x, float scale_y,
                    float scale_z) {
    const float sx = single::sine(radians(turn_x)), cx = single::cosine(radians(turn_x));
    const float sy = single::sine(radians(turn_y)), cy = single::cosine(radians(turn_y));
    const float sz = single::sine(radians(turn_z)), cz = single::cosine(radians(turn_z));
    const Matrix around_x{{1, 0, 0, 0, 0, cx, -sx, 0, 0, sx, cx, 0, 0, 0, 0, 1}};
    const Matrix around_y{{cy, 0, sy, 0, 0, 1, 0, 0, -sy, 0, cy, 0, 0, 0, 0, 1}};
    const Matrix around_z{{cz, -sz, 0, 0, sz, cz, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1}};
    const Matrix scale{{scale_x, 0, 0, 0, 0, scale_y, 0, 0, 0, 0, scale_z, 0, 0, 0, 0, 1}};
    Matrix result = around_y * around_x * around_z * scale;
    result.at[12] = x;
    result.at[13] = y;
    result.at[14] = z;
    return result;
}

Matrix view_matrix(float x, float y, float width, float height) {
    Matrix result;
    result.at[12] = -(x + width / 2);
    result.at[13] = -(y + height / 2);
    return result;
}

Matrix projection_matrix(float width, float height, bool upwards) {
    Matrix result;
    result.at[0] = 2 / width;
    result.at[5] = (upwards ? -2 : 2) / height;
    result.at[10] = 0;
    return result;
}

}  // namespace beyond
