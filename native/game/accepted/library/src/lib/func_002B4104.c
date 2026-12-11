#include "game/cutscene_scene.h"
#include "game/resource_dispatcher.h"
#include "common/types.h"

typedef struct {
    u8 prefix[0x40];
    float x, y;
} DispatchPosition;

extern u8 *g_cutscene_dispatch_state;
extern u8 *D_800C47F0;
extern u16 D_800E79B0;

#define POSITION ((DispatchPosition *)g_cutscene_scene_manager->field_1C58)

void func_002B4104(void)
{
    u8 *state = g_cutscene_dispatch_state;
    DispatchPosition *position = POSITION;
    u8 *controller = D_800C47F0;
    float dx, dy;
    u8 blocked = 0;
    s16 extent;
    dx = dy = 0.0f;
    if (state[0x83F] == 1) {
        state[0x83E] = 0xFF;
        state = g_cutscene_dispatch_state;
        extent = *(s16 *)(state + 0x834);
        if (extent > 280) {
            if (position->x > (extent - 280) / 2) {
                blocked = 1;
                state[0x83E] &= 0xD6;
            } else if (position->x < (-extent + 280) / 2) {
                blocked = 2;
                state[0x83E] &= 0x6B;
            }
        } else {
            blocked = 3;
            state[0x83E] &= 0x42;
        }
        state = g_cutscene_dispatch_state;
        extent = *(s16 *)(state + 0x836);
        if (extent > 190) {
            if (position->y > (extent - 190) / 2) {
                blocked |= 4;
                state[0x83E] &= 0xF8;
            } else if (position->y < (-extent + 190) / 2) {
                blocked |= 8;
                state[0x83E] &= 0x1F;
            }
        } else {
            blocked |= 12;
            state[0x83E] &= 0x18;
        }
        if (controller) {
            if ((u8)(controller[2] + 4) >= 9) dx = (s8)controller[2] / 16.0f;
            if ((u8)(controller[3] + 4) >= 9) dy = (s8)controller[3] / 16.0f;
            if (((((u8)blocked >> 0) & 1) == 0) & (dx > 0.0f)) POSITION->x += (s16)dx;
            if (((((u8)blocked >> 1) & 1) == 0) & (dx < 0.0f)) POSITION->x += (s16)dx;
            if (((((u8)blocked >> 2) & 1) == 0) & (dy > 0.0f)) POSITION->y += (s16)dy;
            if (((((u8)blocked >> 3) & 1) == 0) & (dy < 0.0f)) POSITION->y += (s16)dy;
        }
        if ((D_800E79B0 & 0x800) && !(blocked & 4)) POSITION->y += 2.0f;
        if ((D_800E79B0 & 0x400) && !(blocked & 8)) POSITION->y -= 2.0f;
        if ((D_800E79B0 & 0x100) && !(blocked & 1)) POSITION->x += 2.0f;
        if ((D_800E79B0 & 0x200) && !(blocked & 2)) POSITION->x -= 2.0f;
        if ((D_800E79B0 & 8) && g_cutscene_dispatch_state[0x83C] == 3) {
            g_cutscene_dispatch_state[0x83C] = 2;
            *(s32 *)(g_cutscene_dispatch_state + 0x828) = 0;
            *(s32 *)(g_cutscene_dispatch_state + 0x830) = 30;
        }
        if ((D_800E79B0 & 4) && g_cutscene_dispatch_state[0x83C] == 4) {
            g_cutscene_dispatch_state[0x83C] = 1;
            *(s32 *)(g_cutscene_dispatch_state + 0x828) = 0;
            *(s32 *)(g_cutscene_dispatch_state + 0x830) = 30;
        }
        func_002B3FE4();
    }
}
