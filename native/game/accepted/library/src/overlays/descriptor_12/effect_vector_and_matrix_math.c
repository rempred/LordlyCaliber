/*
 * Compute vector products and normalize directions for effect placement.
 * Build basis matrices with func_0025F178 and apply scale, translation
 * and projection transforms.
 */
#include "game/effect_math_e04.h"
#include "game/scene_projection.h"

extern void guMtxIdentF(float matrix[4][4]);
extern float __builtin_sqrtf(float value);

void func_0025EE90(void *sourceView, float scale, void *resultView)
{
    float *source = sourceView;
    float *result = resultView;
    float scaled[3];
    int i;

    for (i = 0; i < 3; i++) {
        scaled[i] = source[i] * scale;
    }
    for (i--; i >= 0; i--) {
        result[i] = scaled[i];
    }
}

void func_0025EEF8(void *leftView, void *rightView, void *resultView)
{
    float *left = leftView;
    float *right = rightView;
    float *result = resultView;
    float cross[3];

    cross[0] = left[1] * right[2] - left[2] * right[1];
    cross[1] = left[2] * right[0] - left[0] * right[2];
    cross[2] = left[0] * right[1] - left[1] * right[0];
    result[0] = cross[0];
    result[1] = cross[1];
    result[2] = cross[2];
}

float func_0025EF78(void *vectorView)
{
    float *vector = vectorView;
    return __builtin_sqrtf(vector[0] * vector[0]
                         + vector[1] * vector[1]
                         + vector[2] * vector[2]);
}

void func_0025EFC8(void *vector)
{
    float inverse;

    /* A local copy of the parameter changes KMC's save
     * scheduling around the possible sqrtf call. */
    inverse = 1.0f / __builtin_sqrtf(((SceneVec3f *)vector)->x * ((SceneVec3f *)vector)->x
                                  + ((SceneVec3f *)vector)->y * ((SceneVec3f *)vector)->y
                                  + ((SceneVec3f *)vector)->z * ((SceneVec3f *)vector)->z);
    ((SceneVec3f *)vector)->x *= inverse;
    ((SceneVec3f *)vector)->y *= inverse;
    ((SceneVec3f *)vector)->z *= inverse;
}

void func_0025F058(void *sourceView, void *resultView)
{
    float *source = sourceView;
    float *result = resultView;
    int i;

    for (i = 0; i < 16; i++) {
        result[i] = source[i];
    }
}

void func_0025F080(void *scaleView, void *matrixView, void *resultView)
{
    float *scale = scaleView;
    float (*matrix)[4] = matrixView;
    float *result = resultView;
    float scaled[4][4];
    int row;
    int column;
    int i;

    for (row = 0; row < 3; row++) {
        for (column = 0; column < 4; column++) {
            if (column != 3) {
                scaled[row][column] = matrix[row][column] * scale[row];
            } else {
                scaled[row][column] = matrix[row][column];
            }
        }
    }
    for (column = 0; column < 4; column++) {
        scaled[3][column] = matrix[3][column];
    }
    for (i = 0; i < 16; i++) {
        result[i] = ((float *)scaled)[i];
    }
}

void func_0025F150(void *matrixView, void *valuesView)
{
    float (*matrix)[4] = matrixView;
    float *values = valuesView;
    int i;

    for (i = 0; i < 3; i++) {
        matrix[3][i] = values[i];
    }
}

