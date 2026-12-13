#include "game/boot_euler_matrix.h"

void guMtxF2L(float matrix[4][4], void *fixed);

static inline void set_euler_rotation(float matrix[4][4], float x, float y, float z)
{
    float sin_x, cos_x, sin_y, cos_y, sin_z, cos_z;

    sin_x = sinf(x);
    cos_x = func_00020bf0(x);
    sin_y = sinf(y);
    cos_y = func_00020bf0(y);
    sin_z = sinf(z);
    cos_z = func_00020bf0(z);

    guMtxIdentF(matrix);
    set_rotation_components(matrix, sin_x, cos_x, sin_y, cos_y, sin_z, cos_z);
}

void euler_to_matrix3(float matrix[4][4], float x, float y, float z)
{
    x *= D_800A9880;
    y *= D_800A9880;
    z *= D_800A9880;
    set_euler_rotation(matrix, x, y, z);
}

static inline void build_euler_matrix(float matrix[4][4], float x, float y, float z)
{
    x *= D_800A9880;
    y *= D_800A9880;
    z *= D_800A9880;
    set_euler_rotation(matrix, x, y, z);
}

void euler_to_matrix_full(void *fixed, float x, float y, float z)
{
    float matrix[4][4];

    build_euler_matrix(matrix, x, y, z);
    guMtxF2L(matrix, fixed);
}
