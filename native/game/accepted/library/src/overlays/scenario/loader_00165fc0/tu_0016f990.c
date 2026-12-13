#include "common/types.h"
#include "game/map_unit.h"
#include "game/scenario_loader_165fc0.h"
#include "game/stage_map_camera.h"

extern u16 *D_800C4BDC;
extern u16 *D_801F0CA0;
extern u8 *D_801F0CB0[];
extern s32 D_801F3658;
extern s32 D_801F1074;
extern s32 D_801F0DE8;
extern void *D_8018F58C;
extern u8 D_80210219;
extern u8 D_801F105F[];
extern u8 D_80214A60;
extern u8 D_80214A62;
extern u8 D_80214A63;
extern u8 D_801F365D;
extern s32 D_801F0DE0;
extern u8 D_801F0FDF;
extern u8 D_801F0FE0;
extern u8 D_801F0FE1;

void func_00167C30(void);
void func_0015DF10(u32 sound);
void D_801B2D2C(void *u);
void D_801C8EAC(s32 a);
u8 D_801DADF0(void *u);

void func_0016F990(void)
{
    MapUnit *unit;
    /* Retail reserves unused space below the saved return address. */
    u32 frame_words[4];
    if ((*D_800C4BDC & D_801F0CA0[0]) || (*D_800C4BDC & D_801F0CA0[1])) {
        unit = (MapUnit *)D_801F0CB0[D_801F3658];
        if (unit->flags & MAP_UNIT_FLAG_LEGION_FOLLOWER) {
            unit = (MapUnit *)D_801F0CB0[D_801F1074];
            D_801F3658 = D_801F1074;
        }
        stage_map_begin_camera_action(unit->pos[0], unit->pos[1], unit->pos[2], D_8018F58C, 0x2F);
        D_801F0DE8 = 0;
        func_00167C30();
        D_80210219 = 0x11;
        func_0015DF10(6);
    } else if (*D_800C4BDC & D_801F0CA0[15]) {
        D_801F105F[0] ^= 1;
        func_0015DF10(6);
    }
}

void func_0016FA90(void)
{
    s32 current_index = D_801F3658;
    MapUnit *unit = g_map_unit_ptrs[current_index];
    s32 selected_index;
    if ((u8)(D_80214A60 - 1) < 2) {
        if (D_80214A60 == 1) {
            u32 *flags = &unit->flags;
            selected_index = D_801F1074;
            D_801B2D2C(unit);
            D_801C8EAC(1);
            *flags &= ~2u;
            D_801F3658 = current_index;
            D_801F1074 = selected_index;
            D_801F365D |= 1;
            unit->bytes_90[1] = D_80214A62;
            unit->bytes_90[2] = D_80214A63;
        }
        D_801F0DE0 = 4;
        D_801F0FE1 = D_801DADF0(unit);
        D_801F0FDF = 1;
        D_801F0FE0 = 2;
    }
}
