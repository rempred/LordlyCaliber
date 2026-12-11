#ifndef OB64_DESCRIPTOR_15_PANEL_H
#define OB64_DESCRIPTOR_15_PANEL_H

#include "common/types.h"

typedef struct {
    s32 id;
    s16 sequence, command, delay, image;
    s16 z, y, x;
    u8 channels[16];
    s8 deltas[16];
    u8 saved_sequence[4], saved_command[4];
    u8 repeat_sequence[4], repeat_command[4], remaining[4];
    u8 depth, repeats, base_sequence;
    u8 pad49[3];
    s32 active, field50, field54;
    u8 flags58;
    u8 pad59[15];
    s32 position[3], velocity[3], origin[3];
    u8 flags8C, alpha;
    u8 pad8E[2];
} Descriptor15Panel;

extern u8 *D_801B81B0;
void bzero(void *buffer, s32 bytes);
void *func_0002CD70(void *destination, int value, unsigned int count);

static inline void reset_channels(Descriptor15Panel *panel)
{
    panel->command = -1;
    panel->delay = 0;
    panel->x = 0;
    panel->y = 0;
    panel->z = 0;
    panel->depth = 0;
    panel->repeats = 0;
    panel->sequence = panel->base_sequence + 6;
    func_0002CD70(panel->channels, 255, sizeof(panel->channels));
    bzero(panel->deltas, sizeof(panel->deltas));
}

#endif
