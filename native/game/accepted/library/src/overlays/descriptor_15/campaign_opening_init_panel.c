/*
 * Initialize a scripted opening panel with sprite 0x25.
 * Combine group and member offsets, then reset the sequence channels.
 */
#include "game/descriptor_15_panel.h"

typedef struct {
    s16 x, z;
} PanelPosition;

extern PanelPosition D_801B81D8[], D_801B81E8[];

void func_001D70A0(s32 index, s32 flags)
{
    Descriptor15Panel *panel = &((Descriptor15Panel *)D_801B81B0)[index];

    PanelPosition *group = &D_801B81D8[index / 3];
    PanelPosition *position = &D_801B81E8[index];

    panel->field54 = 0x25;
    panel->active = panel->field50 = 1;
    panel->alpha = 255;
    panel->id = panel->field54;
    panel->position[0] = panel->origin[0] = group->x + position->x;
    panel->position[1] = panel->origin[1] = 0;
    panel->position[2] = panel->origin[2] = group->z + position->z;
    panel->velocity[0] = panel->velocity[1] = panel->velocity[2] = 4;
    panel->flags8C |= flags;
    if ((u32)(index - 3) < 3 || (u32)(index - 6) < 3) {
        panel->flags58 |= 1;
    }
    if ((u32)index < 3 || (u32)(index - 3) < 3) {
        panel->base_sequence = 9;
    }
    reset_channels(panel);
}