void func_0025F178(void *thirdView, void *firstView, void *secondView, void *matrixView)
{
    SceneVec3f *third = thirdView;
    SceneVec3f *first = firstView;
    SceneVec3f *second = secondView;
    float (*matrix)[4] = matrixView;
    float first_inverse;
    float second_inverse;
    float third_inverse;

    first_inverse = 1.0f / __builtin_sqrtf(first->x * first->x
                                  + first->y * first->y
                                  + first->z * first->z);
    first->x *= first_inverse;
    first->y *= first_inverse;
    first->z *= first_inverse;

    second_inverse = 1.0f / __builtin_sqrtf(second->x * second->x
                                  + second->y * second->y
                                  + second->z * second->z);
    second->x *= second_inverse;
    second->y *= second_inverse;
    second->z *= second_inverse;

    third_inverse = 1.0f / __builtin_sqrtf(third->x * third->x
                                  + third->y * third->y
                                  + third->z * third->z);
    third->x *= third_inverse;
    third->y *= third_inverse;
    third->z *= third_inverse;

    guMtxIdentF(matrix);
    matrix[0][0] = first->x;
    matrix[0][1] = first->y;
    matrix[0][2] = first->z;
    matrix[1][0] = second->x;
    matrix[1][1] = second->y;
    matrix[1][2] = second->z;
    matrix[2][0] = third->x;
    matrix[2][1] = third->y;
    matrix[2][2] = third->z;
}

void func_0025F350(void *firstView, void *secondView, void *matrixView)
{
    SceneVec3f *first = firstView;
    SceneVec3f *second = secondView;
    float (*matrix)[4] = matrixView;
    SceneVec3f third;
    SceneVec3f cross;
    float old_x;

    cross.x = first->y * second->z - first->z * second->y;
    cross.y = first->z * second->x - first->x * second->z;
    cross.z = first->x * second->y - first->y * second->x;
    third.y = cross.y;
    third.z = cross.z;
    old_x = cross.x;

    cross.x = third.y * first->z - third.z * first->y;
    third.x = old_x;
    cross.y = third.z * first->x - third.x * first->z;
    cross.z = third.x * first->y - third.y * first->x;
    second->x = cross.x;
    second->y = cross.y;
    second->z = cross.z;

    func_0025F178(first, second, &third, matrix);
}

void func_0025F438(void *firstView, void *secondView, void *matrixView)
{
    SceneVec3f *first = firstView;
    SceneVec3f *second = secondView;
    float (*matrix)[4] = matrixView;
    SceneVec3f third;
    SceneVec3f cross;
    float old_x;
    float y_product;

    cross.x = first->y * second->z - first->z * second->y;
    cross.y = first->z * second->x - first->x * second->z;
    cross.z = first->x * second->y - first->y * second->x;
    third.y = cross.y;
    third.z = cross.z;
    old_x = cross.x;

    cross.x = second->y * third.z - second->z * third.y;
    y_product = second->z * old_x;
    third.x = old_x;
    cross.y = y_product - second->x * third.z;
    cross.z = second->x * third.y - second->y * third.x;
    first->x = cross.x;
    first->y = cross.y;
    first->z = cross.z;

    func_0025F178(&third, first, second, matrix);
}

void func_0025F530(void *firstView, void *secondView, void *matrixView)
{
    SceneVec3f *first = firstView;
    SceneVec3f *second = secondView;
    float (*matrix)[4] = matrixView;
    SceneVec3f third;
    SceneVec3f cross;
    float old_x;
    float y_product;

    cross.x = second->y * first->z - second->z * first->y;
    cross.y = second->z * first->x - second->x * first->z;
    cross.z = second->x * first->y - second->y * first->x;
    third.y = cross.y;
    third.z = cross.z;
    old_x = cross.x;

    cross.x = first->y * third.z - first->z * third.y;
    y_product = first->z * old_x;
    third.x = old_x;
    cross.y = y_product - first->x * third.z;
    cross.z = first->x * third.y - first->y * third.x;
    second->x = cross.x;
    second->y = cross.y;
    second->z = cross.z;

    func_0025F178(first, &third, second, matrix);
}

void func_0025F620(void *matrixView, void *vectorView, void *resultView)
{
    float (*matrix)[4] = matrixView;
    float *vector = vectorView;
    float *result = resultView;
    float product[4];
    int column;
    int row;

    for (column = 0; column < 4; column++) {
        product[column] = 0.0f;
        for (row = 0; row < 4; row++) {
            product[column] += matrix[row][column] * vector[row];
        }
    }
    for (row = 0; row < 4; row++) {
        result[row] = product[row];
    }
}
