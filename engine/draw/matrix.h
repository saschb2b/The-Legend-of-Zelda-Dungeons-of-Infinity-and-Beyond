// 4 x 4 matrices as GameMaker has them. A point is a row that stands before the matrix, so `a * b` does `a` first and the
// places 12, 13 and 14 hold the movement. For OpenGL, where the point is a column behind the matrix, the same 16 floats in
// the same order mean the same.
#pragma once

namespace beyond {

struct Matrix {
    float at[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
};

// An angle for sine and cosine. GameMaker rounds it in another way here than for lengthdir_x and its like.
inline float radians(float degrees) { return degrees * 0.0174532925f; }

// matrix_multiply
Matrix operator*(const Matrix& first, const Matrix& second);

// matrix_build: turns around the y, the x and the z axis (degrees), then scales along the axes of the room, then moves.
Matrix build_matrix(float x, float y, float z, float turn_x, float turn_y, float turn_z, float scale_x, float scale_y,
                    float scale_z);

// Moves the middle of a rectangle to 0, 0.
Matrix view_matrix(float x, float y, float width, float height);

// Stretches a rectangle of this size around 0, 0 over OpenGL's square from -1 to 1. `upwards` puts its first row at the top as
// a window needs it. Surfaces have it at -1, where the first row of their texture is.
Matrix projection_matrix(float width, float height, bool upwards);

}  // namespace beyond
