/*
 * Prepare two sprite variants for the opening panels.
 * func_001D7258 moves flagged groups of three along the X or Z axis.
 */
#include "game/descriptor_15_panel.h"

extern u8 D_801B8368[], D_801B8370[], D_801B8378[], D_801B8380[];
void func_001D5AA8(void *, void *, void *, void *, void *, s32);

void func_001D7210(void)
{
    func_001D5AA8(D_801B8368, D_801B8368, D_801B8370, D_801B8378, D_801B8380, 2);
}

static inline Descriptor15Panel *active_panel(Descriptor15Panel *entry, u32 index)
{
    Descriptor15Panel *panel = 0;

    if (index < 13) {
        panel = entry->active ? entry : 0;
    }
    return panel;
}

void func_001D7258(void)
{
    s32 index = 0;
    Descriptor15Panel *entry = (Descriptor15Panel *)D_801B81B0;

    for (; index < 12; index++) {
        Descriptor15Panel *panel = active_panel(entry + index, index);
        if (panel != 0 && (panel->flags8C & 4)) {
            if ((u32)index < 3) {
                panel->position[0] -= panel->velocity[0];
            } else if ((u32)(index - 3) < 3) {
                panel->position[2] -= panel->velocity[2];
            } else if ((u32)(index - 6) < 3) {
                panel->position[2] += panel->velocity[2];
            } else if ((u32)(index - 9) < 3) {
                panel->position[0] += panel->velocity[0];
            }
        }
    }
}
