#include "game/sound_loader_calls.h"
#include "game/sound_request_queue.h"

static void func_000400D0(u8 command, u8 channel, u16 value, u16 priority, u8 flags);

void func_0003ff4c(u8 command, u8 channel, u16 value, u16 priority, u8 flags)
{
    s32 i;

    switch (command) {
    case 1:
        if (!(flags & 2)) {
            for (i = 0; i < 16; i++) {
                if (D_800EB8F0[i].command == 1 && value == D_800EB8F0[i].value) {
                    if (D_800EB8F0[i].priority < priority)
                        D_800EB8F0[i].priority = priority;
                    return;
                }
            }
        }
        break;
    case 2:
        if (value == 0) {
            for (i = 0; i < 16; i++) {
                if (D_800EB8F0[i].command == 1 && D_800EB8F0[i].channel == channel)
                    D_800EB8F0[i].command = 0;
            }
        }
        for (i = 0; i < 16; i++) {
            if (D_800EB8F0[i].command == 2 && channel == D_800EB8F0[i].channel) {
                D_800EB8F0[i].value = value;
                if (D_800EB8F0[i].priority < priority)
                    D_800EB8F0[i].priority = priority;
                return;
            }
        }
        break;
    }
    func_000400D0(command, channel, value, priority, flags);
}

static void func_000400D0(u8 command, u8 channel, u16 value, u16 priority, u8 flags)
{
    int i, lowest = 0;

    for (i = 0; i < 16; i++) {
        if (D_800EB8F0[i].command == 0) {
            D_800EB8F0[i].command = command;
            D_800EB8F0[i].channel = channel;
            D_800EB8F0[i].value = value;
            D_800EB8F0[i].priority = priority;
            D_800EB8F0[i].flags = flags;
            return;
        }
        if (D_800EB8F0[i].priority < D_800EB8F0[lowest].priority)
            lowest = i;
    }
    if (D_800EB8F0[lowest].priority < priority) {
        D_800EB8F0[lowest].command = command;
        D_800EB8F0[lowest].channel = channel;
        D_800EB8F0[lowest].value = value;
        D_800EB8F0[lowest].priority = priority;
        D_800EB8F0[lowest].flags = flags;
    }
}
