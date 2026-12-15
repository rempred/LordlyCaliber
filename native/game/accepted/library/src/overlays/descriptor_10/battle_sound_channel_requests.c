/*
 * Track pending music and sound requests for battles and cutscenes.
 * Store the latest ID per channel in D_801D06B0 and dispatch the
 * nonnegative entries in func_00208EB0.
 */
#include "common/types.h"
#include "game/sound_channel_services.h"
#include "game/sound_channel_table.h"
#include "game/boot_archive_record.h"

static s32 D_801D06B0[8];

extern unsigned short D_800E810E;
extern SoundChannel g_bgm_sound_channel;
extern SoundChannel D_800EB100;
extern SoundChannel D_800EB150;
extern SoundChannel D_800EB1A0;
extern SoundChannel D_800EB1F0;
extern SoundChannel D_800EB240;
extern SoundChannel D_800EB290;

void func_00208D80(void) {
    D_801D06B0[7] = -1;
    D_801D06B0[6] = -1;
    D_801D06B0[5] = -1;
    D_801D06B0[4] = -1;
    D_801D06B0[3] = -1;
    D_801D06B0[2] = -1;
    D_801D06B0[1] = -1;
    D_801D06B0[0] = -1;
}

void func_00208DC8(void *channel, int request)
{
    if (channel == &D_800EB240) {
        D_801D06B0[5] = request;
    } else if (channel == &D_800EB290) {
        D_801D06B0[6] = request;
    } else if (channel == 0) {
        if (D_800E810E != 12) {
            func_0003fb94(0, request);
        }
    } else if (channel == &g_bgm_sound_channel) {
        D_801D06B0[0] = request;
    } else if (channel == &D_800EB100) {
        D_801D06B0[1] = request;
    } else if (channel == &D_800EB150) {
        D_801D06B0[2] = request;
    } else if (channel == &D_800EB1A0) {
        D_801D06B0[3] = request;
    } else {
        D_801D06B0[4] = request;
    }
}

void func_00208EB0(void) {
    if (D_801D06B0[0] >= 0) {
        func_0003FC40(&g_bgm_sound_channel, D_801D06B0[0], 10);
    }
    if (D_801D06B0[1] >= 0) {
        func_0003FC40(&D_800EB100, D_801D06B0[1], 10);
    }
    if (D_801D06B0[2] >= 0) {
        func_0003fb94(&D_800EB150, D_801D06B0[2]);
    }
    if (D_801D06B0[3] >= 0) {
        func_0003fb94(&D_800EB1A0, D_801D06B0[3]);
    }
    if (D_801D06B0[4] >= 0) {
        func_0003fb94(&D_800EB1F0, D_801D06B0[4]);
    }
    if (D_801D06B0[5] >= 0) {
        func_0003fb94(&D_800EB240, D_801D06B0[5]);
    }
    if (D_801D06B0[6] >= 0) {
        func_0003fb94(&D_800EB290, D_801D06B0[6]);
    }
}

const ResourceArchiveTemplate D_801D02B0 = { { 0 } };
