#include "game/ovl03_terrain_height.h"
#include "common/types.h"

extern u8 D_800E7AC5, D_800E7AB9;
extern s32 D_801F1070, D_801F3658;
extern float *D_801F0D28;
extern float D_801F0DC8[];
extern s32 func_801DD244(void);
extern s32 stage_map_check_cell_passable(float, float, s32);
extern void func_000f6b10(void *, float *, float *, float *);
extern float hypotf(float, float);

s32 func_00108500(float *screen_x, float *screen_y, s32 wide)
{
    float point[3];
    float projected_x, projected_y;
    u8 *selector, *camera_selector;
    void **cameras;
    float *first;
    s32 selected = -1, i;
    selector = &D_800E7AC5;
    /* The selected descriptor points to coordinate pairs beginning at offset 0x1C. */
    first = *(float **)((u32)selector - *selector * -4 - 0x35) + 7;

    i = 0;
    if (i < D_801F1070) {
        do {
            float distance, x, z;
            float *map_point = D_801F0DC8;
            camera_selector = (u8 *)((u32)selector - 5);
            cameras = (void **)((u32)selector - 0x5D);
            if (i == 0 && func_801DD244()) {
                point[0] = x = D_801F0D28[2];
                z = D_801F0D28[4];
                point[1] = func_000F315C(D_800E7AB9, x, point[2] = z);
            } else {
                point[0] = x = first[2 * i];
                z = first[2 * i + 1];
                point[1] = func_000F315C(D_800E7AB9, x, point[2] = z);
            }
            if (D_801F3658 != -1 && stage_map_check_cell_passable(map_point[0], map_point[2], D_801F3658) < 0)
                goto advance;
            func_000f6b10(cameras[*camera_selector], point, &projected_x, &projected_y);
            distance = hypotf(projected_x - *screen_x, projected_y - *screen_y);
            if (distance <= 25.0f) {
                if (wide) {
                    selected = i;
                    break;
                }
                if (!(distance <= 12.0f))
                    goto advance;
                selected = i;
                break;
            }
        advance:
            ++i;
        } while (i < D_801F1070);
    }
    return selected;
}
