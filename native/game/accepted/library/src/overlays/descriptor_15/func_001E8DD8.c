#include "game/descriptor_15_panel.h"

u8 func_001D1678(s32 id, s32 sequence, u32 command, u8 *first, u8 *second, u8 *third);

static inline void reset_sequence(Descriptor15Panel *panel)
{
    panel->sequence = 0;
    panel->command = -1;
    panel->delay = 0;
    panel->x = 0;
    panel->y = 0;
    panel->z = 0;
    panel->depth = 0;
    panel->repeats = 0;
    func_0002CD70(panel->channels, 255, sizeof(panel->channels));
    bzero(panel->deltas, sizeof(panel->deltas));
}

void func_001E8DD8(Descriptor15Panel *panel, s32 scale, s32 unused2, s32 unused3, s32 unused4)
{
    u8 first, second, third;
    u32 channel;

    while (panel->delay <= 0) {
        panel->command++;
        switch (func_001D1678(panel->id, panel->sequence, panel->command, &first, &second, &third)) {
        case 1:
            panel->image = first;
            panel->delay = second;
            break;
        case 21:
            panel->image = first + (second << 8);
            panel->delay = third;
            break;
        case 3:
            panel->delay = first;
            break;
        case 0:
            if (panel->depth != 0) {
                panel->depth--;
                panel->sequence = panel->saved_sequence[panel->depth];
                panel->command = panel->saved_command[panel->depth];
            } else {
                reset_sequence(panel);
            }
            break;
        case 2:
            panel->x -= (s8)first;
            panel->y -= (s8)second;
            break;
        case 12:
            panel->x -= (s8)first;
            panel->y += (s8)second;
            panel->z += (s8)third;
            break;
        case 13:
            if (first == 255) {
                func_0002CD70(panel->channels, second, sizeof(panel->channels));
            } else {
                panel->channels[first] = second;
            }
            break;
        case 16:
            if (first == 255) {
                func_0002CD70(panel->deltas, second, sizeof(panel->deltas));
            } else {
                panel->deltas[first] = second;
            }
            break;
        case 15:
            panel->saved_sequence[panel->depth] = panel->sequence;
            panel->saved_command[panel->depth] = panel->command;
            panel->depth++;
            /* Continue in the selected sequence. */
        case 5:
            panel->command = -1;
            panel->sequence = first;
            break;
        case 14:
            if (panel->repeats != 0 &&
                panel->repeat_sequence[panel->repeats - 1] == panel->sequence &&
                panel->repeat_command[panel->repeats - 1] == panel->command) {
                if (--panel->remaining[panel->repeats - 1] == 0) {
                    panel->repeats--;
                    break;
                }
            } else if (second != 0) {
                panel->repeat_sequence[panel->repeats] = panel->sequence;
                panel->repeat_command[panel->repeats] = panel->command;
                panel->remaining[panel->repeats] = second;
                panel->repeats++;
            } else {
                break;
            }
            panel->command = first - 1;
            break;
        case 4:
            panel->command = first - 1;
            break;
        }
    }
    for (channel = 0; channel < 16; channel++) {
        s32 value = panel->channels[channel] + panel->deltas[channel];
        if (value < 0) {
            panel->channels[channel] = 0;
        } else if (value > 255) {
            panel->channels[channel] = 255;
        } else {
            panel->channels[channel] = value;
        }
    }
    panel->delay -= 2;
}
