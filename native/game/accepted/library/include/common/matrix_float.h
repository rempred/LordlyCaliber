#ifndef OB64_COMMON_MATRIX_FLOAT_H
#define OB64_COMMON_MATRIX_FLOAT_H

/* Four rows of four floats, as consumed by the retail matrix routines. */
void mtx_apply_vec3(float m[4][4], float x, float y, float z,
                    float *ox, float *oy, float *oz);
void func_00028900(float matrix[4][4], float angle, float x, float y, float z);
#endif
