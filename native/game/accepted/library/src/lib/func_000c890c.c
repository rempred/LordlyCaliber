#include "game/army_org.h"

extern s16 D_801EF7C0[][2];

void func_000b362c(float *x, float *y, s32 index);
void func_000b3830(float *x, float *y, s32 index, s32 slot);
void func_000b4650(s32 x, s32 y, s32 enabled);
u8 func_000c7d6c(u8 squad);

static inline void update_squad_marker(u8 squad)
{
    g_army_org_workspace[0xA2] = 0;
    if (squad >= 0x80) {
        g_army_org_workspace[0x10B8] = 1;
    } else {
        g_army_org_workspace[0x10B8] = func_000c7d6c(squad) != 0;
    }
}

void func_000c890c(s32 squad)
{
    float anchor_x, anchor_y;
    s32 x, y;
    s16 *offset = D_801EF7C0[*(u16 *)(g_army_org_workspace + 0x19A)];

    if (squad == 30) {
        x = offset[0] + 84;
        y = offset[1] + 68;
    } else {
        if (*(u16 *)(g_army_org_workspace + 0x134) == 3) {
            func_000b362c(&anchor_x, &anchor_y, *(u16 *)(g_army_org_workspace + 0x13A));
        } else {
            func_000b3830(&anchor_x, &anchor_y, *(u16 *)(g_army_org_workspace + 0x13A),
                         *(u16 *)(g_army_org_workspace + 0x198));
        }
        x = *(float *)(g_army_org_workspace + 0x5F8) + 160.0f - anchor_x - 24.0f + offset[0];
        y = *(float *)(g_army_org_workspace + 0x5FC) + 120.0f - anchor_y - 40.0f - 20.0f + offset[1];
    }
    if (g_army_org_workspace[0x9A] == 1) {
        update_squad_marker((u8)squad);
    } else if (*(s32 *)(g_army_org_workspace + 0x1BD4) == 11
            || (*(s32 *)(g_army_org_workspace + 0x1BD4) == 9 && *(u16 *)(g_army_org_workspace + 0x182) == 1)) {
        update_squad_marker((u8)squad);
    } else {
        g_army_org_workspace[0x10B8] = 0;
    }
    /* KMC barrier: keeps the screen coordinates in the retail saved registers. */
    do {
        func_000b4650(x, y, 1);
    } while (0);
}
