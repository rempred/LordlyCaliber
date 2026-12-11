#ifndef OB64_GAME_BOOT_EULER_MATRIX_H
#define OB64_GAME_BOOT_EULER_MATRIX_H

float sinf(float radians);
float func_00020bf0(float radians);
void guMtxIdentF(float matrix[4][4]);
extern float D_800A9880;

static inline void set_rotation_components(float matrix[4][4], float sin_x, float cos_x, float sin_y, float cos_y, float sin_z, float cos_z)
{
    float product;

    matrix[0][0] = cos_y * cos_z;
    product = cos_z * sin_y;
    matrix[0][1] = sin_x * product + cos_x * sin_z;
    matrix[0][2] = -cos_x * product + sin_x * sin_z;

    product = sin_y * sin_z;
    matrix[1][1] = cos_x * cos_z - sin_x * product;
    matrix[1][2] = cos_z * sin_x + cos_x * product;
    matrix[1][0] = -cos_y * sin_z;

    matrix[2][0] = sin_y;
    matrix[2][1] = -cos_y * sin_x;
    matrix[2][2] = cos_x * cos_y;
}

#endif
