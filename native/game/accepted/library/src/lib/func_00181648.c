#include "game/scenario_17f9c0.h"
#include "common/matrix_float.h"

extern void guScaleF(float matrix[4][4], float x, float y, float z);
extern void guMtxCatF(float first[4][4], float second[4][4], float output[4][4]);
extern void guTranslateF(float matrix[4][4], float x, float y, float z);

typedef struct {
    s16 x, y, start;
} TileVector;

extern const double D_8021E100, D_8021E108, D_8021E110, D_8021E118;
extern TileVector D_8021AC58[], D_8021AD50[];

void func_00181648(float matrix[4][4], int index)
{
    float translation[4][4], rotation[4][4], scale[4][4];
    s16 tile = index;
    s16 elapsed, angle;
    int horizontal, vertical;
    float magnitude;
    float factor, distance;

    if (D_8021AF04 == 4) {
        elapsed = D_8021AF00->timer - D_8021AD50[tile].start;
        if (elapsed >= 0) {
            factor = D_8021E108 - elapsed * D_8021E100;
            guScaleF(scale, factor, factor, factor);
            angle = elapsed;
            if (angle > 90) {
                angle %= 90;
            }
            vertical = D_8021AD50[tile].y;
            horizontal = D_8021AD50[tile].x;
            if (vertical < 0) {
                vertical = -vertical;
            }
            if (horizontal < 0) {
                magnitude = vertical - horizontal;
            } else {
                magnitude = vertical + horizontal;
            }
            func_00028900(rotation, angle * (magnitude + 4.0f), D_8021AD50[tile].y, -D_8021AD50[tile].x, elapsed * D_8021E110);
            guMtxCatF(scale, rotation, rotation);
            distance = (float)elapsed * ((float)elapsed * D_8021E118);
            guTranslateF(translation, D_8021AC58[tile].x + D_8021AD50[tile].x * distance,
                         D_8021AC58[tile].y + D_8021AD50[tile].y * distance + 1.0f, -100.0f);
            guMtxCatF(rotation, translation, matrix);
        } else {
            guTranslateF(matrix, D_8021AC58[tile].x, D_8021AC58[tile].y + 1, -100.0f);
        }
    }
}
