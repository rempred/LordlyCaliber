#include "common/types.h"
#include "game/sound_channel_services.h"
#include "game/sound_channel_table.h"

static s32 D_801D06B0[8];

extern unsigned short D_800E810E;
extern SoundChannel g_bgm_sound_channel;
extern SoundChannel D_800EB100;
extern SoundChannel D_800EB150;
extern SoundChannel D_800EB1A0;
extern SoundChannel D_800EB1F0;
extern SoundChannel g_func_0015DF10_match;
extern SoundChannel g_func_0015DF10_default;

extern void func_800EA604(SoundChannel *channel, int request);

/* These stores use the fixed address of the request array. */
#define REQUEST_SLOTS ((s32 *)0x801D06B0)

void func_00208D80(void) {
    REQUEST_SLOTS[7] = -1;
    REQUEST_SLOTS[6] = -1;
    REQUEST_SLOTS[5] = -1;
    REQUEST_SLOTS[4] = -1;
    REQUEST_SLOTS[3] = -1;
    REQUEST_SLOTS[2] = -1;
    REQUEST_SLOTS[1] = -1;
    REQUEST_SLOTS[0] = -1;
}

void func_00208DC8(void *channel, int request)
{
    if (channel == &g_func_0015DF10_match) {
        REQUEST_SLOTS[5] = request;
    } else if (channel == &g_func_0015DF10_default) {
        REQUEST_SLOTS[6] = request;
    } else if (channel == 0) {
        if (D_800E810E != 12) {
            func_800EA604(0, request);
        }
    } else if (channel == &g_bgm_sound_channel) {
        REQUEST_SLOTS[0] = request;
    } else if (channel == &D_800EB100) {
        REQUEST_SLOTS[1] = request;
    } else if (channel == &D_800EB150) {
        REQUEST_SLOTS[2] = request;
    } else if (channel == &D_800EB1A0) {
        REQUEST_SLOTS[3] = request;
    } else {
        REQUEST_SLOTS[4] = request;
    }
}

void func_00208EB0(void) {
    if (D_801D06B0[0] >= 0) {
        D_800EA6B0(&g_bgm_sound_channel, D_801D06B0[0], 10);
    }
    if (D_801D06B0[1] >= 0) {
        D_800EA6B0(&D_800EB100, D_801D06B0[1], 10);
    }
    if (D_801D06B0[2] >= 0) {
        D_800EA604(&D_800EB150, D_801D06B0[2]);
    }
    if (D_801D06B0[3] >= 0) {
        D_800EA604(&D_800EB1A0, D_801D06B0[3]);
    }
    if (D_801D06B0[4] >= 0) {
        D_800EA604(&D_800EB1F0, D_801D06B0[4]);
    }
    if (D_801D06B0[5] >= 0) {
        D_800EA604(&g_func_0015DF10_match, D_801D06B0[5]);
    }
    if (D_801D06B0[6] >= 0) {
        D_800EA604(&g_func_0015DF10_default, D_801D06B0[6]);
    }
}
