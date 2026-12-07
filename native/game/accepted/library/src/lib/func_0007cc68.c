#include "game/cold_boot_loader_79730.h"

int func_0007d994(int number);
extern float __builtin_sqrtf(float);

s16 func_0007cc68(void)
{
    float nearest = 9999.0f;
    s16 selected = -1;
    s32 index;

    for (index = 0; index < 40; index++) {
        if (D_801A7510[index].x && (u8)func_0007d994((u8)(index + 1))) {
            s32 originX = D_80197AF8->x - 32;
            s32 pointX = D_801A7510[index].x;
            float dx = pointX - originX - D_80197AF8->offsetX;
            s32 originY = D_80197AF8->y - 32;
            s32 pointY = D_801A7510[index].y;
            float dy = pointY - originY - D_80197AF8->offsetY;
            float distance = __builtin_sqrtf(dx * dx + dy * dy);

            if ((distance < 18.0f) & (distance < nearest)) {
                selected = index;
                nearest = distance;
            }
        }
    }
    return selected;
}
