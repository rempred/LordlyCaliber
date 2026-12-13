#include "common/mus_bank.h"
#include "game/sound_loader_calls.h"
#include "game/sound_request_queue.h"

static SoundVoice sound_voices[16];
static SoundAction sound_actions[32];
static u32 sound_action_count;

extern SoundChannel D_800EB1F0, D_800EB240, D_800EB290;
extern u8 D_800EB700[];
extern MusBank D_80104710;

s32 func_00011f08(s32 handle);
s32 func_00011b70(s32 id);
s32 func_00011e54(s32 handle, s32 frames);

static void func_000400D0(u8 command, u8 channel, u16 value, u16 priority, u8 flags);
static s32 func_000405B8(u8 command, u16 limit);

void func_0003fe70(void)
{
    int slot;
    for (slot = 15; slot >= 0; slot--)
        D_800EB8F0[slot].command = 0;
    for (slot = 15; slot >= 0; slot--)
        sound_voices[slot].state = 0;
    sound_action_count = 0;
}

s32 func_0003feb4(SoundChannel *channel, s32 command, u16 value, s32 priority)
{
    if (channel == &D_800EB1F0)
        func_0003ff4c(command, 4, value, priority, 0);
    else if (channel == &D_800EB240)
        func_0003ff4c(command, 5, value, priority, 0);
    else if (channel == &D_800EB290)
        func_0003ff4c(command, 6, value, priority, 2);
    else if (channel == 0)
        func_0003ff4c(command, 7, value, priority, 1);
    else
        return 0;
    return 1;
}

void func_0003ff4c(u8 command, u8 channel, u16 value, u16 priority, u8 flags)
{
    s32 slot;

    switch (command) {
    case 1:
        if (!(flags & 2)) {
            for (slot = 0; slot < 16; slot++) {
                if (D_800EB8F0[slot].command == 1 && value == D_800EB8F0[slot].value) {
                    if (D_800EB8F0[slot].priority < priority)
                        D_800EB8F0[slot].priority = priority;
                    return;
                }
            }
        }
        break;
    case 2:
        if (value == 0) {
            for (slot = 0; slot < 16; slot++) {
                if (D_800EB8F0[slot].command == 1 && D_800EB8F0[slot].channel == channel)
                    D_800EB8F0[slot].command = 0;
            }
        }
        for (slot = 0; slot < 16; slot++) {
            if (D_800EB8F0[slot].command == 2 && channel == D_800EB8F0[slot].channel) {
                D_800EB8F0[slot].value = value;
                if (D_800EB8F0[slot].priority < priority)
                    D_800EB8F0[slot].priority = priority;
                return;
            }
        }
        break;
    }
    func_000400D0(command, channel, value, priority, flags);
}

static void func_000400D0(u8 command, u8 channel, u16 value, u16 priority, u8 flags)
{
    int slot, lowest_priority_slot = 0;

    for (slot = 0; slot < 16; slot++) {
        if (D_800EB8F0[slot].command == 0) {
            D_800EB8F0[slot].command = command;
            D_800EB8F0[slot].channel = channel;
            D_800EB8F0[slot].value = value;
            D_800EB8F0[slot].priority = priority;
            D_800EB8F0[slot].flags = flags;
            return;
        }
        if (D_800EB8F0[slot].priority < D_800EB8F0[lowest_priority_slot].priority)
            lowest_priority_slot = slot;
    }
    if (D_800EB8F0[lowest_priority_slot].priority < priority) {
        D_800EB8F0[lowest_priority_slot].command = command;
        D_800EB8F0[lowest_priority_slot].channel = channel;
        D_800EB8F0[lowest_priority_slot].value = value;
        D_800EB8F0[lowest_priority_slot].priority = priority;
        D_800EB8F0[lowest_priority_slot].flags = flags;
    }
}

void func_000401b4(void)
{
    s32 remaining_cost = 8;
    s32 voice, request;
    s32 voice_usage;
    u16 priority;

    sound_action_count = 0;
    for (voice = 0; voice < 16; voice++) {
        if (sound_voices[voice].state) {
            voice_usage = func_00011f08(sound_voices[voice].handle);
            if (!voice_usage)
                sound_voices[voice].state = 0;
            else {
                remaining_cost -= sound_voices[voice].cost;
                sound_voices[voice].state = 2;
            }
        }
    }
    priority = 0xFFFF;
    while ((request = func_000405B8(2, priority)) >= 0) {
        priority = D_800EB8F0[request].priority;
        for (voice = 0; voice < 16; voice++) {
            if (sound_voices[voice].state && sound_voices[voice].channel == D_800EB8F0[request].channel) {
                sound_actions[sound_action_count].handle = &sound_voices[voice].handle;
                sound_actions[sound_action_count].value = D_800EB8F0[request].value;
                sound_actions[sound_action_count].command = 2;
                sound_action_count++;
            }
        }
        D_800EB8F0[request].command = 0;
    }
    priority = 0xFFFF;
    while ((request = func_000405B8(1, priority)) >= 0) {
        u16 value = D_800EB8F0[request].value;
        priority = D_800EB8F0[request].priority;
        voice_usage = (D_800EB700[value >> 1] >> ((~value & 1) * 4)) & 15;
        if (remaining_cost < voice_usage && !(D_800EB8F0[request].flags & 1))
            break;
        for (voice = 0; voice < 16; voice++) {
            if (!sound_voices[voice].state) {
                sound_voices[voice].state = 1;
                sound_voices[voice].channel = D_800EB8F0[request].channel;
                sound_voices[voice].cost = voice_usage;
                sound_actions[sound_action_count].handle = &sound_voices[voice].handle;
                sound_actions[sound_action_count].value = D_800EB8F0[request].value;
                sound_actions[sound_action_count].command = 1;
                sound_action_count++;
                D_800EB8F0[request].command = 0;
                remaining_cost -= voice_usage;
                break;
            }
        }
        if (voice >= 16)
            break;
    }
    sound_action_count |= 0x80000000;
}

static void func_000404AC(void)
{
    u32 action;

    if ((s32)sound_action_count < 0) {
        sound_action_count &= 0x7FFFFFFF;
        for (action = 0; action < sound_action_count; action++) {
            switch (sound_actions[action].command) {
            case 1:
                func_000121f0(&D_80104710);
                *sound_actions[action].handle = func_00011b70(sound_actions[action].value);
                break;
            case 2:
                func_00011e54(*sound_actions[action].handle,
                              sound_actions[action].value < 2 ? 2 : sound_actions[action].value);
                break;
            }
        }
    }
}

static s32 func_000405B8(u8 command, u16 limit)
{
    s32 selected = -1;
    /* Retail leaves this flag clear throughout the scan. */
    s32 found = 0;
    s32 slot;

    for (slot = 0; slot < 16; slot++) {
        if (D_800EB8F0[slot].command == command && D_800EB8F0[slot].priority <= limit) {
            if (!found)
                selected = slot;
            else if (D_800EB8F0[selected].priority < D_800EB8F0[slot].priority)
                selected = slot;
        }
    }
    return selected;
}
