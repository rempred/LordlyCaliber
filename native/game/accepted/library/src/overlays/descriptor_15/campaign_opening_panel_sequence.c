/*
 * Step one opening panel's sprite sequence until a delay is set.
 * Apply image, position and repeat commands, then update 16 channels.
 */
#include "game/descriptor_15_panel.h"

u8 campaign_read_sprite_sequence_command(s32 id, s32 sequence, u32 command, u8 *first, u8 *second, u8 *third);

void func_001D5E08(Descriptor15Panel *panel)
{
    u8 first, second, third;
    u32 channel;

    while (panel->delay <= 0) {
        panel->command++;
        switch (campaign_read_sprite_sequence_command(panel->id, panel->sequence, panel->command, &first, &second, &third)) {
        case 1:
            panel->image = first;
            panel->delay = second;
            break;
        case 21:
            panel->image = first + (second << 8);
            panel->delay = third;
            break;
        case 5:
            panel->sequence = first;
            panel->command = -1;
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
                reset_channels(panel);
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
                func_0002CD70(panel->channels, second, 16);
            } else {
                panel->channels[first] = second;
            }
            break;
        case 16:
            if (first == 255) {
                func_0002CD70(panel->deltas, second, 16);
            } else {
                panel->deltas[first] = second;
            }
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
            /* Repeat at the requested command. */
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
